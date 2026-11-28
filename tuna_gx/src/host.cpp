// Tuna host (tuna_host.h): el frontend de Tuna para la RG35XX H, como
// knulli_main.cpp de Tuna Galaxy pero para un juego que corre en su propio
// hilo (el runtime de WiiCompiled y sus fibras).
#include "tuna_host.h"

#include <SDL.h>

#include <EGL/egl.h>
#include <GLES3/gl32.h>

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <atomic>
#include <string>
#include <vector>

#include "gl_renderer.h"
#include "gl_shadergen.h"
#include "port/port.h"
#include "tuna_gx.h"
#include "tuna_stats.h"

namespace {

SDL_Window* sWindow;
SDL_GLContext sContext;
gpu::EfbTarget sEfb;
int sScreenW = 640, sScreenH = 480;
bool sFlip = false;
bool sVsync = true;
std::string sError;
std::string sShaderCache;
TunaHostEventCallback sEventCallback;
void* sEventUser;
TunaHostInputCallback sInputCallback;
void* sInputUser;
std::atomic<uint64_t> sPresented{0};
std::atomic<int> sBlack{0};
std::atomic<int> sQuit{0};
bool sInitialized;

// Tuna Kart: F12 guarda la pantalla en PNG (en Capturas, junto a Cache) y
// escribe en el log lo que dibujan los 2 cuadros siguientes. Con
// TUNA_DEBUG=1, F11 cambia la vista de depuración (como L3).
std::string sShotDir = "Capturas";
bool sShotPending = false;
int sShotCount = 0;

GLuint sBlitProg, sBlitVao;
GLint sBlitFlip;

double nowS() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

std::string envOr(const char* k, const std::string& d) {
    const char* v = getenv(k);
    return (v && *v) ? v : d;
}

void mkdirs(const std::string& path) {
    std::string cur;
    for (size_t i = 0; i <= path.size(); i++) {
        if (i == path.size() || path[i] == '/') {
            if (!cur.empty()) mkdir(cur.c_str(), 0755);
        }
        if (i < path.size()) cur += path[i];
    }
}

void setError(const char* what, bool sdl) {
    sError = what;
    const char* e = sdl ? SDL_GetError() : nullptr;
    if (e && *e) {
        sError += ": ";
        sError += e;
    }
    port_log("host: %s", sError.c_str());
}

// Pantalla de un color unos segundos cuando algo falla al arrancar (se ve
// sin leer el log, como en Tuna Galaxy).
void errorScreen(float r, float g, float b) {
    if (!sWindow || !sContext) return;
    for (int i = 0; i < 3; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, sScreenW, sScreenH);
        glClearColor(r, g, b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        SDL_GL_SwapWindow(sWindow);
    }
    SDL_Delay(3000);
}

GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        port_log("host: shader de presentación: %s", log);
    }
    return s;
}

void initBlit() {
    static const char* vs =
        "#version 300 es\nuniform float flip;\nout vec2 uv;\nvoid main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);"
        "uv=vec2(p.x, flip > 0.5 ? 1.0-p.y : p.y);gl_Position=vec4(p*2.0-1.0,0.0,1.0);}\n";
    static const char* fs =
        "#version 300 es\nprecision mediump float;\nin vec2 uv;uniform sampler2D tex;out vec4 o;\n"
        "void main(){o=vec4(texture(tex,uv).rgb,1.0);}\n";
    sBlitProg = glCreateProgram();
    GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
    glAttachShader(sBlitProg, v);
    glAttachShader(sBlitProg, f);
    glLinkProgram(sBlitProg);
    glDeleteShader(v);
    glDeleteShader(f);
    glUseProgram(sBlitProg);
    glUniform1i(glGetUniformLocation(sBlitProg, "tex"), 0);
    sBlitFlip = glGetUniformLocation(sBlitProg, "flip");
    glGenVertexArrays(1, &sBlitVao);
}

