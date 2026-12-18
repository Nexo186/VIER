// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
#include "gl_context.hpp"

#if defined(VIER_HAS_GL) && !defined(_WIN32) && defined(VIER_HAS_EGL)

#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <dlfcn.h>

#ifndef EGL_CONTEXT_MAJOR_VERSION
#define EGL_CONTEXT_MAJOR_VERSION EGL_CONTEXT_MAJOR_VERSION_KHR
#endif
#ifndef EGL_CONTEXT_MINOR_VERSION
#define EGL_CONTEXT_MINOR_VERSION EGL_CONTEXT_MINOR_VERSION_KHR
#endif
#ifndef EGL_CONTEXT_OPENGL_PROFILE_MASK
#define EGL_CONTEXT_OPENGL_PROFILE_MASK EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR
#endif
#ifndef EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT
#define EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR
#endif

namespace vier::gl {
namespace {

void* eglProc(const char* name) {
    void* p = reinterpret_cast<void*>(eglGetProcAddress(name));
    if (p) return p;
    return dlsym(RTLD_DEFAULT, name);
}

class EglContext : public Context {
public:
    ~EglContext() override {
        if (eglGetCurrentContext() == ctx_) eglMakeCurrent(prevDpy_, prevSurf_, prevSurf_, prevCtx_);
        if (ctx_ != EGL_NO_CONTEXT) eglDestroyContext(dpy_, ctx_);
        if (surf_ != EGL_NO_SURFACE) eglDestroySurface(dpy_, surf_);
        if (dpy_ != EGL_NO_DISPLAY) eglTerminate(dpy_);
    }

    bool init(std::string& error) {
        dpy_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (dpy_ == EGL_NO_DISPLAY) { error = "no EGL display"; return false; }
        EGLint major = 0, minor = 0;
        if (!eglInitialize(dpy_, &major, &minor)) { error = "eglInitialize failed"; return false; }
        if (!eglBindAPI(EGL_OPENGL_API)) { error = "EGL cannot bind the OpenGL API"; return false; }
        const EGLint cfgAttribs[] = {
            EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
            EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
            EGL_NONE};
        EGLConfig cfg = nullptr;
        EGLint count = 0;
        if (!eglChooseConfig(dpy_, cfgAttribs, &cfg, 1, &count) || count == 0) {
            error = "no EGL config for OpenGL RGBA8";
            return false;
        }
        const EGLint pbAttribs[] = {EGL_WIDTH, 8, EGL_HEIGHT, 8, EGL_NONE};
        surf_ = eglCreatePbufferSurface(dpy_, cfg, pbAttribs);
        const EGLint ctxAttribs[] = {
            EGL_CONTEXT_MAJOR_VERSION, 4,
            EGL_CONTEXT_MINOR_VERSION, 5,
            EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
            EGL_NONE};
        ctx_ = eglCreateContext(dpy_, cfg, EGL_NO_CONTEXT, ctxAttribs);
        if (ctx_ == EGL_NO_CONTEXT) { error = "EGL could not create an OpenGL 4.5 core context"; return false; }
        if (!eglMakeCurrent(dpy_, surf_, surf_, ctx_)) { error = "eglMakeCurrent failed"; return false; }
        const char* ver = reinterpret_cast<const char*>(glGetString(GL_VERSION));
        const char* ren = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        version_ = ver ? ver : "unknown";
        renderer_ = ren ? ren : "unknown";
        if (!api.load(eglProc)) { error = "could not load the OpenGL 4.5 entry points"; return false; }
        return true;
    }

    bool makeCurrent() override {
        prevDpy_ = eglGetCurrentDisplay();
        prevSurf_ = eglGetCurrentSurface(EGL_DRAW);
        prevCtx_ = eglGetCurrentContext();
        return eglMakeCurrent(dpy_, surf_, surf_, ctx_) == EGL_TRUE;
    }
    void doneCurrent() override {
        eglMakeCurrent(prevDpy_, prevSurf_, prevSurf_, prevCtx_);
    }
    std::string renderer() const override { return renderer_; }
    std::string version() const override { return version_; }
    ProcLoader loader() const override { return eglProc; }

private:
    EGLDisplay dpy_ = EGL_NO_DISPLAY;
    EGLSurface surf_ = EGL_NO_SURFACE;
    EGLContext ctx_ = EGL_NO_CONTEXT;
    EGLDisplay prevDpy_ = EGL_NO_DISPLAY;
    EGLSurface prevSurf_ = EGL_NO_SURFACE;
    EGLContext prevCtx_ = EGL_NO_CONTEXT;
    std::string renderer_ = "unknown";
    std::string version_ = "unknown";
};

} // namespace

std::unique_ptr<Context> createContext(std::string& error) {
    auto ctx = std::make_unique<EglContext>();
    if (!ctx->init(error)) return nullptr;
    return ctx;
}

} // namespace vier::gl

#endif // VIER_HAS_GL && !_WIN32 && VIER_HAS_EGL
