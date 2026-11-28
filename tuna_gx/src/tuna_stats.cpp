// Tuna: medición en la consola, como en Tuna Galaxy (port/galaxy/src/
// port_extras.cpp del repo tuna):
//   * tiempo del intérprete GX + grabador por cuadro (port_perf_record) y de
//     la preparación del renderer (port_perf_prepare), para el log de 10 s
//   * perfilador por muestreo (TUNA_PROFILE=1): SIGPROF cada 2 ms de CPU de
//     cada hilo registrado, con la cadena de frame pointers; cada 20 s las
//     funciones con más tiempo propio e inclusivo (símbolos del ejecutable y,
//     fuera de él, dladdr: libc, libmali...)
//   * TUNA_SYNC_LAG: a cuántos cuadros de atraso del renderer frena el juego
//   * PNG de las capturas de depuración (R3 con TUNA_DEBUG=1)
#include <cxxabi.h>
#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <string>
#include <unordered_map>
#include <vector>

#include "port/port.h"
#include "tuna_stats.h"

namespace {

int64_t nowNs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

std::atomic<int64_t> sGxNs{0}, sPrepNs{0};
std::atomic<uint32_t> sPrepCount{0};

}  // namespace

// ----------------------------------------------------------- tiempos --
extern "C" void port_perf_record(int64_t ns) { sGxNs.fetch_add(ns, std::memory_order_relaxed); }
extern "C" void port_perf_prepare(int64_t ns) {
    sPrepNs.fetch_add(ns, std::memory_order_relaxed);
    sPrepCount.fetch_add(1, std::memory_order_relaxed);
}

extern "C" void tuna_stats_take(TunaStats* out) {
    out->gxNs = sGxNs.exchange(0);
    out->prepareNs = sPrepNs.exchange(0);
    out->prepared = sPrepCount.exchange(0);
}

extern "C" int port_tuna_sync_lag(void) {
    static int lag = -1;
    if (lag < 0) {
        const char* e = getenv("TUNA_SYNC_LAG");
        lag = e ? atoi(e) : 3;
        if (lag < 1) lag = 1;
    }
    return lag;
}

