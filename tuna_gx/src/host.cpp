// Tuna host (tuna_host.h): ventana SDL2 + GLES 3.2 sobre EGL y presentación
// del último cuadro grabado por Tuna GX.
#include "tuna_host.h"

#include <SDL.h>

#include <EGL/egl.h>
#include <GLES3/gl32.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "gl_renderer.h"
#include "port/port.h"

namespace {

SDL_Window* sWindow;
SDL_GLContext sContext;
gpu::EfbTarget sEfb;
GLuint sXfbReadFbo;
GLuint sXfbReadTex;
std::string sError;
std::string sShaderCache;
TunaHostEventCallback sEventCallback;
void* sEventUser;
uint64_t sPresented;
bool sShowingBlack;
bool sInitialized;

void setError(const char* what) {
    sError = what;
    const char* sdl = SDL_GetError();
    if (sdl && *sdl) {
        sError += ": ";
        sError += sdl;
    }
}

int envInt(const char* name, int fallback) {
    const char* v = getenv(name);
    return (v && *v) ? atoi(v) : fallback;
}

// Rectángulo centrado con la proporción de la imagen (barras negras).
void fitRect(int srcW, int srcH, int dstW, int dstH, int& x, int& y, int& w, int& h) {
    if (srcW <= 0 || srcH <= 0) {
        x = y = 0;
        w = dstW;
        h = dstH;
        return;
    }
    // TUNA_STRETCH=1: llena la pantalla sin respetar la proporción.
    if (envInt("TUNA_STRETCH", 0)) {
        x = y = 0;
        w = dstW;
        h = dstH;
        return;
    }
    // La imagen del juego es 4:3 (640x456 con los bordes del VI). Se ajusta
    // a 4:3 y no a srcW/srcH, que es más ancha que la imagen que da la TV.
    const double aspect = 4.0 / 3.0;
    w = dstW;
    h = (int)(dstW / aspect + 0.5);
    if (h > dstH) {
        h = dstH;
        w = (int)(dstH * aspect + 0.5);
    }
    x = (dstW - w) / 2;
    y = (dstH - h) / 2;
}

}  // namespace

extern "C" int tuna_host_init(const TunaHostConfig* config) {
    if (sInitialized) return 1;
    TunaHostConfig cfg{};
    if (config) cfg = *config;
    if (!cfg.title) cfg.title = "Tuna Kart";
    if (cfg.width <= 0) cfg.width = 640;
    if (cfg.height <= 0) cfg.height = 480;
    if (cfg.efbScale <= 0) cfg.efbScale = 1;

    // El renderer de Tuna usa EGL directamente (contexto compartido para
    // el hilo de preparación): en X11 también tiene que ser EGL.
    SDL_SetHint(SDL_HINT_VIDEO_X11_FORCE_EGL, "1");
    SDL_SetHint(SDL_HINT_OPENGL_ES_DRIVER, "1");
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        setError("SDL_InitSubSystem(VIDEO)");
        return 0;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);  // se dibuja en el EFB, no aquí
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);

    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
    if (cfg.fullscreen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    else flags |= SDL_WINDOW_RESIZABLE;
    sWindow = SDL_CreateWindow(cfg.title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, cfg.width, cfg.height, flags);
    if (!sWindow) {
        setError("SDL_CreateWindow");
        return 0;
    }
    sContext = SDL_GL_CreateContext(sWindow);
    if (!sContext) {
        setError("SDL_GL_CreateContext (GLES 3.2)");
        SDL_DestroyWindow(sWindow);
        sWindow = nullptr;
        return 0;
    }
    SDL_GL_MakeCurrent(sWindow, sContext);
    SDL_GL_SetSwapInterval(cfg.vsync ? 1 : 0);
    SDL_ShowCursor(SDL_DISABLE);
    port_log("host: %s | %s | %s", (const char*)glGetString(GL_VENDOR), (const char*)glGetString(GL_RENDERER),
             (const char*)glGetString(GL_VERSION));

    if (cfg.shaderCachePath && *cfg.shaderCachePath) {
        sShaderCache = cfg.shaderCachePath;
        gpu::setShaderCachePath(sShaderCache.c_str());
    }
    if (!gpu::renderer().init()) {
        sError = "el renderer GLES de Tuna no pudo iniciar";
        return 0;
    }
    sEfb = gpu::renderer().createTarget(640 * cfg.efbScale, 456 * cfg.efbScale);
    glGenFramebuffers(1, &sXfbReadFbo);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    SDL_GL_SwapWindow(sWindow);
    sInitialized = true;
    return 1;
}

extern "C" const char* tuna_host_error(void) { return sError.c_str(); }

extern "C" void tuna_host_shutdown(void) {
    if (!sInitialized) return;
    sInitialized = false;
    if (sXfbReadFbo) glDeleteFramebuffers(1, &sXfbReadFbo);
    sXfbReadFbo = 0;
    gpu::renderer().destroyTarget(sEfb);
    if (sContext) SDL_GL_DeleteContext(sContext);
    if (sWindow) SDL_DestroyWindow(sWindow);
    sContext = nullptr;
    sWindow = nullptr;
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

extern "C" void tuna_host_set_event_callback(TunaHostEventCallback callback, void* user) {
    sEventCallback = callback;
    sEventUser = user;
}

extern "C" int tuna_host_pump_events(void) {
    int quit = 0;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) quit = 1;
        if (sEventCallback) sEventCallback(&ev, sEventUser);
    }
    return quit;
}

extern "C" int tuna_host_present(int black) {
    if (!sInitialized) return 0;
    gpu::Renderer& r = gpu::renderer();
    int dw = 0, dh = 0;
    SDL_GL_GetDrawableSize(sWindow, &dw, &dh);

    if (black) {
        if (sShowingBlack) return 0;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, dw, dh);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        SDL_GL_SwapWindow(sWindow);
        sShowingBlack = true;
        sPresented++;
        return 1;
    }

    // Solo se dibuja cuando hay un cuadro nuevo: en la consola cada cuadro
    // repetido es GPU gastada. La pantalla conserva el anterior.
    if (!r.update() && !sShowingBlack) return 0;
    if (!r.hasFrame()) return 0;
    r.render(sEfb, nullptr, nullptr);
    const GLuint xfb = r.xfbTexture();
    const int xw = r.xfbWidth(), xh = r.xfbHeight();

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(0, 0, dw, dh);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    int x, y, w, h;
    if (xfb && xw > 0 && xh > 0) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, sXfbReadFbo);
        if (sXfbReadTex != xfb) {
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, xfb, 0);
            sXfbReadTex = xfb;
        }
        fitRect(xw, xh, dw, dh, x, y, w, h);
        glBlitFramebuffer(0, 0, xw, xh, x, y, x + w, y + h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    } else {
        // Sin copia al XFB todavía: el EFB tal cual.
        glBindFramebuffer(GL_READ_FRAMEBUFFER, sEfb.fbo);
        fitRect(sEfb.width, sEfb.height, dw, dh, x, y, w, h);
        glBlitFramebuffer(0, 0, sEfb.width, sEfb.height, x, y, x + w, y + h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    SDL_GL_SwapWindow(sWindow);
    sShowingBlack = false;
    sPresented++;
    return 1;
}

extern "C" void tuna_host_surface_size(uint32_t* width, uint32_t* height) {
    int w = 0, h = 0;
    if (sWindow) SDL_GL_GetDrawableSize(sWindow, &w, &h);
    if (width) *width = (uint32_t)w;
    if (height) *height = (uint32_t)h;
}

extern "C" uint64_t tuna_host_presented_frames(void) { return sPresented; }