// La VI de la Wii estira las líneas del XFB a toda la pantalla 4:3: la
// RG35XX H es 640x480 4:3, así que se ve igual que en una tele. En una
// ventana de otra forma, barras negras (TUNA_STRETCH=1: llenarla).
void present(GLuint tex) {
    SDL_GL_GetDrawableSize(sWindow, &sScreenW, &sScreenH);
    const int sw = sScreenW, sh = sScreenH;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, sw, sh);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    if (!tex) return;
    static const bool stretch = envOr("TUNA_STRETCH", "0") != "0";
    int vw = sw, vh = sw * 3 / 4;
    if (vh > sh) {
        vh = sh;
        vw = sh * 4 / 3;
    }
    if (stretch) {
        vw = sw;
        vh = sh;
    }
    glViewport((sw - vw) / 2, (sh - vh) / 2, vw, vh);
    glUseProgram(sBlitProg);
    glUniform1f(sBlitFlip, sFlip ? 1.0f : 0.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glBindVertexArray(sBlitVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

void onSignal(int) { sQuit.store(1); }

// Vistas de depuración (TUNA_DEBUG=1): L3 en el mando, F11 en el teclado.
void nextDebugView() {
    static const char* kViews[] = {"normal", "rojo=con textura / verde=sin textura", "registro c0", "registro c1",
                                   "registro c2", "registro prev", "konst 0", "konst 1", "konst 2", "konst 3",
                                   "luz canal 0", "luz canal 0 alfa", "textura 0", "etapas TEV (gris)",
                                   "coordenada de textura 0 (fraccion)", "coordenada de textura 0 (en bruto: 0..1 en el centro)",
                                   "indice de matriz de la coordenada 0", "textura 0 solo en los modelos"};
    const int n = (int)(sizeof(kViews) / sizeof(kViews[0]));
    gpu::gTunaDebugView = (gpu::gTunaDebugView + 1) % n;
    port_log("vista de depuración %d: %s", gpu::gTunaDebugView, kViews[gpu::gTunaDebugView]);
}

extern "C" void port_headless_write_png(const char* path, const unsigned char* rgba, int w, int h);
extern "C" volatile int tuna_gx_debug_draws;

void saveScreenshot() {
    const int w = sScreenW, h = sScreenH;
    if (w <= 0 || h <= 0) return;
    std::vector<unsigned char> px((size_t)w * h * 4), flipped((size_t)w * h * 4);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < h; y++) {
        memcpy(&flipped[(size_t)y * w * 4], &px[(size_t)(h - 1 - y) * w * 4], (size_t)w * 4);
    }
    for (size_t i = 3; i < flipped.size(); i += 4) flipped[i] = 255;
    mkdirs(sShotDir);
    char path[1024];
    time_t t = time(nullptr);
    struct tm tmv;
    localtime_r(&t, &tmv);
    snprintf(path, sizeof(path), "%s/captura_%04d%02d%02d_%02d%02d%02d_%d.png", sShotDir.c_str(), tmv.tm_year + 1900, tmv.tm_mon + 1,
             tmv.tm_mday, tmv.tm_hour, tmv.tm_min, tmv.tm_sec, ++sShotCount);
    port_headless_write_png(path, flipped.data(), w, h);
    port_log("captura guardada: %s (cuadro %llu)", path, (unsigned long long)gpu::renderer().frameNumber());
}

void requestCapture(const char* how) {
    sShotPending = true;
    port_log("== captura pedida con %s ==", how);
    gpu::gTunaCaptureFrames = 2;
    // Las copias de EFB del siguiente cuadro, en una carpeta propia.
    time_t t = time(nullptr);
    struct tm tmv;
    localtime_r(&t, &tmv);
    snprintf(gpu::gTunaCopyDumpDir, sizeof(gpu::gTunaCopyDumpDir), "%s/copias_%02d%02d%02d", sShotDir.c_str(), tmv.tm_hour, tmv.tm_min,
             tmv.tm_sec);
    mkdirs(gpu::gTunaCopyDumpDir);
    gpu::gTunaCopyDumpFrames = 1;
    tuna_gx_debug_draws = 400;
}

void handleHostKey(const SDL_Event& ev) {
    if (ev.type != SDL_KEYDOWN || ev.key.repeat) return;
    if (ev.key.keysym.sym == SDLK_F12) {
        requestCapture("F12");
    } else if (ev.key.keysym.sym == SDLK_F11 && gpu::tunaDebugViews()) {
        nextDebugView();
    }
}

}  // namespace