// ------------------------------------------------------------------ PNG --
namespace {
uint32_t crcTable[256];
void crcInit() {
    for (uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crcTable[n] = c;
    }
}
uint32_t crc32of(const unsigned char* p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = crcTable[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
void put32(std::vector<unsigned char>& v, uint32_t x) {
    for (int s = 24; s >= 0; s -= 8) v.push_back((unsigned char)(x >> s));
}
void chunk(FILE* f, const char* type, const std::vector<unsigned char>& data) {
    std::vector<unsigned char> b;
    put32(b, (uint32_t)data.size());
    b.insert(b.end(), type, type + 4);
    b.insert(b.end(), data.begin(), data.end());
    put32(b, crc32of(b.data() + 4, b.size() - 4));
    fwrite(b.data(), 1, b.size(), f);
}
}  // namespace

// RGBA sin comprimir (bloques "stored" de deflate): sin depender de zlib.
extern "C" void port_headless_write_png(const char* path, const unsigned char* rgba, int w, int h) {
    static bool init = (crcInit(), true);
    (void)init;
    FILE* f = fopen(path, "wb");
    if (!f) return;
    static const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);
    std::vector<unsigned char> ihdr;
    put32(ihdr, (uint32_t)w);
    put32(ihdr, (uint32_t)h);
    ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
    chunk(f, "IHDR", ihdr);
    std::vector<unsigned char> raw;
    raw.reserve((size_t)(w * 4 + 1) * h);
    for (int y = 0; y < h; y++) {
        raw.push_back(0);
        raw.insert(raw.end(), rgba + (size_t)y * w * 4, rgba + (size_t)(y + 1) * w * 4);
    }
    std::vector<unsigned char> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (unsigned char c : raw) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    for (size_t off = 0; off < raw.size() || off == 0;) {
        size_t n = std::min<size_t>(65535, raw.size() - off);
        bool last = off + n >= raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back((unsigned char)(n & 0xFF));
        z.push_back((unsigned char)(n >> 8));
        z.push_back((unsigned char)(~n & 0xFF));
        z.push_back((unsigned char)((~n >> 8) & 0xFF));
        z.insert(z.end(), raw.begin() + (long)off, raw.begin() + (long)(off + n));
        off += n;
        if (last) break;
    }
    put32(z, (b << 16) | a);
    chunk(f, "IDAT", z);
    chunk(f, "IEND", {});
    fclose(f);
}

// ------------------------------------------------------------------ perfil --
namespace {
constexpr int kProfDepth = 10;
constexpr int kProfSamples = 16384;
struct ProfSample {
    uintptr_t pc[kProfDepth];
};
struct ProfThread {
    const char* name = nullptr;
    pid_t tid = 0;
    uintptr_t stackLo = 0, stackHi = 0;
    ProfSample* buf[2] = {};
    std::atomic<int> active{0};
    std::atomic<uint32_t> count[2];
    std::atomic<uint32_t> dropped{0};
};
constexpr int kProfThreads = 6;
ProfThread sProf[kProfThreads];
std::atomic<int> sProfCount{0};
int sProfMode = -1;
thread_local ProfThread* tProf = nullptr;

bool profEnabled() {
    if (sProfMode < 0) {
        const char* e = getenv("TUNA_PROFILE");
        sProfMode = (e && *e && strcmp(e, "0") != 0) ? 1 : 0;
    }
    return sProfMode == 1;
}

// Solo sigue frame pointers dentro de la pila del hilo: en una fibra del
// juego (pila propia de 1 MB) queda pc + lr, sin cadena.
void profSignal(int, siginfo_t*, void* uctx) {
    ProfThread* t = tProf;
    if (!t) return;
    int b = t->active.load(std::memory_order_relaxed);
    uint32_t i = t->count[b].fetch_add(1, std::memory_order_relaxed);
    if (i >= (uint32_t)kProfSamples) {
        t->dropped++;
        return;
    }
    ProfSample& s = t->buf[b][i];
    for (int k = 0; k < kProfDepth; k++) s.pc[k] = 0;
#if defined(__aarch64__)
    const mcontext_t& mc = ((ucontext_t*)uctx)->uc_mcontext;
    s.pc[0] = mc.pc;
    s.pc[1] = mc.regs[30];
    uintptr_t fp = mc.regs[29];
    int n = 2;
    while (n < kProfDepth && fp >= t->stackLo && fp + 16 <= t->stackHi && !(fp & 7)) {
        uintptr_t next = ((uintptr_t*)fp)[0], ret = ((uintptr_t*)fp)[1];
        if (ret && ret != s.pc[n - 1]) s.pc[n++] = ret;
        if (next <= fp) break;
        fp = next;
    }
#elif defined(__x86_64__)
    const greg_t* g = ((ucontext_t*)uctx)->uc_mcontext.gregs;
    s.pc[0] = (uintptr_t)g[REG_RIP];
    uintptr_t fp = (uintptr_t)g[REG_RBP];
    int n = 1;
    while (n < kProfDepth && fp >= t->stackLo && fp + 16 <= t->stackHi && !(fp & 7)) {
        uintptr_t next = ((uintptr_t*)fp)[0], ret = ((uintptr_t*)fp)[1];
        if (ret) s.pc[n++] = ret;
        if (next <= fp) break;
        fp = next;
    }
#else
    (void)uctx;
#endif
}

struct Sym {
    uintptr_t addr;
    const char* name;
};
std::vector<Sym> sSyms;
uintptr_t sLoadBias = 0;

// .symtab de /proc/self/exe (el build no le quita los símbolos). El runtime
// de WiiCompiled es PIE: las direcciones se corrigen con la base de carga.
void loadSyms() {
    Dl_info self;
    if (dladdr((void*)&loadSyms, &self) && self.dli_fbase) {
        const Elf64_Ehdr* eh = (const Elf64_Ehdr*)self.dli_fbase;
        if (eh->e_type == ET_DYN) sLoadBias = (uintptr_t)self.dli_fbase;
    }
    int fd = open("/proc/self/exe", O_RDONLY);
    if (fd < 0) return;
    struct stat st;
    if (fstat(fd, &st) != 0) {
        close(fd);
        return;
    }
    void* m = mmap(nullptr, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (m == MAP_FAILED) return;
    const unsigned char* e = (const unsigned char*)m;
    const Elf64_Ehdr* eh = (const Elf64_Ehdr*)e;
    if (memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0) return;
    const Elf64_Shdr* sh = (const Elf64_Shdr*)(e + eh->e_shoff);
    for (int i = 0; i < eh->e_shnum; i++) {
        if (sh[i].sh_type != SHT_SYMTAB) continue;
        const Elf64_Shdr& str = sh[sh[i].sh_link];
        const Elf64_Sym* sym = (const Elf64_Sym*)(e + sh[i].sh_offset);
        size_t n = sh[i].sh_size / sizeof(Elf64_Sym);
        for (size_t k = 0; k < n; k++) {
            if (ELF64_ST_TYPE(sym[k].st_info) != STT_FUNC || !sym[k].st_value) continue;
            sSyms.push_back({(uintptr_t)sym[k].st_value + sLoadBias, (const char*)e + str.sh_offset + sym[k].st_name});
        }
    }
    std::sort(sSyms.begin(), sSyms.end(), [](const Sym& a, const Sym& b) { return a.addr < b.addr; });
}

const char* symFor(uintptr_t pc) {
    auto it = std::upper_bound(sSyms.begin(), sSyms.end(), pc, [](uintptr_t v, const Sym& s) { return v < s.addr; });
    if (it != sSyms.begin() && pc - (it - 1)->addr <= (1u << 20)) {
        return (it - 1)->name;
    }
    static std::unordered_map<uintptr_t, const char*> cache;
    auto c = cache.find(pc);
    if (c != cache.end()) return c->second;
    const char* name = nullptr;
    Dl_info info;
    if (dladdr((void*)pc, &info) && info.dli_fname) {
        const char* lib = strrchr(info.dli_fname, '/');
        lib = lib ? lib + 1 : info.dli_fname;
        std::string label = std::string(info.dli_sname ? info.dli_sname : "?") + " [" + lib + "]";
        static std::unordered_map<std::string, const char*> names;
        auto n = names.find(label);
        if (n == names.end()) n = names.emplace(label, strdup(label.c_str())).first;
        name = n->second;
    }
    cache.emplace(pc, name);
    return name;
}

std::string pretty(const char* mangled) {
    if (!mangled) return "(sin símbolo)";
    int status = 0;
    char* d = abi::__cxa_demangle(mangled, nullptr, nullptr, &status);
    std::string s = (status == 0 && d) ? d : mangled;
    free(d);
    if (s.size() > 110) s = s.substr(0, 107) + "...";
    return s;
}
}  // namespace

extern "C" void port_tuna_prof_thread(const char* name) {
    if (!profEnabled() || tProf) return;
    int idx = sProfCount.fetch_add(1);
    if (idx >= kProfThreads) return;
    ProfThread& t = sProf[idx];
    t.name = name;
    t.tid = (pid_t)syscall(SYS_gettid);
    pthread_attr_t attr;
    if (pthread_getattr_np(pthread_self(), &attr) == 0) {
        void* lo = nullptr;
        size_t size = 0;
        pthread_attr_getstack(&attr, &lo, &size);
        pthread_attr_destroy(&attr);
        t.stackLo = (uintptr_t)lo;
        t.stackHi = (uintptr_t)lo + size;
    }
    for (int b = 0; b < 2; b++) {
        t.buf[b] = (ProfSample*)calloc(kProfSamples, sizeof(ProfSample));
        t.count[b] = 0;
    }
    static std::atomic<bool> handlerSet{false};
    if (!handlerSet.exchange(true)) {
        struct sigaction sa = {};
        sa.sa_sigaction = profSignal;
        sa.sa_flags = SA_SIGINFO | SA_RESTART;
        sigemptyset(&sa.sa_mask);
        sigaction(SIGPROF, &sa, nullptr);
    }
    tProf = &t;
    clockid_t clk;
    if (pthread_getcpuclockid(pthread_self(), &clk) != 0) return;
    struct sigevent sev = {};
    sev.sigev_notify = SIGEV_THREAD_ID;
    sev.sigev_signo = SIGPROF;
    sev._sigev_un._tid = t.tid;
    timer_t timer;
    if (timer_create(clk, &sev, &timer) != 0) {
        port_log("perfil: no se pudo crear el temporizador de %s (%d)", name, errno);
        return;
    }
    struct itimerspec its = {};
    its.it_interval.tv_nsec = 2000000;
    its.it_value.tv_nsec = 2000000;
    timer_settime(timer, 0, &its, nullptr);
    port_log("perfil: muestreando el hilo \"%s\" (tid %d)", name, (int)t.tid);
}

extern "C" void port_tuna_prof_report(double seconds) {
    if (!profEnabled()) return;
    static int64_t last = 0;
    int64_t now = nowNs();
    if (!last) last = now;
    if (now - last < (int64_t)(seconds * 1e9)) return;
    last = now;
    if (sSyms.empty()) loadSyms();
    int n = std::min(sProfCount.load(), kProfThreads);
    for (int ti = 0; ti < n; ti++) {
        ProfThread& t = sProf[ti];
        if (!t.buf[0]) continue;
        int b = t.active.load();
        t.active.store(b ^ 1);
        usleep(3000);  // que termine una muestra a medias en el búfer viejo
        uint32_t cnt = std::min(t.count[b].load(), (uint32_t)kProfSamples);
        std::vector<std::pair<const char*, int>> self, incl;
        std::unordered_map<const char*, int> selfMap, inclMap;
        for (uint32_t i = 0; i < cnt; i++) {
            const ProfSample& s = t.buf[b][i];
            selfMap[symFor(s.pc[0])]++;
            const char* seen[kProfDepth];
            int ns = 0;
            for (int k = 0; k < kProfDepth && s.pc[k]; k++) {
                const char* f = symFor(k == 0 ? s.pc[k] : s.pc[k] - 4);
                bool dup = false;
                for (int j = 0; j < ns; j++) dup |= seen[j] == f;
                if (dup || !f) continue;
                seen[ns++] = f;
                inclMap[f]++;
            }
        }
        t.count[b] = 0;
        uint32_t dropped = t.dropped.exchange(0);
        for (auto& kv : selfMap) self.push_back(kv);
        for (auto& kv : inclMap) incl.push_back(kv);
        auto byCount = [](const std::pair<const char*, int>& a, const std::pair<const char*, int>& c) { return a.second > c.second; };
        std::sort(self.begin(), self.end(), byCount);
        std::sort(incl.begin(), incl.end(), byCount);
        double total = cnt ? cnt : 1;
        port_log("perfil \"%s\": %u muestras (%.0f ms de CPU)%s", t.name, cnt, cnt * 2.0, dropped ? ", algunas perdidas" : "");
        for (size_t i = 0; i < self.size() && i < 15; i++) {
            port_log("  propio %5.1f%%  %s", self[i].second * 100.0 / total, pretty(self[i].first).c_str());
        }
        for (size_t i = 0; i < incl.size() && i < 20; i++) {
            port_log("  incl.  %5.1f%%  %s", incl[i].second * 100.0 / total, pretty(incl[i].first).c_str());
        }
    }
}
