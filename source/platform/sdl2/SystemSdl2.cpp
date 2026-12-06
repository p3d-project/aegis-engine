/**
 * @file    SystemSdl2.cpp
 * @brief   Native PC (SDL2 + OpenGL 3.3) implementation of aegis::hal::System.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/System.hpp"
#include "platform/sdl2/Sdl2Internal.hpp"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <string>

namespace aegis::hal
{
namespace
{
SDL_Window* gWindow = nullptr;
SDL_GLContext gGlContext = nullptr;
GLuint gPresentProgram = 0;
GLuint gPresentVao = 0;
GLuint gScreenTextures[2] = {0, 0};
uint32_t gScreenRgba[2][sdl2::kScreenWidth * sdl2::kScreenHeight]{};

volatile int32_t gFrameCounter = 0;
bool gQuitRequested = false;
uint64_t gPerfFreq = 0;
uint64_t gFrameStartTicks = 0;
int gWindowW = sdl2::kScreenWidth * 2;
int gWindowH = sdl2::kScreenHeight * 4;

constexpr const char* kPresentVertSrc = R"(
#version 330 core
out vec2 vUv;
void main() {
    const vec2 pos[4] = vec2[](
        vec2(-1.0,  1.0),
        vec2( 1.0,  1.0),
        vec2(-1.0, -1.0),
        vec2( 1.0, -1.0)
    );
    const vec2 uv[4] = vec2[](
        vec2(0.0, 0.0),
        vec2(1.0, 0.0),
        vec2(0.0, 1.0),
        vec2(1.0, 1.0)
    );
    gl_Position = vec4(pos[gl_VertexID], 0.0, 1.0);
    vUv = uv[gl_VertexID];
}
)";

constexpr const char* kPresentFragSrc = R"(
#version 330 core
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
        std::fprintf(stderr, "[SystemSdl2] Shader compile error: %s\n", logBuf);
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
                     sdl2::kScreenWidth,
                     sdl2::kScreenHeight,
                     0,
                     GL_RGBA,
                     GL_UNSIGNED_BYTE,
                     gScreenRgba[i]);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

std::string resolveDataPath(int argc, char* argv[])
{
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
}
} // namespace

bool initSystem(int argc, char* argv[], std::string& outDataBasePath)
{
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0)
    {
        std::fprintf(stderr, "[SystemSdl2] SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#ifdef __APPLE__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    gWindow = SDL_CreateWindow("Persona 3 Dual (Aegis Engine PC)",
                               SDL_WINDOWPOS_CENTERED,
                               SDL_WINDOWPOS_CENTERED,
                               gWindowW,
                               gWindowH,
                               SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (gWindow == nullptr)
    {
        std::fprintf(stderr, "[SystemSdl2] SDL_CreateWindow failed: %s\n", SDL_GetError());
        return false;
    }

    gGlContext = SDL_GL_CreateContext(gWindow);
    if (gGlContext == nullptr)
    {
        std::fprintf(stderr, "[SystemSdl2] SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        return false;
    }

    if (!sdl2::loadGlFunctions())
    {
        std::fprintf(stderr, "[SystemSdl2] OpenGL 3.3 Core functions unavailable.\n");
        return false;
    }

    SDL_GL_SetSwapInterval(1);
    initPresentPipeline();
    sdl2::initRenderer3DContext();

    std::srand(static_cast<unsigned int>(std::time(nullptr)));
    gPerfFreq = SDL_GetPerformanceFrequency();
    gFrameStartTicks = SDL_GetPerformanceCounter();
    gFrameCounter = 0;
    gQuitRequested = false;

    outDataBasePath = resolveDataPath(argc, argv);
    sdl2::setAudioDataBasePath(outDataBasePath);
    std::fprintf(stdout, "[SystemSdl2] Data base path: %s\n", outDataBasePath.c_str());
    return true;
}

void shutdownSystem()
{
    sdl2::shutdownRenderer3DContext();
    if (gScreenTextures[0] != 0)
    {
        glDeleteTextures(2, gScreenTextures);
        gScreenTextures[0] = 0;
        gScreenTextures[1] = 0;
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
        SDL_GL_DeleteContext(gGlContext);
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
    // Pace to ~60 Hz (16.667 ms per frame)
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

    SDL_GetWindowSize(gWindow, &gWindowW, &gWindowH);

    SDL_Event ev;
    while (SDL_PollEvent(&ev) != 0)
    {
        if (ev.type == SDL_QUIT)
        {
            gQuitRequested = true;
        }
        else if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
        {
            gWindowW = ev.window.data1;
            gWindowH = ev.window.data2;
        }
        sdl2::handleInputEvent(ev, gWindowW, gWindowH);
    }

    gFrameCounter = gFrameCounter + 1;
}

void endFrame()
{
    if (gWindow == nullptr || gGlContext == nullptr)
    {
        return;
    }

    const uint32_t* pixels3D = sdl2::is3DActive() ? sdl2::get3DFramebufferRgba() : nullptr;
    sdl2::compositeScreen2D(0, gScreenRgba[0], pixels3D);
    sdl2::compositeScreen2D(1, gScreenRgba[1], nullptr);

    int drawableW = gWindowW;
    int drawableH = gWindowH;
    SDL_GL_GetDrawableSize(gWindow, &drawableW, &drawableH);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, drawableW, drawableH);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);

    glUseProgram(gPresentProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gScreenTextures[0]);
    glTexSubImage2D(
        GL_TEXTURE_2D, 0, 0, 0, sdl2::kScreenWidth, sdl2::kScreenHeight, GL_RGBA, GL_UNSIGNED_BYTE, gScreenRgba[0]);
    glUniform1i(glGetUniformLocation(gPresentProgram, "uTopTex"), 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, gScreenTextures[1]);
    glTexSubImage2D(
        GL_TEXTURE_2D, 0, 0, 0, sdl2::kScreenWidth, sdl2::kScreenHeight, GL_RGBA, GL_UNSIGNED_BYTE, gScreenRgba[1]);
    glUniform1i(glGetUniformLocation(gPresentProgram, "uBotTex"), 1);

    glBindVertexArray(gPresentVao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);

    SDL_GL_SwapWindow(gWindow);
}

volatile int32_t* frameCounter()
{
    return &gFrameCounter;
}

void fatalError(const char* message)
{
    std::fprintf(stderr, "[AEGIS FATAL] %s\n", message != nullptr ? message : "(null)");
    SDL_ShowSimpleMessageBox(
        SDL_MESSAGEBOX_ERROR, "Aegis Engine Fatal Error", message != nullptr ? message : "Fatal error", gWindow);
    std::exit(1);
}

void flushDataCache(const void*, uint32_t)
{
}

} // namespace aegis::hal
