/**
 * @file    GlLoaderSdl3.hpp
 * @brief   Cross-platform OpenGL 3.3 Core / WebGL 2.0 header and SDL3 runtime loader.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#if defined(__EMSCRIPTEN__)

#define AE_USE_GLES3 1
#include <GLES3/gl3.h>

namespace aegis::hal::sdl3
{
/**
 * @brief Loads OpenGL 3.3 Core / WebGL 2.0 function pointers via SDL3 (no-op on Emscripten/macOS).
 * @return True if all required OpenGL entry points are available.
 */
inline bool loadGlFunctions()
{
    return true;
}
} // namespace aegis::hal::sdl3

#elif defined(__APPLE__)

#define AE_USE_GLES3 0
#include <OpenGL/gl3.h>

namespace aegis::hal::sdl3
{
/**
 * @brief Loads OpenGL 3.3 Core / WebGL 2.0 function pointers via SDL3 (no-op on Emscripten/macOS).
 * @return True if all required OpenGL entry points are available.
 */
inline bool loadGlFunctions()
{
    return true;
}
} // namespace aegis::hal::sdl3

#else

#define AE_USE_GLES3 0

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define Rectangle Win32GdiRectangle
#endif

#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_video.h>
#include <cstdio>

#ifdef _WIN32
#undef Rectangle
#endif

namespace aegis::hal::sdl3::gl
{

#define AE_GL_FUNC_LIST(X)                                                                                             \
    X(PFNGLACTIVETEXTUREPROC, ActiveTexture)                                                                           \
    X(PFNGLATTACHSHADERPROC, AttachShader)                                                                             \
    X(PFNGLBINDBUFFERPROC, BindBuffer)                                                                                 \
    X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer)                                                                       \
    X(PFNGLBINDRENDERBUFFERPROC, BindRenderbuffer)                                                                     \
    X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray)                                                                       \
    X(PFNGLBUFFERDATAPROC, BufferData)                                                                                 \
    X(PFNGLBUFFERSUBDATAPROC, BufferSubData)                                                                           \
    X(PFNGLCOMPILESHADERPROC, CompileShader)                                                                           \
    X(PFNGLCREATEPROGRAMPROC, CreateProgram)                                                                           \
    X(PFNGLCREATESHADERPROC, CreateShader)                                                                             \
    X(PFNGLDELETEBUFFERSPROC, DeleteBuffers)                                                                           \
    X(PFNGLDELETEFRAMEBUFFERSPROC, DeleteFramebuffers)                                                                 \
    X(PFNGLDELETEPROGRAMPROC, DeleteProgram)                                                                           \
    X(PFNGLDELETERENDERBUFFERSPROC, DeleteRenderbuffers)                                                               \
    X(PFNGLDELETESHADERPROC, DeleteShader)                                                                             \
    X(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays)                                                                 \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray)                                                       \
    X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, FramebufferRenderbuffer)                                                       \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D)                                                             \
    X(PFNGLGENBUFFERSPROC, GenBuffers)                                                                                 \
    X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers)                                                                       \
    X(PFNGLGENRENDERBUFFERSPROC, GenRenderbuffers)                                                                     \
    X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays)                                                                       \
    X(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog)                                                                   \
    X(PFNGLGETPROGRAMIVPROC, GetProgramiv)                                                                             \
    X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog)                                                                     \
    X(PFNGLGETSHADERIVPROC, GetShaderiv)                                                                               \
    X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation)                                                                 \
    X(PFNGLLINKPROGRAMPROC, LinkProgram)                                                                               \
    X(PFNGLRENDERBUFFERSTORAGEPROC, RenderbufferStorage)                                                               \
    X(PFNGLSHADERSOURCEPROC, ShaderSource)                                                                             \
    X(PFNGLUNIFORM1FPROC, Uniform1f)                                                                                   \
    X(PFNGLUNIFORM1IPROC, Uniform1i)                                                                                   \
    X(PFNGLUNIFORM2FPROC, Uniform2f)                                                                                   \
    X(PFNGLUNIFORM3FVPROC, Uniform3fv)                                                                                 \
    X(PFNGLUNIFORMMATRIX4FVPROC, UniformMatrix4fv)                                                                     \
    X(PFNGLUSEPROGRAMPROC, UseProgram)                                                                                 \
    X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer)

