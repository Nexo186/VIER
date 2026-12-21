// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
// Phase 13 additions (glMapBufferRange/glUnmapBuffer for the PBO ring): DeepSeek V4.1 Flash 1214 Free; reviewed: not yet reviewed
#pragma once
// Internal OpenGL 4.5 context + function loading for the GPU compositor.
// Not part of the public render API: GpuCompositor hides it behind a pimpl.

#include <memory>
#include <string>

#ifdef VIER_HAS_GL

#include "gl_compat.hpp"

#ifdef _WIN32
#define VIER_GLAPI __stdcall
#else
#define VIER_GLAPI
#endif

namespace vier::gl {

using ProcLoader = void* (*)(const char* name);

// The OpenGL 4.5 entry points not exported by the Windows 1.1 ICD.
#define VIER_GL_FUNCTIONS(X) \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture) \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays) \
    X(PFNGLGENBUFFERSPROC, glGenBuffers) \
    X(PFNGLBINDBUFFERPROC, glBindBuffer) \
    X(PFNGLBUFFERDATAPROC, glBufferData) \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) \
    X(PFNGLCREATESHADERPROC, glCreateShader) \
    X(PFNGLSHADERSOURCEPROC, glShaderSource) \
    X(PFNGLCOMPILESHADERPROC, glCompileShader) \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) \
    X(PFNGLATTACHSHADERPROC, glAttachShader) \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram) \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) \
    X(PFNGLDELETESHADERPROC, glDeleteShader) \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram) \
    X(PFNGLUSEPROGRAMPROC, glUseProgram) \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
    X(PFNGLUNIFORM1IPROC, glUniform1i) \
    X(PFNGLUNIFORM1FPROC, glUniform1f) \
    X(PFNGLUNIFORM2FPROC, glUniform2f) \
    X(PFNGLUNIFORM3FPROC, glUniform3f) \
    X(PFNGLUNIFORM4FPROC, glUniform4f) \
    X(PFNGLUNIFORM1FVPROC, glUniform1fv) \
    X(PFNGLUNIFORM2FVPROC, glUniform2fv) \
    X(PFNGLMAPBUFFERRANGEPROC, glMapBufferRange) \
    X(PFNGLUNMAPBUFFERPROC, glUnmapBuffer)

struct Api {
#define VIER_GL_DECL(type, name) type name = nullptr;
    VIER_GL_FUNCTIONS(VIER_GL_DECL)
#undef VIER_GL_DECL
    bool load(ProcLoader loader);
};

class Context {
public:
    virtual ~Context() = default;
    virtual bool makeCurrent() = 0;
    virtual void doneCurrent() = 0;
    virtual std::string renderer() const = 0;
    virtual std::string version() const = 0;
    virtual ProcLoader loader() const = 0;
    Api api;
};

// Creates a hidden OpenGL 4.5 core context (WGL on Windows, EGL on Linux).
// Returns nullptr and fills error when no 4.5 context can be created.
std::unique_ptr<Context> createContext(std::string& error);

} // namespace vier::gl

#endif // VIER_HAS_GL
