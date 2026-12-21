// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
#include "gl_context.hpp"

#ifdef VIER_HAS_GL
#ifdef _WIN32

#include <cstring>
#include "gl_compat.hpp"

namespace vier::gl {
namespace {

LRESULT CALLBACK vierWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    return DefWindowProcA(hwnd, msg, wp, lp);
}

void* win32Proc(const char* name) {
    void* p = reinterpret_cast<void*>(wglGetProcAddress(name));
    if (p && p != reinterpret_cast<void*>(1) && p != reinterpret_cast<void*>(2) &&
        p != reinterpret_cast<void*>(3) && p != reinterpret_cast<void*>(-1))
        return p;
    static HMODULE gl = LoadLibraryA("opengl32.dll");
    return gl ? reinterpret_cast<void*>(GetProcAddress(gl, name)) : nullptr;
}

class Win32Context : public Context {
public:
    ~Win32Context() override {
        if (rc_) {
            if (wglGetCurrentContext() == rc_) wglMakeCurrent(prevDc_, prevRc_);
            wglDeleteContext(rc_);
        }
        if (dc_ && hwnd_) ReleaseDC(hwnd_, dc_);
        if (hwnd_) DestroyWindow(hwnd_);
    }

    bool init(std::string& error) {
        static const char* kClass = "VIER_GL_OFFSCREEN";
        static ATOM atom = 0;
        if (!atom) {
            WNDCLASSA wc{};
            wc.lpfnWndProc = vierWndProc;
            wc.hInstance = GetModuleHandleA(nullptr);
            wc.lpszClassName = kClass;
            atom = RegisterClassA(&wc);
        }
        hwnd_ = CreateWindowA(kClass, "vier-gl", WS_OVERLAPPEDWINDOW, 0, 0, 8, 8,
                              nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
        if (!hwnd_) { error = "could not create the hidden GL window"; return false; }
        dc_ = GetDC(hwnd_);
        if (!dc_) { error = "could not get the GL window DC"; return false; }

        PIXELFORMATDESCRIPTOR pfd{};
        pfd.nSize = sizeof(pfd);
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = 32;
        pfd.cAlphaBits = 8;
        pfd.iLayerType = PFD_MAIN_PLANE;
        int pf = ChoosePixelFormat(dc_, &pfd);
        if (!pf || !SetPixelFormat(dc_, pf, &pfd)) {
            error = "no usable OpenGL pixel format";
            return false;
        }

        HGLRC dummy = wglCreateContext(dc_);
        if (!dummy) { error = "wglCreateContext failed"; return false; }
        wglMakeCurrent(dc_, dummy);
        using CreateContextAttribs = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
        PROC proc = wglGetProcAddress("wglCreateContextAttribsARB");
        CreateContextAttribs createAttribs = nullptr;
        static_assert(sizeof(createAttribs) == sizeof(proc), "function pointer size");
        std::memcpy(&createAttribs, &proc, sizeof(createAttribs));
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(dummy);
        if (!createAttribs) {
            error = "wglCreateContextAttribsARB is unavailable (no OpenGL 4.5 capable driver)";
            return false;
        }
        const int attribs[] = {
            WGL_CONTEXT_MAJOR_VERSION_ARB, 4,
            WGL_CONTEXT_MINOR_VERSION_ARB, 5,
            WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
            0};
        rc_ = createAttribs(dc_, nullptr, attribs);
        if (!rc_) {
            error = "the driver refused an OpenGL 4.5 core context";
            return false;
        }
        if (!wglMakeCurrent(dc_, rc_)) { error = "wglMakeCurrent failed"; return false; }
        const char* ver = reinterpret_cast<const char*>(glGetString(GL_VERSION));
        const char* ren = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        version_ = ver ? ver : "unknown";
        renderer_ = ren ? ren : "unknown";
        if (!api.load(win32Proc)) { error = "could not load the OpenGL 4.5 entry points"; return false; }
        return true;
    }

    bool makeCurrent() override {
        prevDc_ = wglGetCurrentDC();
        prevRc_ = wglGetCurrentContext();
        return wglMakeCurrent(dc_, rc_) == TRUE;
    }
    void doneCurrent() override { wglMakeCurrent(prevDc_, prevRc_); }
    std::string renderer() const override { return renderer_; }
    std::string version() const override { return version_; }
    ProcLoader loader() const override { return win32Proc; }

private:
    HWND hwnd_ = nullptr;
    HDC dc_ = nullptr;
    HGLRC rc_ = nullptr;
    HDC prevDc_ = nullptr;
    HGLRC prevRc_ = nullptr;
    std::string renderer_ = "unknown";
    std::string version_ = "unknown";
};

} // namespace

std::unique_ptr<Context> createContext(std::string& error) {
    auto ctx = std::make_unique<Win32Context>();
    if (!ctx->init(error)) return nullptr;
    return ctx;
}

} // namespace vier::gl

#endif // _WIN32
#endif // VIER_HAS_GL
