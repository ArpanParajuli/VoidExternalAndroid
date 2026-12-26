#pragma once
// render.h — Universal EGL + ImGui render loop for the SurfaceFlinger overlay.
// Supports OpenGL ES 3.0 with automatic fallback to ES 2.0 on older/budget
// GPUs, applies EGL_NATIVE_VISUAL_ID geometry to ANativeWindow for proper alpha
// compositing across OEM drivers, and scales UI cleanly to display size.

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <android/native_window.h>
#include <unistd.h>

#include <cfloat>
#include <functional>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "fonts/CascadiaCode.h"
#include "input.h"

#ifdef VOID_RELEASE
#define RDR_LOG(...) ((void)0)
#define RDR_ERR(...) ((void)0)
#else
#define RDR_LOG(...) __android_log_print(ANDROID_LOG_INFO, "PerfOvl", __VA_ARGS__)
#define RDR_ERR(...) __android_log_print(ANDROID_LOG_ERROR, "PerfOvl", __VA_ARGS__)
#endif

namespace render {

struct Egl {
    EGLDisplay dpy = EGL_NO_DISPLAY;
    EGLConfig cfg = nullptr;
    EGLContext ctx = EGL_NO_CONTEXT;
    EGLSurface surf = EGL_NO_SURFACE;
    ANativeWindow* bound = nullptr;
    int w = 0, h = 0;
    int glesVer = 3;
};

inline bool choose_cfg(Egl& e, EGLint renderableBit) {
    const EGLint cfgAttr[] = {
        EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, renderableBit,
        EGL_RED_SIZE,        8,
        EGL_GREEN_SIZE,      8,
        EGL_BLUE_SIZE,       8,
        EGL_ALPHA_SIZE,      8,
        EGL_DEPTH_SIZE,      0,
        EGL_STENCIL_SIZE,    0,
        EGL_NONE,
    };
    EGLint n = 0;
    if (eglChooseConfig(e.dpy, cfgAttr, &e.cfg, 1, &n) && n >= 1 && e.cfg)
        return true;

    // Fallback without explicit renderable bit (some virtual/budget GPUs)
    const EGLint minAttr[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE,     8,
        EGL_GREEN_SIZE,   8,
        EGL_BLUE_SIZE,    8,
        EGL_ALPHA_SIZE,   8,
        EGL_NONE,
    };
    n = 0;
    return eglChooseConfig(e.dpy, minAttr, &e.cfg, 1, &n) && n >= 1 && e.cfg;
}

inline bool up(Egl& e) {
    e.dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (e.dpy == EGL_NO_DISPLAY) {
        RDR_ERR("eglGetDisplay failed");
        return false;
    }
    EGLint maj = 0, min = 0;
    if (!eglInitialize(e.dpy, &maj, &min)) {
        RDR_ERR("eglInitialize failed 0x%x", (unsigned)eglGetError());
        return false;
    }

    if (choose_cfg(e, EGL_OPENGL_ES3_BIT)) {
        const EGLint ctxAttr3[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
        e.ctx = eglCreateContext(e.dpy, e.cfg, EGL_NO_CONTEXT, ctxAttr3);
        e.glesVer = 3;
    }
    if (e.ctx == EGL_NO_CONTEXT && choose_cfg(e, EGL_OPENGL_ES2_BIT)) {
        const EGLint ctxAttr2[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
        e.ctx = eglCreateContext(e.dpy, e.cfg, EGL_NO_CONTEXT, ctxAttr2);
        e.glesVer = 2;
    }
    if (e.ctx == EGL_NO_CONTEXT) {
        RDR_ERR("eglCreateContext failed 0x%x", (unsigned)eglGetError());
        return false;
    }
    RDR_LOG("egl up %d.%d (GLES%d)", (int)maj, (int)min, e.glesVer);
    return true;
}

inline void unbind(Egl& e) {
    if (e.surf != EGL_NO_SURFACE) {
        eglMakeCurrent(e.dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        eglDestroySurface(e.dpy, e.surf);
        e.surf = EGL_NO_SURFACE;
    }
    e.bound = nullptr;
}

inline bool bind(Egl& e, ANativeWindow* win, int w, int h) {
    if (e.surf != EGL_NO_SURFACE) unbind(e);

    EGLint visualFmt = 0;
    if (eglGetConfigAttrib(e.dpy, e.cfg, EGL_NATIVE_VISUAL_ID, &visualFmt) && visualFmt > 0) {
        ANativeWindow_setBuffersGeometry(win, 0, 0, visualFmt);
    }

    e.surf = eglCreateWindowSurface(e.dpy, e.cfg, win, nullptr);
    if (e.surf == EGL_NO_SURFACE) {
        RDR_ERR("eglCreateWindowSurface failed 0x%x", (unsigned)eglGetError());
        return false;
    }
    if (!eglMakeCurrent(e.dpy, e.surf, e.surf, e.ctx)) {
        RDR_ERR("eglMakeCurrent failed 0x%x", (unsigned)eglGetError());
        unbind(e);
        return false;
    }
    eglSwapInterval(e.dpy, 1);
    e.bound = win;
    e.w = w;
    e.h = h;
    return true;
}

inline bool setup(int w, int h, int glesVer, const std::function<void()>& onStyle = nullptr) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.DisplaySize = ImVec2((float)w, (float)h);

    const float shortSide = (float)(w < h ? w : h);
    const float uiScale = shortSide > 100.0f ? (shortSide / 1080.0f) : 1.0f;
    const float clampedScale = uiScale < 0.75f ? 0.75f : (uiScale > 1.65f ? 1.65f : uiScale);
    const float fontPx = 36.0f * clampedScale;

    if (onStyle) {
        onStyle();
    } else {
        ImGui::StyleColorsDark();
    }
    ImGui::GetStyle().ScaleAllSizes(clampedScale * 1.38f);

    ImFontConfig fcfg;
    fcfg.OversampleH = 2;
    fcfg.OversampleV = 2;
    io.Fonts->AddFontFromMemoryTTF((void*)CascadiaCode_data, (int)CascadiaCode_size, fontPx, &fcfg, nullptr);

    ImGui_ImplOpenGL3_Init(glesVer >= 3 ? "#version 300 es" : "#version 100");
    RDR_LOG("imgui up, font %.1fpx scale %.2f", fontPx, clampedScale);
    return true;
}

inline void run(ANativeWindow* win, int w, int h,
                const std::function<void(ImDrawList*, int, int)>& draw,
                const std::function<bool()>& alive = nullptr,
                const std::function<bool()>& visible = nullptr,
                const std::function<void()>& onStyle = nullptr,
                const std::function<void()>& onTick = nullptr) {
    Egl e;
    if (!up(e)) return;
    if (!bind(e, win, w, h)) {
        RDR_LOG("egl bind failed");
        return;
    }
    if (!setup(w, h, e.glesVer, onStyle)) {
        RDR_LOG("imgui setup failed");
        unbind(e);
        return;
    }

    RDR_LOG("render loop start %dx%d", w, h);
    unsigned frames = 0;
    for (;;) {
        if (alive && !alive()) break;

        const int cw = ANativeWindow_getWidth(win);
        const int ch = ANativeWindow_getHeight(win);
        if (cw > 0 && ch > 0 && (cw != e.w || ch != e.h)) {
            e.w = cw;
            e.h = ch;
            RDR_LOG("surface size %dx%d", cw, ch);
        }
        if (e.w <= 0 || e.h <= 0) break;

        if (onTick) onTick();

        const bool show = !visible || visible();

        glViewport(0, 0, e.w, e.h);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        if (show) {
            ImGuiIO& io = ImGui::GetIO();
            io.DisplaySize = ImVec2((float)e.w, (float)e.h);
            io.DeltaTime = 1.0f / 60.0f;
            {
                touch::State& ts = touch::st();
                ts.screenW.store(e.w);
                ts.screenH.store(e.h);
                if (ts.active.load()) {
                    io.AddMousePosEvent((float)ts.x.load(), (float)ts.y.load());
                    io.AddMouseButtonEvent(0, ts.down.load());
                } else {
                    io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
                    io.AddMouseButtonEvent(0, false);
                }
            }

            ImGui_ImplOpenGL3_NewFrame();
            ImGui::NewFrame();
            draw(ImGui::GetBackgroundDrawList(), e.w, e.h);
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        } else {
            touch::State& ts = touch::st();
            ts.screenW.store(e.w);
            ts.screenH.store(e.h);
            ts.active.store(false);
            ts.down.store(false);
            ts.mw.store(0);
            ts.mh.store(0);
        }
        eglSwapBuffers(e.dpy, e.surf);

        if (!show) {
            usleep(100 * 1000);
            continue;
        }
        if ((++frames % 300) == 0) RDR_LOG("frame %u", frames);
    }
    RDR_LOG("render loop exit");
}

}  // namespace render
