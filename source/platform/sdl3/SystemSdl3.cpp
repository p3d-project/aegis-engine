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
#ifdef __3DS__
#include <3ds.h>
#include <sys/stat.h>
#endif

namespace aegis::hal
{
namespace
{
SDL_Window* gWindow = nullptr;
#if AE_USE_OPENGL
SDL_GLContext gGlContext = nullptr;
GLuint gDefaultFramebuffer = 0;
GLuint gPresentProgram = 0;
GLuint gPresentVao = 0;
GLuint gPresentVbo = 0;
GLuint gScreenTextures[2] = {0, 0};
#else
SDL_Window* gWindowBot = nullptr;
SDL_Renderer* gRenderers[2] = {nullptr, nullptr};
SDL_Texture* gScreenTexSdl[2] = {nullptr, nullptr};
bool gDualWindowMode = false;
#endif
uint32_t gScreenRgba[2][sdl3::kScreenWidth * sdl3::kScreenHeight]{};

volatile int32_t gFrameCounter = 0;
bool gQuitRequested = false;
uint64_t gPerfFreq = 0;
uint64_t gFrameStartTicks = 0;
int gWindowW = sdl3::kScreenWidth * 2;
int gWindowH = sdl3::kScreenHeight * 4;

#if AE_USE_OPENGL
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
#endif

std::string resolveDataPath(int argc, char* argv[])
{
#ifdef __EMSCRIPTEN__
    (void)argc;
    (void)argv;
    return "/data/";
#elif defined(__3DS__)
    const char* candidates[] = {
        "romfs:/data/",
        "sdmc:/3ds/persona-3-dual/data/",
        "sdmc:/data/",
        "./data/",
    };
    struct stat st{};
    for (const char* cand : candidates)
    {
        const std::string probe = std::string(cand) + "db/assets_db.bin";
        if (stat(probe.c_str(), &st) == 0)
        {
            return cand;
        }
    }
    if (argc > 0 && argv != nullptr && argv[0] != nullptr)
    {
        std::string exe(argv[0]);
        const size_t slash = exe.find_last_of('/');
        if (slash != std::string::npos)
        {
            const std::string beside = exe.substr(0, slash + 1) + "data/";
            const std::string probe = beside + "db/assets_db.bin";
            if (stat(probe.c_str(), &st) == 0)
            {
                return beside;
            }
        }
    }
    return "sdmc:/3ds/persona-3-dual/data/";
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
#ifdef __3DS__
    romfsInit();
#endif

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    {
        std::fprintf(stderr, "[SystemSdl3] SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        std::fprintf(stderr, "[SystemSdl3] Warning: SDL_INIT_AUDIO failed (continuing silent): %s\n", SDL_GetError());
    }

#if AE_USE_OPENGL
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
#else
    gDualWindowMode = false;
    int displayCount = 0;
    SDL_DisplayID* displays = SDL_GetDisplays(&displayCount);
    if (displays != nullptr && displayCount >= 2)
    {
        SDL_Rect topBounds{};
        SDL_Rect botBounds{};
        SDL_GetDisplayBounds(displays[0], &topBounds);
        SDL_GetDisplayBounds(displays[1], &botBounds);

        SDL_PropertiesID topProps = SDL_CreateProperties();
        SDL_SetStringProperty(topProps, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "Persona 3 Dual Top");
        SDL_SetNumberProperty(topProps, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_UNDEFINED_DISPLAY(displays[0]));
        SDL_SetNumberProperty(topProps, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_UNDEFINED_DISPLAY(displays[0]));
        SDL_SetNumberProperty(topProps, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, topBounds.w > 0 ? topBounds.w : 400);
        SDL_SetNumberProperty(topProps, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, topBounds.h > 0 ? topBounds.h : 240);
        SDL_SetBooleanProperty(topProps, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, true);
        gWindow = SDL_CreateWindowWithProperties(topProps);
        SDL_DestroyProperties(topProps);

        SDL_PropertiesID botProps = SDL_CreateProperties();
        SDL_SetStringProperty(botProps, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "Persona 3 Dual Bottom");
        SDL_SetNumberProperty(botProps, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_UNDEFINED_DISPLAY(displays[1]));
        SDL_SetNumberProperty(botProps, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_UNDEFINED_DISPLAY(displays[1]));
        SDL_SetNumberProperty(botProps, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, botBounds.w > 0 ? botBounds.w : 320);
        SDL_SetNumberProperty(botProps, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, botBounds.h > 0 ? botBounds.h : 240);
        SDL_SetBooleanProperty(botProps, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, true);
        gWindowBot = SDL_CreateWindowWithProperties(botProps);
        SDL_DestroyProperties(botProps);

        if (gWindow != nullptr && gWindowBot != nullptr)
        {
            gRenderers[0] = SDL_CreateRenderer(gWindow, "software");
            gRenderers[1] = SDL_CreateRenderer(gWindowBot, "software");
            gDualWindowMode = (gRenderers[0] != nullptr && gRenderers[1] != nullptr);
            gWindowW = botBounds.w > 0 ? botBounds.w : 320;
            gWindowH = botBounds.h > 0 ? botBounds.h : 240;
        }
    }
    if (displays != nullptr)
    {
        SDL_free(displays);
    }

    if (!gDualWindowMode)
    {
        gWindowW = 400;
        gWindowH = 480;
        gWindow = SDL_CreateWindow("Persona 3 Dual", gWindowW, gWindowH, 0);
        if (gWindow == nullptr)
        {
            std::fprintf(stderr, "[SystemSdl3] SDL_CreateWindow failed: %s\n", SDL_GetError());
            return false;
        }
        gRenderers[0] = SDL_CreateRenderer(gWindow, "software");
        if (gRenderers[0] == nullptr)
        {
            std::fprintf(stderr, "[SystemSdl3] SDL_CreateRenderer failed: %s\n", SDL_GetError());
            return false;
        }
    }

    for (int i = 0; i < 2; ++i)
    {
        SDL_Renderer* r = gDualWindowMode ? gRenderers[i] : gRenderers[0];
        if (r != nullptr)
        {
            gScreenTexSdl[i] = SDL_CreateTexture(
                r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, sdl3::kScreenWidth, sdl3::kScreenHeight);
            if (gScreenTexSdl[i] != nullptr)
            {
                SDL_SetTextureScaleMode(gScreenTexSdl[i], SDL_SCALEMODE_NEAREST);
            }
        }
    }
#endif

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
#if AE_USE_OPENGL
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
#else
    for (int i = 0; i < 2; ++i)
    {
        if (gScreenTexSdl[i] != nullptr)
        {
            SDL_DestroyTexture(gScreenTexSdl[i]);
            gScreenTexSdl[i] = nullptr;
        }
        if (gRenderers[i] != nullptr)
        {
            SDL_DestroyRenderer(gRenderers[i]);
            gRenderers[i] = nullptr;
        }
    }
    if (gWindowBot != nullptr)
    {
        SDL_DestroyWindow(gWindowBot);
        gWindowBot = nullptr;
    }
#endif
    if (gWindow != nullptr)
    {
        SDL_DestroyWindow(gWindow);
        gWindow = nullptr;
    }
    SDL_Quit();
#ifdef __3DS__
    romfsExit();
#endif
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

#if AE_USE_OPENGL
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
#else
    if (gDualWindowMode)
    {
        for (int i = 0; i < 2; ++i)
        {
            if (gRenderers[i] == nullptr || gScreenTexSdl[i] == nullptr)
            {
                continue;
            }
            int rw = 0;
            int rh = 0;
            SDL_GetRenderOutputSize(gRenderers[i], &rw, &rh);
            SDL_SetRenderDrawColor(gRenderers[i], 0, 0, 0, 255);
            SDL_RenderClear(gRenderers[i]);
            SDL_UpdateTexture(gScreenTexSdl[i], nullptr, gScreenRgba[i], sdl3::kScreenWidth * 4);
            const float dstW = static_cast<float>(sdl3::kScreenWidth);
            const float dstH = static_cast<float>(sdl3::kScreenHeight);
            const float dstX = (rw > sdl3::kScreenWidth) ? static_cast<float>(rw - sdl3::kScreenWidth) * 0.5f : 0.0f;
            const float dstY = (rh > sdl3::kScreenHeight) ? static_cast<float>(rh - sdl3::kScreenHeight) * 0.5f : 0.0f;
            SDL_FRect dst{dstX, dstY, dstW, dstH};
            SDL_RenderTexture(gRenderers[i], gScreenTexSdl[i], nullptr, &dst);
            SDL_RenderPresent(gRenderers[i]);
        }
    }
    else if (gRenderers[0] != nullptr)
    {
        SDL_SetRenderDrawColor(gRenderers[0], 0, 0, 0, 255);
        SDL_RenderClear(gRenderers[0]);
        for (int i = 0; i < 2; ++i)
        {
            if (gScreenTexSdl[i] != nullptr)
            {
                SDL_UpdateTexture(gScreenTexSdl[i], nullptr, gScreenRgba[i], sdl3::kScreenWidth * 4);
                SDL_FRect dst{0.0f,
                              static_cast<float>(i) * static_cast<float>(gWindowH) * 0.5f,
                              static_cast<float>(gWindowW),
                              static_cast<float>(gWindowH) * 0.5f};
                SDL_RenderTexture(gRenderers[0], gScreenTexSdl[i], nullptr, &dst);
            }
        }
        SDL_RenderPresent(gRenderers[0]);
    }
#endif
}

volatile int32_t* frameCounter()
{
    return &gFrameCounter;
}

void fatalError(const char* message)
{
    std::fprintf(stderr, "[AEGIS FATAL] %s\n", message != nullptr ? message : "(null)");
#ifdef __3DS__
    consoleInit(GFX_TOP, nullptr);
    std::printf("\n[AEGIS FATAL ERROR]\n%s\n\nPress START to exit.\n", message != nullptr ? message : "(null)");
    while (aptMainLoop())
    {
        hidScanInput();
        if (hidKeysDown() & KEY_START)
        {
            break;
        }
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
#elif !defined(__EMSCRIPTEN__)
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
