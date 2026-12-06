/**
 * @file    SystemSdl3.cpp
 * @brief   Multi-platform SDL3 implementation of aegis::hal::System (Desktop, Web, 3DS, Android, iOS).
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/System.hpp"
#include "platform/sdl3/Sdl3Internal.hpp"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace aegis::hal
{
namespace
{
SDL_Window* gWindow = nullptr;
SDL_GLContext gGlContext = nullptr;
GLuint gDefaultFramebuffer = 0;
GLuint gPresentProgram = 0;
GLuint gPresentVao = 0;
GLuint gPresentVbo = 0;
GLuint gScreenTextures[2] = {0, 0};
uint32_t gScreenRgba[2][sdl3::kScreenWidth * sdl3::kScreenHeight]{};

volatile int32_t gFrameCounter = 0;
bool gQuitRequested = false;
uint64_t gPerfFreq = 0;
uint64_t gFrameStartTicks = 0;
int gWindowW = sdl3::kScreenWidth * 2;
int gWindowH = sdl3::kScreenHeight * 4;

#if AE_USE_GLES3
constexpr const char* kPresentVertSrc = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
out vec2 vUv;
void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
    vUv = aUv;
}
)";

constexpr const char* kPresentFragSrc = R"(#version 300 es
precision highp float;
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uTopTex;
uniform sampler2D uBotTex;
void main() {
    if (vUv.y < 0.5) {
        fragColor = texture(uTopTex, vec2(vUv.x, vUv.y * 2.0));
    } else {
        fragColor = texture(uBotTex, vec2(vUv.x, (vUv.y - 0.5) * 2.0));
    }
}
)";
#else
constexpr const char* kPresentVertSrc = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
out vec2 vUv;
void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
    vUv = aUv;
}
)";

constexpr const char* kPresentFragSrc = R"(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uTopTex;
uniform sampler2D uBotTex;
void main() {
    if (vUv.y < 0.5) {
        fragColor = texture(uTopTex, vec2(vUv.x, vUv.y * 2.0));
    } else {
        fragColor = texture(uBotTex, vec2(vUv.x, (vUv.y - 0.5) * 2.0));
    }
}
)";
#endif

GLuint compileShader(GLenum type, const char* src)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char logBuf[512];
        glGetShaderInfoLog(shader, sizeof(logBuf), nullptr, logBuf);
        std::fprintf(stderr, "[SystemSdl3] Shader compile error: %s\n", logBuf);
    }
    return shader;
}

void initPresentPipeline()
{
    GLuint vs = compileShader(GL_VERTEX_SHADER, kPresentVertSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, kPresentFragSrc);
    gPresentProgram = glCreateProgram();
    glAttachShader(gPresentProgram, vs);
    glAttachShader(gPresentProgram, fs);
    glLinkProgram(gPresentProgram);
    glDeleteShader(vs);
    glDeleteShader(fs);

    glGenVertexArrays(1, &gPresentVao);
    glGenBuffers(1, &gPresentVbo);
    static constexpr float kQuadVerts[16] = {
        -1.0f,
        1.0f,
        0.0f,
        0.0f,
        1.0f,
        1.0f,
        1.0f,
        0.0f,
        -1.0f,
        -1.0f,
        0.0f,
        1.0f,
        1.0f,
        -1.0f,
        1.0f,
        1.0f,
    };
    glBindVertexArray(gPresentVao);
    glBindBuffer(GL_ARRAY_BUFFER, gPresentVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuadVerts), kQuadVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    glGenTextures(2, gScreenTextures);
    for (int i = 0; i < 2; ++i)
    {
        glBindTexture(GL_TEXTURE_2D, gScreenTextures[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,
                     0,
                     GL_RGBA8,
                     sdl3::kScreenWidth,
                     sdl3::kScreenHeight,
                     0,
                     GL_RGBA,
                     GL_UNSIGNED_BYTE,
                     gScreenRgba[i]);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

std::string resolveDataPath(int argc, char* argv[])
{
#ifdef __EMSCRIPTEN__
    (void)argc;
    (void)argv;
    return "/data/";
#else
    namespace fs = std::filesystem;
    for (int i = 1; i + 1 < argc; ++i)
    {
        if (argv[i] != nullptr && std::string(argv[i]) == "--data" && argv[i + 1] != nullptr)
        {
            std::string p = fs::path(argv[i + 1]).generic_string();
            if (!p.empty() && p.back() != '/')
            {
                p.push_back('/');
            }
            return p;
        }
    }

    if (const char* base = SDL_GetBasePath())
    {
        fs::path bundleData = fs::path(base) / "data";
        if (fs::exists(bundleData) && fs::is_directory(bundleData))
        {
            return fs::canonical(bundleData).generic_string() + "/";
        }
    }

#ifdef __ANDROID__
    if (const char* internalPath = SDL_GetAndroidInternalStoragePath())
    {
        std::string p = fs::path(internalPath).generic_string();
        if (!p.empty() && p.back() != '/')
        {
            p.push_back('/');
        }
        return p + "data/";
    }
#endif

    const char* candidates[] = {
        "./data",
        "../data",
        "../../data",
        "../../../data",
    };
    for (const char* cand : candidates)
    {
        if (fs::exists(cand) && fs::is_directory(cand))
        {
            return fs::canonical(cand).generic_string() + "/";
        }
    }

    if (argc > 0 && argv[0] != nullptr)
    {
        fs::path exeDir = fs::path(argv[0]).parent_path();
        for (int depth = 0; depth < 5 && !exeDir.empty(); ++depth)
        {
            fs::path cand = exeDir / "data";
            if (fs::exists(cand) && fs::is_directory(cand))
            {
                return fs::canonical(cand).generic_string() + "/";
            }
            exeDir = exeDir.parent_path();
        }
    }
    return "./data/";
#endif
}

struct MainLoopContext
{
    void (*callback)(void*) = nullptr;
    void* userData = nullptr;
};

#ifdef __EMSCRIPTEN__
double gLastEmscriptenTimeMs = 0.0;
double gEmscriptenAccumMs = 0.0;

void emscriptenFrameTrampoline(void* arg)
{
    auto* ctx = static_cast<MainLoopContext*>(arg);
    if (shouldQuit())
    {
        emscripten_cancel_main_loop();
        return;
    }

    constexpr double kFrameMs = 1000.0 / 60.0;
    const double nowMs = emscripten_get_now();
    if (gLastEmscriptenTimeMs <= 0.0)
    {
        gLastEmscriptenTimeMs = nowMs;
        gEmscriptenAccumMs = kFrameMs;
    }
    else
    {
        double dtMs = nowMs - gLastEmscriptenTimeMs;
        gLastEmscriptenTimeMs = nowMs;
        if (dtMs > 100.0)
        {
            dtMs = 100.0;
        }
        gEmscriptenAccumMs += dtMs;
    }

    int steps = 0;
    while (gEmscriptenAccumMs >= kFrameMs && steps < 2)
    {
        beginFrame();
        if (ctx != nullptr && ctx->callback != nullptr)
        {
            ctx->callback(ctx->userData);
        }
        gEmscriptenAccumMs -= kFrameMs;
        ++steps;
    }
    if (steps > 0)
    {
        endFrame();
    }
}
#endif
} // namespace

bool initSystem(int argc, char* argv[], std::string& outDataBasePath)
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    {
        std::fprintf(stderr, "[SystemSdl3] SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        std::fprintf(stderr, "[SystemSdl3] Warning: SDL_INIT_AUDIO failed (continuing silent): %s\n", SDL_GetError());
    }

#if AE_USE_GLES3
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#ifdef __APPLE__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

#if defined(__APPLE__) && TARGET_OS_IPHONE
    const SDL_WindowFlags winFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#else
    const SDL_WindowFlags winFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#endif
    gWindow = SDL_CreateWindow("Persona 3 Dual (Aegis Engine SDL3)", gWindowW, gWindowH, winFlags);
    if (gWindow == nullptr)
    {
        std::fprintf(stderr, "[SystemSdl3] SDL_CreateWindow failed: %s\n", SDL_GetError());
        return false;
    }

    gGlContext = SDL_GL_CreateContext(gWindow);
    if (gGlContext == nullptr)
    {
        std::fprintf(stderr, "[SystemSdl3] SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        return false;
    }

    if (!sdl3::loadGlFunctions())
    {
        std::fprintf(stderr, "[SystemSdl3] OpenGL/GLES3 functions unavailable.\n");
        return false;
    }

    GLint boundFbo = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &boundFbo);
    gDefaultFramebuffer = static_cast<GLuint>(boundFbo);

    SDL_GL_SetSwapInterval(1);
    initPresentPipeline();

    sdl3::initInputSdl3();
    sdl3::initRenderer3DContext();

    std::srand(static_cast<unsigned int>(std::time(nullptr)));
    gPerfFreq = SDL_GetPerformanceFrequency();
    gFrameStartTicks = SDL_GetPerformanceCounter();
    gFrameCounter = 0;
    gQuitRequested = false;

    outDataBasePath = resolveDataPath(argc, argv);
    sdl3::setAudioDataBasePath(outDataBasePath);
    std::fprintf(stdout, "[SystemSdl3] Data base path: %s\n", outDataBasePath.c_str());
    return true;
}

void shutdownSystem()
{
    sdl3::shutdownRenderer3DContext();
    sdl3::shutdownInputSdl3();
    if (gScreenTextures[0] != 0)
    {
        glDeleteTextures(2, gScreenTextures);
        gScreenTextures[0] = 0;
        gScreenTextures[1] = 0;
    }
    if (gPresentVbo != 0)
    {
        glDeleteBuffers(1, &gPresentVbo);
        gPresentVbo = 0;
    }
    if (gPresentVao != 0)
    {
        glDeleteVertexArrays(1, &gPresentVao);
        gPresentVao = 0;
    }
    if (gPresentProgram != 0)
    {
        glDeleteProgram(gPresentProgram);
        gPresentProgram = 0;
    }
    if (gGlContext != nullptr)
    {
        SDL_GL_DestroyContext(gGlContext);
        gGlContext = nullptr;
    }
    if (gWindow != nullptr)
    {
        SDL_DestroyWindow(gWindow);
        gWindow = nullptr;
    }
    SDL_Quit();
}

bool shouldQuit()
{
    return gQuitRequested;
}

void beginFrame()
{
#ifndef __EMSCRIPTEN__
    // Pace to ~60 Hz (16.667 ms per frame) on non-browser targets
    if (gPerfFreq > 0)
    {
        const uint64_t targetTicks = gPerfFreq / 60u;
        const uint64_t now = SDL_GetPerformanceCounter();
        const uint64_t elapsed = now - gFrameStartTicks;
        if (elapsed < targetTicks)
        {
            const uint32_t delayMs = static_cast<uint32_t>(((targetTicks - elapsed) * 1000u) / gPerfFreq);
            if (delayMs > 0)
            {
                SDL_Delay(delayMs);
            }
        }
        gFrameStartTicks = SDL_GetPerformanceCounter();
    }
#endif

    if (gWindow != nullptr)
    {
        SDL_GetWindowSize(gWindow, &gWindowW, &gWindowH);
    }

    SDL_Event ev;
    while (SDL_PollEvent(&ev))
    {
        if (ev.type == SDL_EVENT_QUIT)
        {
            gQuitRequested = true;
        }
        else if (ev.type == SDL_EVENT_WINDOW_RESIZED)
        {
            gWindowW = ev.window.data1;
            gWindowH = ev.window.data2;
        }
        sdl3::handleInputEvent(ev, gWindowW, gWindowH);
    }

    gFrameCounter = gFrameCounter + 1;
}

void endFrame()
{
    if (gWindow == nullptr)
    {
        return;
    }

    const uint32_t* pixels3D = sdl3::is3DActive() ? sdl3::get3DFramebufferRgba() : nullptr;
    sdl3::compositeScreen2D(0, gScreenRgba[0], pixels3D);
    sdl3::compositeScreen2D(1, gScreenRgba[1], nullptr);

    if (gGlContext == nullptr)
    {
        return;
    }

    int drawableW = gWindowW;
    int drawableH = gWindowH;
    SDL_GetWindowSizeInPixels(gWindow, &drawableW, &drawableH);

#if defined(__APPLE__) && TARGET_OS_IPHONE
    const GLuint targetFbo = static_cast<GLuint>(SDL_GetNumberProperty(
        SDL_GetWindowProperties(gWindow), SDL_PROP_WINDOW_UIKIT_OPENGL_FRAMEBUFFER_NUMBER, gDefaultFramebuffer));
    glBindFramebuffer(GL_FRAMEBUFFER, targetFbo);
#else
    glBindFramebuffer(GL_FRAMEBUFFER, gDefaultFramebuffer);
#endif
    glViewport(0, 0, drawableW, drawableH);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // Preserve exact 2:3 dual-DS aspect ratio (256x384) via centered letterboxing/pillarboxing.
    int vpW = drawableW;
    int vpH = (drawableW * 3) / 2;
    if (vpH > drawableH)
    {
        vpH = drawableH;
        vpW = (drawableH * 2) / 3;
    }
    const int vpX = (drawableW - vpW) / 2;
    const int vpY = (drawableH - vpH) / 2;
    glViewport(vpX, vpY, vpW, vpH);

    glUseProgram(gPresentProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gScreenTextures[0]);
    glTexSubImage2D(
        GL_TEXTURE_2D, 0, 0, 0, sdl3::kScreenWidth, sdl3::kScreenHeight, GL_RGBA, GL_UNSIGNED_BYTE, gScreenRgba[0]);
    glUniform1i(glGetUniformLocation(gPresentProgram, "uTopTex"), 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, gScreenTextures[1]);
    glTexSubImage2D(
        GL_TEXTURE_2D, 0, 0, 0, sdl3::kScreenWidth, sdl3::kScreenHeight, GL_RGBA, GL_UNSIGNED_BYTE, gScreenRgba[1]);
    glUniform1i(glGetUniformLocation(gPresentProgram, "uBotTex"), 1);

    glBindVertexArray(gPresentVao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);

#if defined(__APPLE__) && TARGET_OS_IPHONE
    const GLuint targetRb = static_cast<GLuint>(
        SDL_GetNumberProperty(SDL_GetWindowProperties(gWindow), SDL_PROP_WINDOW_UIKIT_OPENGL_RENDERBUFFER_NUMBER, 0));
    if (targetRb != 0)
    {
        glBindRenderbuffer(GL_RENDERBUFFER, targetRb);
    }
#endif
    SDL_GL_SwapWindow(gWindow);
}

volatile int32_t* frameCounter()
{
    return &gFrameCounter;
}

void fatalError(const char* message)
{
    std::fprintf(stderr, "[AEGIS FATAL] %s\n", message != nullptr ? message : "(null)");
#ifndef __EMSCRIPTEN__
    SDL_ShowSimpleMessageBox(
        SDL_MESSAGEBOX_ERROR, "Aegis Engine Fatal Error", message != nullptr ? message : "Fatal error", gWindow);
#endif
    std::exit(1);
}

void runMainLoop(void (*frameCallback)(void*), void* userData)
{
#ifdef __EMSCRIPTEN__
    static MainLoopContext sLoopCtx{};
    sLoopCtx.callback = frameCallback;
    sLoopCtx.userData = userData;
    emscripten_set_main_loop_arg(emscriptenFrameTrampoline, &sLoopCtx, 0, true);
#else
    while (!shouldQuit())
    {
        beginFrame();
        if (frameCallback != nullptr)
        {
            frameCallback(userData);
        }
        endFrame();
    }
#endif
}

void flushDataCache(const void*, uint32_t)
{
}

} // namespace aegis::hal