extern "C" int tuna_host_init(const TunaHostConfig* config) {
    if (sInitialized) return 1;
    TunaHostConfig cfg{};
    if (config) cfg = *config;
    if (!cfg.title) cfg.title = "Tuna Kart";
    if (cfg.width <= 0) cfg.width = 640;
    if (cfg.height <= 0) cfg.height = 480;
    sVsync = cfg.vsync != 0;

    // El renderer de Tuna usa EGL directamente (contextos compartidos para
    // sus hilos de preparación y de shaders): en X11 también EGL.
    SDL_SetHint(SDL_HINT_VIDEO_X11_FORCE_EGL, "1");
    SDL_SetHint(SDL_HINT_OPENGL_ES_DRIVER, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMECONTROLLER) != 0) {
        setError("SDL_Init", true);
        return 0;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);  // se dibuja en el EFB, no aquí
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);

    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
    int x = SDL_WINDOWPOS_CENTERED, y = SDL_WINDOWPOS_CENTERED;
    sScreenW = cfg.width;
    sScreenH = cfg.height;
    if (cfg.fullscreen) {
        SDL_DisplayMode dm;
        if (SDL_GetDesktopDisplayMode(0, &dm) == 0) {
            sScreenW = dm.w;
            sScreenH = dm.h;
        }
        x = y = 0;
        flags |= SDL_WINDOW_FULLSCREEN;
    } else {
        flags |= SDL_WINDOW_RESIZABLE;
    }
    sWindow = SDL_CreateWindow(cfg.title, x, y, sScreenW, sScreenH, flags);
    if (!sWindow) {
        setError("ventana", true);
        return 0;
    }
    sContext = SDL_GL_CreateContext(sWindow);
    if (!sContext) {
        setError("el driver no dio un contexto OpenGL ES 3.2", true);
        return 0;
    }
    SDL_GL_MakeCurrent(sWindow, sContext);
    SDL_GL_SetSwapInterval(sVsync ? 1 : 0);
    SDL_ShowCursor(SDL_DISABLE);
    port_log("GL %s | %s | GLSL %s", (const char*)glGetString(GL_VERSION), (const char*)glGetString(GL_RENDERER),
             (const char*)glGetString(GL_SHADING_LANGUAGE_VERSION));

    // Mali-G31 (KNULLI): GLES 3.2 pero 0 storage buffers en el vertex shader:
    // entonces el vertex shader lee matrices y registros de texturas 2D.
    GLint vssbo = 0;
    glGetIntegerv(GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS, &vssbo);
    port_log("storage buffers en vertex shader: %d", vssbo);
    const std::string vsTex = envOr("TUNA_VS_TEX", "auto");
    gpu::gVsDataTextures = vsTex == "auto" ? vssbo < 4 : vsTex != "0";
    GLint vtu = 0, ctu = 0;
    glGetIntegerv(GL_MAX_VERTEX_TEXTURE_IMAGE_UNITS, &vtu);
    glGetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS, &ctu);
    port_log("vertex shader: datos en %s (texturas vs %d, combinadas %d)",
             gpu::gVsDataTextures ? "texturas 2D" : "storage buffers", vtu, ctu);
    if (gpu::gVsDataTextures ? (vtu < 4 || ctu < 12) : vssbo < 4) {
        setError("este driver no da ni storage buffers ni texturas suficientes en el vertex shader", false);
        errorScreen(0.5f, 0.0f, 0.0f);
        return 0;
    }

    // Caché de programas enlazados, una por modo del vertex shader. Las
    // vistas de depuración generan otros shaders: van a /tmp.
    std::string cache = cfg.cacheDir && *cfg.cacheDir ? cfg.cacheDir : "cache";
    {
        std::string base = cache;
        while (base.size() > 1 && base.back() == '/') base.pop_back();
        size_t slash = base.rfind('/');
        sShotDir = (slash == std::string::npos ? std::string(".") : base.substr(0, slash)) + "/Capturas";
    }
    if (getenv("PETARI_GLVIS") || gpu::tunaDebugViews()) cache = "/tmp/tuna_cache_vis";
    // Tuna Kart: TUNA_VIEW=n arranca en la vista de depuración n (con TUNA_DEBUG=1).
    if (gpu::tunaDebugViews() && getenv("TUNA_VIEW")) {
        gpu::gTunaDebugView = atoi(getenv("TUNA_VIEW")) - 1;
        nextDebugView();
    }
    mkdirs(cache);
    sShaderCache = cache + (gpu::gVsDataTextures ? "/shaders-vstex.bin" : "/shaders.bin");
    gpu::setShaderCachePath(sShaderCache.c_str());
    port_log("caché de shaders: %s", sShaderCache.c_str());

    initBlit();
    if (!gpu::renderer().init()) {
        setError("no arrancó el renderer GX", false);
        errorScreen(0.5f, 0.0f, 0.5f);
        return 0;
    }
    int scale = cfg.efbScale > 0 ? cfg.efbScale : atoi(envOr("TUNA_SCALE", "1").c_str());
    if (scale < 1) scale = 1;
    sEfb = gpu::renderer().createTarget(gpu::kEfbW * scale, gpu::kEfbH * scale);
    // KNULLI: la imagen sale derecha sin voltear (TUNA_FLIP=1 si sale de cabeza).
    sFlip = envOr("TUNA_FLIP", "0") != "0";
    port_log("host: pantalla %dx%d%s, EFB %dx%d, vsync %s, volteo %s", sScreenW, sScreenH, cfg.fullscreen ? " (completa)" : "",
             sEfb.width, sEfb.height, sVsync ? "sí" : "no", sFlip ? "sí" : "no");

    signal(SIGTERM, onSignal);  // PortMaster cierra el port con SIGTERM
    signal(SIGINT, onSignal);
    present(0);
    SDL_GL_SwapWindow(sWindow);
    sInitialized = true;
    return 1;
}