#define AE_DECLARE_GL_PTR(type, name) inline type name = nullptr;
AE_GL_FUNC_LIST(AE_DECLARE_GL_PTR)
#undef AE_DECLARE_GL_PTR

} // namespace aegis::hal::sdl3::gl

namespace aegis::hal::sdl3
{

/**
 * @brief Loads OpenGL 3.3 Core function pointers at runtime via SDL_GL_GetProcAddress.
 * @return True if all required OpenGL entry points loaded successfully.
 */
inline bool loadGlFunctions()
{
    bool ok = true;
#define AE_LOAD_GL_PTR(type, name)                                                                                     \
    gl::name = reinterpret_cast<type>(SDL_GL_GetProcAddress("gl" #name));                                              \
    if (gl::name == nullptr)                                                                                           \
    {                                                                                                                  \
        std::fprintf(stderr, "[GlLoaderSdl3] Failed to load OpenGL 3.3 function: gl%s\n", #name);                      \
        ok = false;                                                                                                    \
    }
    AE_GL_FUNC_LIST(AE_LOAD_GL_PTR)
#undef AE_LOAD_GL_PTR
    return ok;
}

} // namespace aegis::hal::sdl3

#define glActiveTexture aegis::hal::sdl3::gl::ActiveTexture
#define glAttachShader aegis::hal::sdl3::gl::AttachShader
#define glBindBuffer aegis::hal::sdl3::gl::BindBuffer
#define glBindFramebuffer aegis::hal::sdl3::gl::BindFramebuffer
#define glBindRenderbuffer aegis::hal::sdl3::gl::BindRenderbuffer
#define glBindVertexArray aegis::hal::sdl3::gl::BindVertexArray
#define glBufferData aegis::hal::sdl3::gl::BufferData
#define glBufferSubData aegis::hal::sdl3::gl::BufferSubData
#define glCompileShader aegis::hal::sdl3::gl::CompileShader
#define glCreateProgram aegis::hal::sdl3::gl::CreateProgram
#define glCreateShader aegis::hal::sdl3::gl::CreateShader
#define glDeleteBuffers aegis::hal::sdl3::gl::DeleteBuffers
#define glDeleteFramebuffers aegis::hal::sdl3::gl::DeleteFramebuffers
#define glDeleteProgram aegis::hal::sdl3::gl::DeleteProgram
#define glDeleteRenderbuffers aegis::hal::sdl3::gl::DeleteRenderbuffers
#define glDeleteShader aegis::hal::sdl3::gl::DeleteShader
#define glDeleteVertexArrays aegis::hal::sdl3::gl::DeleteVertexArrays
#define glEnableVertexAttribArray aegis::hal::sdl3::gl::EnableVertexAttribArray
#define glFramebufferRenderbuffer aegis::hal::sdl3::gl::FramebufferRenderbuffer
#define glFramebufferTexture2D aegis::hal::sdl3::gl::FramebufferTexture2D
#define glGenBuffers aegis::hal::sdl3::gl::GenBuffers
#define glGenFramebuffers aegis::hal::sdl3::gl::GenFramebuffers
#define glGenRenderbuffers aegis::hal::sdl3::gl::GenRenderbuffers
#define glGenVertexArrays aegis::hal::sdl3::gl::GenVertexArrays
#define glGetProgramInfoLog aegis::hal::sdl3::gl::GetProgramInfoLog
#define glGetProgramiv aegis::hal::sdl3::gl::GetProgramiv
#define glGetShaderInfoLog aegis::hal::sdl3::gl::GetShaderInfoLog
#define glGetShaderiv aegis::hal::sdl3::gl::GetShaderiv
#define glGetUniformLocation aegis::hal::sdl3::gl::GetUniformLocation
#define glLinkProgram aegis::hal::sdl3::gl::LinkProgram
#define glRenderbufferStorage aegis::hal::sdl3::gl::RenderbufferStorage
#define glShaderSource aegis::hal::sdl3::gl::ShaderSource
#define glUniform1f aegis::hal::sdl3::gl::Uniform1f
#define glUniform1i aegis::hal::sdl3::gl::Uniform1i
#define glUniform2f aegis::hal::sdl3::gl::Uniform2f
#define glUniform3fv aegis::hal::sdl3::gl::Uniform3fv
#define glUniformMatrix4fv aegis::hal::sdl3::gl::UniformMatrix4fv
#define glUseProgram aegis::hal::sdl3::gl::UseProgram
#define glVertexAttribPointer aegis::hal::sdl3::gl::VertexAttribPointer

#endif
