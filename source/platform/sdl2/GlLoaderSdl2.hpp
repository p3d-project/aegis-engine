/**
 * @file    GlLoaderSdl2.hpp
 * @brief   Zero-dependency OpenGL 3.3 Core function loader via SDL_GL_GetProcAddress for Windows & Linux.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#ifdef __APPLE__
#include <OpenGL/gl3.h>

namespace aegis::hal::sdl2
{
inline bool loadGlFunctions()
{
    return true;
}
} // namespace aegis::hal::sdl2

#else

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define Rectangle Win32GdiRectangle
#endif

#include <SDL_opengl.h>
#include <SDL_video.h>
#include <cstdio>

#ifdef _WIN32
#undef Rectangle
#endif

namespace aegis::hal::sdl2::gl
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

} // namespace aegis::hal::sdl2::gl

namespace aegis::hal::sdl2
{

inline bool loadGlFunctions()
{
    bool ok = true;
#define AE_LOAD_GL_PTR(type, name)                                                                                     \
    gl::name = reinterpret_cast<type>(SDL_GL_GetProcAddress("gl" #name));                                              \
    if (gl::name == nullptr)                                                                                           \
    {                                                                                                                  \
        std::fprintf(stderr, "[GlLoaderSdl2] Failed to load OpenGL 3.3 function: gl%s\n", #name);                      \
        ok = false;                                                                                                    \
    }
    AE_GL_FUNC_LIST(AE_LOAD_GL_PTR)
#undef AE_LOAD_GL_PTR
    return ok;
}

} // namespace aegis::hal::sdl2

#define glActiveTexture aegis::hal::sdl2::gl::ActiveTexture
#define glAttachShader aegis::hal::sdl2::gl::AttachShader
#define glBindBuffer aegis::hal::sdl2::gl::BindBuffer
#define glBindFramebuffer aegis::hal::sdl2::gl::BindFramebuffer
#define glBindRenderbuffer aegis::hal::sdl2::gl::BindRenderbuffer
#define glBindVertexArray aegis::hal::sdl2::gl::BindVertexArray
#define glBufferData aegis::hal::sdl2::gl::BufferData
#define glBufferSubData aegis::hal::sdl2::gl::BufferSubData
#define glCompileShader aegis::hal::sdl2::gl::CompileShader
#define glCreateProgram aegis::hal::sdl2::gl::CreateProgram
#define glCreateShader aegis::hal::sdl2::gl::CreateShader
#define glDeleteBuffers aegis::hal::sdl2::gl::DeleteBuffers
#define glDeleteFramebuffers aegis::hal::sdl2::gl::DeleteFramebuffers
#define glDeleteProgram aegis::hal::sdl2::gl::DeleteProgram
#define glDeleteRenderbuffers aegis::hal::sdl2::gl::DeleteRenderbuffers
#define glDeleteShader aegis::hal::sdl2::gl::DeleteShader
#define glDeleteVertexArrays aegis::hal::sdl2::gl::DeleteVertexArrays
#define glEnableVertexAttribArray aegis::hal::sdl2::gl::EnableVertexAttribArray
#define glFramebufferRenderbuffer aegis::hal::sdl2::gl::FramebufferRenderbuffer
#define glFramebufferTexture2D aegis::hal::sdl2::gl::FramebufferTexture2D
#define glGenBuffers aegis::hal::sdl2::gl::GenBuffers
#define glGenFramebuffers aegis::hal::sdl2::gl::GenFramebuffers
#define glGenRenderbuffers aegis::hal::sdl2::gl::GenRenderbuffers
#define glGenVertexArrays aegis::hal::sdl2::gl::GenVertexArrays
#define glGetShaderInfoLog aegis::hal::sdl2::gl::GetShaderInfoLog
#define glGetShaderiv aegis::hal::sdl2::gl::GetShaderiv
#define glGetUniformLocation aegis::hal::sdl2::gl::GetUniformLocation
#define glLinkProgram aegis::hal::sdl2::gl::LinkProgram
#define glRenderbufferStorage aegis::hal::sdl2::gl::RenderbufferStorage
#define glShaderSource aegis::hal::sdl2::gl::ShaderSource
#define glUniform1f aegis::hal::sdl2::gl::Uniform1f
#define glUniform1i aegis::hal::sdl2::gl::Uniform1i
#define glUniform2f aegis::hal::sdl2::gl::Uniform2f
#define glUniform3fv aegis::hal::sdl2::gl::Uniform3fv
#define glUniformMatrix4fv aegis::hal::sdl2::gl::UniformMatrix4fv
#define glUseProgram aegis::hal::sdl2::gl::UseProgram
#define glVertexAttribPointer aegis::hal::sdl2::gl::VertexAttribPointer

#endif // __APPLE__