extern "C" const char* tuna_host_error(void) { return sError.c_str(); }

extern "C" void tuna_host_shutdown(void) {
    if (!sInitialized) return;
    sInitialized = false;
    if (sContext) SDL_GL_DeleteContext(sContext);
    if (sWindow) SDL_DestroyWindow(sWindow);
    sContext = nullptr;
    sWindow = nullptr;
}

extern "C" void tuna_host_set_event_callback(TunaHostEventCallback callback, void* user) {
    sEventCallback = callback;
    sEventUser = user;
}

extern "C" void tuna_host_set_input_callback(TunaHostInputCallback callback, void* user) {
    sInputCallback = callback;
    sInputUser = user;
}

extern "C" void tuna_host_request_quit(void) { sQuit.store(1); }
extern "C" int tuna_host_quit_requested(void) { return sQuit.load(); }
extern "C" void tuna_host_set_black(int black) { sBlack.store(black ? 1 : 0); }

extern "C" void tuna_host_debug_buttons(int l3, int r3) {
    if (!gpu::tunaDebugViews()) return;
    static bool l3Held, r3Held;
    if (l3 && !l3Held) {
        nextDebugView();
    }
    if (r3 && !r3Held) {
        requestCapture("R3");  // Tuna Kart: lo mismo que F12 (pantalla, copias, texturas y log)
    }
    l3Held = l3 != 0;
    r3Held = r3 != 0;
}

extern "C" int tuna_host_run(volatile int* done) {
    port_tuna_prof_thread("principal");
    if (!sInitialized) {
        // Sin ventana (--headless): solo eventos de salida.
        while (!*done && !sQuit.load()) usleep(20000);
        return sQuit.load() ? 1 : 0;
    }
    gpu::Renderer& r = gpu::renderer();
    double statT = nowS();
    unsigned shown = 0, rendered = 0;
    uint32_t statWaits = port_tuna_renderer_waits();
    uint64_t statRecorded = tuna_gx_recording_frame();
    // Tiempo del hilo principal por vuelta: update del renderer, render,
    // presentación y SwapWindow (con vsync: espera al refresco o a la GPU).
    double tUpd = 0, tRender = 0, tPresent = 0, tSwap = 0, tRenderMax = 0, tSwapMax = 0;
    bool wasBlack = false;
    while (true) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) sQuit.store(1);
            handleHostKey(ev);
            if (sEventCallback) sEventCallback(&ev, sEventUser);
        }
        if (sInputCallback) sInputCallback(sInputUser);
        if (sQuit.load()) return 1;
        if (*done) return 0;

        const bool black = sBlack.load() != 0;
        double a0 = nowS();
        const bool fresh = r.update();
        double a1 = nowS();
        // Tuna Kart: con la pantalla en negro (el juego carga una pantalla)
        // los cuadros que hacen copias a textura se dibujan igual, sin
        // mostrarse: ahí se hacen los iconos de los vehículos.
        const bool draw = (!black && (fresh || (!rendered && r.hasFrame()))) || (black && fresh && r.frameMakesTexCopies());
        if (draw) {
            r.render(sEfb, nullptr, nullptr);
            rendered++;
        }
        double a2 = nowS();
        if (!draw && !sVsync && black == wasBlack) {
            // Sin vsync y sin nada nuevo: no gastar un núcleo dando vueltas.
            SDL_Delay(1);
            continue;
        }
        GLuint tex = r.xfbTexture() ? r.xfbTexture() : sEfb.color;
        present(!black && r.hasFrame() ? tex : 0);
        if (sShotPending && r.hasFrame()) {
            sShotPending = false;
            saveScreenshot();
        }
        double a3 = nowS();
        SDL_GL_SwapWindow(sWindow);
        double a4 = nowS();
        wasBlack = black;
        sPresented++;
        shown++;
        tUpd += a1 - a0;
        tRender += a2 - a1;
        tPresent += a3 - a2;
        tSwap += a4 - a3;
        if (a2 - a1 > tRenderMax) tRenderMax = a2 - a1;
        if (a4 - a3 > tSwapMax) tSwapMax = a4 - a3;
        port_tuna_prof_report(20.0);

        double t = nowS();
        if (t - statT >= 10.0) {
            const double dt = t - statT;
            const uint32_t wt = port_tuna_renderer_waits();
            const uint64_t rec = tuna_gx_recording_frame();
            const uint64_t recorded = rec - statRecorded;
            TunaStats st;
            tuna_stats_take(&st);
            port_log("pantalla %.1f fps, cuadros del juego grabados %.1f/s, renderizados %.1f/s, esperas al renderer %.1f/s",
                     shown / dt, recorded / dt, rendered / dt, (wt - statWaits) / dt);
            double nv = shown ? shown : 1, nr = rendered ? rendered : 1, ng = recorded ? recorded : 1,
                   np = st.prepared ? st.prepared : 1;
            port_log("hilo principal por vuelta: update %.1f, render %.1f por cuadro nuevo (máx %.1f), presentar %.1f, swap %.1f (máx %.1f) ms",
                     tUpd * 1e3 / nv, tRender * 1e3 / nr, tRenderMax * 1e3, tPresent * 1e3 / nv, tSwap * 1e3 / nv, tSwapMax * 1e3);
            port_log("juego por cuadro: GX (intérprete + grabación) %.1f ms; preparación del renderer %.1f ms por cuadro",
                     st.gxNs / 1e6 / ng, st.prepareNs / 1e6 / np);
            tUpd = tRender = tPresent = tSwap = tRenderMax = tSwapMax = 0;
            statWaits = wt;
            statRecorded = rec;
            shown = rendered = 0;
            statT = t;
        }
    }
}

extern "C" void tuna_host_surface_size(uint32_t* width, uint32_t* height) {
    if (width) *width = (uint32_t)(sWindow ? sScreenW : 0);
    if (height) *height = (uint32_t)(sWindow ? sScreenH : 0);
}

extern "C" uint64_t tuna_host_presented_frames(void) { return sPresented.load(); }
