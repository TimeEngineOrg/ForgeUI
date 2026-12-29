#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Widgets/ForgeWidgets.h"
#include "ForgeUI/Widgets/ForgeEditorWidgets.h"
#include "ForgeUI/Backend/ForgeBackend_OpenGL.h"
#include "ForgeUI/Font/ForgeDefaultFontData.h"
#include "ForgeUI/Render/ForgeViewportManager.h"
#include "ForgeUI/Platform/ForgeViewport_GLFW.h"

#include <GLFW/glfw3.h>
#include <cstdio>
#include <chrono>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>

static forge::ForgeContext g_Context;
static forge::ForgeBackend_OpenGL g_Backend;
static forge::ForgeViewportManager g_ViewportMgr;
static forge::ForgeViewportBackend_GLFW g_ViewportBackend;
static forge::ForgeViewportCoordinator g_Coordinator;
static bool s_RequestScreenshot = false;
static bool s_ShowLayoutDebug = false;
static bool s_RequestResetLayout = false;
static bool s_RequestReopenWindows = false;
static bool s_RequestTogglePopoutFocused = false;
static bool s_RequestTogglePopoutCfg = false;

enum class DemoView : int {
    Studio = 0,
    Widgets = 1,
    Themes = 2,
    Radial = 3,
    HUD = 4,
    Settings = 5
};
static DemoView s_ActiveView = DemoView::Studio;
static int32_t s_RadialSelectedIdx = 0;
static float s_HudCooldownTimer[3] = { 0.0f, 0.28f, 0.62f };

static forge::ForgeContext* CtxForWindow(GLFWwindow* win) noexcept {
    if (win) {
        if (auto* ctx = static_cast<forge::ForgeContext*>(glfwGetWindowUserPointer(win))) {
            return ctx;
        }
    }
    return &g_Context;
}

static void MousePosCallback(GLFWwindow* win, double xpos, double ypos) {
    auto& input = CtxForWindow(win)->GetInput();
    input.mouseDelta.x = static_cast<float>(xpos) - input.mousePos.x;
    input.mouseDelta.y = static_cast<float>(ypos) - input.mousePos.y;
    input.mousePos.x = static_cast<float>(xpos);
    input.mousePos.y = static_cast<float>(ypos);
}

static void MouseButtonCallback(GLFWwindow* win, int button, int action, int) {
    if (button >= 0 && button < 3) {
        auto& input = CtxForWindow(win)->GetInput();
        if (action == GLFW_PRESS) {
            input.mouseDown[button] = true;
            input.mousePressed[button] = true;
        } else if (action == GLFW_RELEASE) {
            input.mouseDown[button] = false;
            input.mouseReleased[button] = true;
        }
    }
}

static void ScrollCallback(GLFWwindow* win, double xoffset, double yoffset) {
    auto& input = CtxForWindow(win)->GetInput();
    input.scrollDelta.x += static_cast<float>(xoffset);
    input.scrollDelta.y += static_cast<float>(yoffset);
}

static void CharCallback(GLFWwindow* win, unsigned int c) {
    auto& input = CtxForWindow(win)->GetInput();
    if (c >= 32 && c < 127 && input.textInputLength < sizeof(input.textInputBuffer) - 1) {
        input.textInputBuffer[input.textInputLength++] = static_cast<char>(c);
        input.textInputBuffer[input.textInputLength] = '\0';
    }
}

static void KeyCallback(GLFWwindow* win, int key, int, int action, int mods) {
    auto& input = CtxForWindow(win)->GetInput();
    input.keyShift = (mods & GLFW_MOD_SHIFT) != 0;
    input.keyCtrl  = (mods & GLFW_MOD_CONTROL) != 0;
    input.keyAlt   = (mods & GLFW_MOD_ALT) != 0;
    if (action == GLFW_PRESS || action == GLFW_REPEAT) {
        if (key == GLFW_KEY_BACKSPACE) input.keyBackspace = true;
        if (key == GLFW_KEY_DELETE) input.keyDelete = true;
        if (key == GLFW_KEY_ENTER) input.keyEnter = true;
        if (key == GLFW_KEY_ESCAPE) input.keyEscape = true;
        if (key == GLFW_KEY_TAB) input.keyTab = true;
        if (key == GLFW_KEY_LEFT) input.keyLeft = true;
        if (key == GLFW_KEY_RIGHT) input.keyRight = true;
        if (key == GLFW_KEY_UP) input.keyUp = true;
        if (key == GLFW_KEY_DOWN) input.keyDown = true;
    }
    if (action == GLFW_PRESS && key == GLFW_KEY_F3) {
        s_ShowLayoutDebug = !s_ShowLayoutDebug;
    }
    if (action == GLFW_PRESS && key == GLFW_KEY_F5) {
        s_RequestResetLayout = true;
    }
    if (action == GLFW_PRESS && key == GLFW_KEY_F6) {
        s_RequestReopenWindows = true;
    }
    if (action == GLFW_PRESS && key == GLFW_KEY_F7) {
        s_RequestTogglePopoutFocused = true;
    }
    if (action == GLFW_PRESS && key == GLFW_KEY_F8) {
        s_RequestTogglePopoutCfg = true;
    }
    if (action == GLFW_PRESS && key == GLFW_KEY_F12) {
        s_RequestScreenshot = true;
    }
    if (action == GLFW_PRESS && s_ActiveView == DemoView::Radial && key >= GLFW_KEY_1 && key <= GLFW_KEY_8) {
        s_RadialSelectedIdx = key - GLFW_KEY_1;
    }
    if (action == GLFW_PRESS && s_ActiveView == DemoView::HUD) {
        if (key == GLFW_KEY_Q) s_HudCooldownTimer[0] = 1.0f;
        if (key == GLFW_KEY_E) s_HudCooldownTimer[1] = 1.0f;
        if (key == GLFW_KEY_R) s_HudCooldownTimer[2] = 1.0f;
    }
}

static void EnsureParentDir(const char* filename) {
    if (!filename) return;
    std::error_code ec;
    const std::filesystem::path parent = std::filesystem::path(filename).parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, ec);
    }
}

static bool SaveScreenshotTGA(const char* filename, int width, int height) {
    if (width <= 0 || height <= 0) return false;
    EnsureParentDir(filename);
    std::vector<uint8_t> pixels(width * height * 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

    std::vector<uint8_t> flipped(width * height * 4);
    int rowPitch = width * 4;
    for (int y = 0; y < height; ++y) {
        std::memcpy(&flipped[y * rowPitch], &pixels[(height - 1 - y) * rowPitch], rowPitch);
    }

    for (int i = 0; i < width * height; ++i) {
        uint8_t r = flipped[i * 4 + 0];
        uint8_t b = flipped[i * 4 + 2];
        flipped[i * 4 + 0] = b;
        flipped[i * 4 + 2] = r;
    }

    FILE* f = fopen(filename, "wb");
    if (!f) {
        fprintf(stderr, "[ForgeUI] Failed to open screenshot path '%s' for writing\n", filename);
        return false;
    }

    uint8_t header[18] = { 0 };
    header[2] = 2;
    header[12] = static_cast<uint8_t>(width & 0xFF);
    header[13] = static_cast<uint8_t>((width >> 8) & 0xFF);
    header[14] = static_cast<uint8_t>(height & 0xFF);
    header[15] = static_cast<uint8_t>((height >> 8) & 0xFF);
    header[16] = 32;
    header[17] = 0x28; // 8-bit alpha + top-left origin bit

    fwrite(header, 1, 18, f);
    fwrite(flipped.data(), 1, flipped.size(), f);
    fclose(f);

    printf("[ForgeUI] Captured showcase screenshot to '%s' (%dx%d)\n", filename, width, height);
    return true;
}

static bool SaveScreenshotBMP(const char* filename, int width, int height) {
    if (width <= 0 || height <= 0) return false;
    EnsureParentDir(filename);
    std::vector<uint8_t> pixels(width * height * 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

    std::vector<uint8_t> flipped(width * height * 4);
    int rowPitch = width * 4;
    for (int y = 0; y < height; ++y) {
        std::memcpy(&flipped[y * rowPitch], &pixels[(height - 1 - y) * rowPitch], rowPitch);
    }
    for (int i = 0; i < width * height; ++i) {
        uint8_t r = flipped[i * 4 + 0];
        uint8_t b = flipped[i * 4 + 2];
        flipped[i * 4 + 0] = b;
        flipped[i * 4 + 2] = r;
    }

    FILE* f = fopen(filename, "wb");
    if (!f) {
        fprintf(stderr, "[ForgeUI] Failed to open screenshot path '%s' for writing\n", filename);
        return false;
    }

    uint32_t imageSize = width * height * 4;
    uint32_t fileSize = 54 + imageSize;

    uint8_t header[54] = {
        'B', 'M',
        static_cast<uint8_t>(fileSize & 0xFF), static_cast<uint8_t>((fileSize >> 8) & 0xFF), static_cast<uint8_t>((fileSize >> 16) & 0xFF), static_cast<uint8_t>((fileSize >> 24) & 0xFF),
        0, 0, 0, 0,
        54, 0, 0, 0,
        40, 0, 0, 0,
        static_cast<uint8_t>(width & 0xFF), static_cast<uint8_t>((width >> 8) & 0xFF), static_cast<uint8_t>((width >> 16) & 0xFF), static_cast<uint8_t>((width >> 24) & 0xFF),
        static_cast<uint8_t>(-height & 0xFF), static_cast<uint8_t>((-height >> 8) & 0xFF), static_cast<uint8_t>((-height >> 16) & 0xFF), static_cast<uint8_t>((-height >> 24) & 0xFF),
        1, 0,
        32, 0,
        0, 0, 0, 0,
        static_cast<uint8_t>(imageSize & 0xFF), static_cast<uint8_t>((imageSize >> 8) & 0xFF), static_cast<uint8_t>((imageSize >> 16) & 0xFF), static_cast<uint8_t>((imageSize >> 24) & 0xFF),
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0
    };

    fwrite(header, 1, 54, f);
    fwrite(flipped.data(), 1, imageSize, f);
    fclose(f);

    printf("[ForgeUI] Captured showcase screenshot to '%s' (%dx%d)\n", filename, width, height);
    return true;
}

static uint64_t CreateDefaultFontAtlas(forge::ForgeBackend_OpenGL& backend) {
    const uint32_t atlasSize = forge::kDefaultFontAtlasSize;
    std::vector<uint8_t> pixels(atlasSize * atlasSize * 4, 0);
    forge::UnpackDefaultFontAtlas(pixels.data(), atlasSize);
    return backend.CreateTexture(atlasSize, atlasSize, pixels.data(), true);
}

#if defined(_WIN32)
#define DEMO_GLAPI APIENTRY
#else
#define DEMO_GLAPI
#endif

// Fullscreen background gradient shader rendered behind UI panels.
struct AmbientBackdrop {
    unsigned int program = 0;
    unsigned int vao = 0;
    int locRes = -1;
    int locBg = -1;
    int locAccent = -1;
    void (DEMO_GLAPI *glUseProgram_)(unsigned int) = nullptr;
    void (DEMO_GLAPI *glBindVertexArray_)(unsigned int) = nullptr;
    void (DEMO_GLAPI *glUniform2f_)(int, float, float) = nullptr;
    void (DEMO_GLAPI *glUniform3f_)(int, float, float, float) = nullptr;
    void (DEMO_GLAPI *glDrawArrays_)(unsigned int, int, int) = nullptr;
    void (DEMO_GLAPI *glDisable_)(unsigned int) = nullptr;
    void (DEMO_GLAPI *glDeleteProgram_)(unsigned int) = nullptr;
    void (DEMO_GLAPI *glDeleteVertexArrays_)(int, const unsigned int*) = nullptr;

    void Init() {
        using PFN_CreateShader = unsigned int (DEMO_GLAPI*)(unsigned int);
        using PFN_ShaderSource = void (DEMO_GLAPI*)(unsigned int, int, const char* const*, const int*);
        using PFN_CompileShader = void (DEMO_GLAPI*)(unsigned int);
        using PFN_CreateProgram = unsigned int (DEMO_GLAPI*)(void);
        using PFN_AttachShader = void (DEMO_GLAPI*)(unsigned int, unsigned int);
        using PFN_LinkProgram = void (DEMO_GLAPI*)(unsigned int);
        using PFN_DeleteShader = void (DEMO_GLAPI*)(unsigned int);
        using PFN_GetUniformLoc = int (DEMO_GLAPI*)(unsigned int, const char*);
        using PFN_GenVAOs = void (DEMO_GLAPI*)(int, unsigned int*);

        auto glCreateShader_ = (PFN_CreateShader)glfwGetProcAddress("glCreateShader");
        auto glShaderSource_ = (PFN_ShaderSource)glfwGetProcAddress("glShaderSource");
        auto glCompileShader_ = (PFN_CompileShader)glfwGetProcAddress("glCompileShader");
        auto glCreateProgram_ = (PFN_CreateProgram)glfwGetProcAddress("glCreateProgram");
        auto glAttachShader_ = (PFN_AttachShader)glfwGetProcAddress("glAttachShader");
        auto glLinkProgram_ = (PFN_LinkProgram)glfwGetProcAddress("glLinkProgram");
        auto glDeleteShader_ = (PFN_DeleteShader)glfwGetProcAddress("glDeleteShader");
        auto glGetUniformLoc_ = (PFN_GetUniformLoc)glfwGetProcAddress("glGetUniformLocation");
        auto glGenVAOs_ = (PFN_GenVAOs)glfwGetProcAddress("glGenVertexArrays");

        glUseProgram_ = (decltype(glUseProgram_))glfwGetProcAddress("glUseProgram");
        glBindVertexArray_ = (decltype(glBindVertexArray_))glfwGetProcAddress("glBindVertexArray");
        glUniform2f_ = (decltype(glUniform2f_))glfwGetProcAddress("glUniform2f");
        glUniform3f_ = (decltype(glUniform3f_))glfwGetProcAddress("glUniform3f");
        glDrawArrays_ = (decltype(glDrawArrays_))glfwGetProcAddress("glDrawArrays");
        glDisable_ = (decltype(glDisable_))glfwGetProcAddress("glDisable");
        glDeleteProgram_ = (decltype(glDeleteProgram_))glfwGetProcAddress("glDeleteProgram");
        glDeleteVertexArrays_ = (decltype(glDeleteVertexArrays_))glfwGetProcAddress("glDeleteVertexArrays");

        if (!glCreateShader_ || !glShaderSource_ || !glCompileShader_ || !glCreateProgram_ || !glGenVAOs_) return;

        static const char* vsSrc = R"(#version 330 core
void main() {
    vec2 verts[3] = vec2[3](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    gl_Position = vec4(verts[gl_VertexID], 0.0, 1.0);
})";
        static const char* fsSrc = R"(#version 330 core
out vec4 o_Color;
uniform vec2 u_Resolution;
uniform vec3 u_Bg;
uniform vec3 u_Accent;
float Hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123); }
void main() {
    vec2 uv = gl_FragCoord.xy / max(u_Resolution, vec2(1.0));
    vec2 p = vec2(uv.x, 1.0 - uv.y);
    float lum = dot(u_Bg, vec3(0.2126, 0.7152, 0.0722));
    vec3 col = mix(u_Bg, u_Bg * (lum > 0.5 ? 0.92 : 0.62), p.y);
    float glowScale = lum > 0.5 ? 0.08 : 0.20;
    float d1 = length((p - vec2(0.16, 0.14)) * vec2(1.0, 1.15));
    float d2 = length((p - vec2(0.86, 0.22)) * vec2(1.0, 1.25));
    float d3 = length((p - vec2(0.48, 0.90)) * vec2(0.80, 1.35));
    col += u_Accent * exp(-d1 * d1 * 4.8) * glowScale;
    col += mix(u_Accent, vec3(0.22, 0.42, 0.78), 0.45) * exp(-d2 * d2 * 5.8) * (glowScale * 0.72);
    col += mix(u_Accent, vec3(0.30, 0.28, 0.68), 0.55) * exp(-d3 * d3 * 5.5) * (glowScale * 0.62);
    float dither = (Hash(gl_FragCoord.xy) - 0.5) / 255.0;
    o_Color = vec4(clamp(col + dither, 0.0, 1.0), 1.0);
})";
        unsigned int vs = glCreateShader_(0x8B31);
        unsigned int fs = glCreateShader_(0x8B30);
        glShaderSource_(vs, 1, &vsSrc, nullptr);
        glShaderSource_(fs, 1, &fsSrc, nullptr);
        glCompileShader_(vs);
        glCompileShader_(fs);
        program = glCreateProgram_();
        glAttachShader_(program, vs);
        glAttachShader_(program, fs);
        glLinkProgram_(program);
        glDeleteShader_(vs);
        glDeleteShader_(fs);
        if (glGetUniformLoc_) {
            locRes = glGetUniformLoc_(program, "u_Resolution");
            locBg = glGetUniformLoc_(program, "u_Bg");
            locAccent = glGetUniformLoc_(program, "u_Accent");
        }
        glGenVAOs_(1, &vao);
    }

    void Draw(int fbW, int fbH, const forge::ForgeColor& bg, const forge::ForgeColor& accent) const {
        if (!program || !vao || !glUseProgram_ || !glBindVertexArray_ || !glDrawArrays_) return;
        if (glDisable_) {
            glDisable_(0x0B71); // GL_DEPTH_TEST
            glDisable_(0x0BE2); // GL_BLEND
        }
        glUseProgram_(program);
        if (glUniform2f_ && locRes != -1) glUniform2f_(locRes, static_cast<float>(fbW), static_cast<float>(fbH));
        if (glUniform3f_ && locBg != -1) glUniform3f_(locBg, bg.r, bg.g, bg.b);
        if (glUniform3f_ && locAccent != -1) glUniform3f_(locAccent, accent.r, accent.g, accent.b);
        glBindVertexArray_(vao);
        glDrawArrays_(0x0004, 0, 3); // GL_TRIANGLES
        glBindVertexArray_(0);
        glUseProgram_(0);
    }

    void Shutdown() {
        if (program && glDeleteProgram_) { glDeleteProgram_(program); program = 0; }
        if (vao && glDeleteVertexArrays_) { glDeleteVertexArrays_(1, &vao); vao = 0; }
    }
};

int main(int argc, char** argv) {
    bool autoScreenshot = false;
    int initialTab = 0;
    bool openDropdownOnStart = false;
    bool showDockCompassPreview = false;
    bool startSharedDockTabs = false;
    const char* screenshotBmpPath = "docs/images/forge_showcase.bmp";
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--screenshot") == 0) {
            autoScreenshot = true;
        } else if (std::strncmp(argv[i], "--tab=", 6) == 0) {
            initialTab = std::clamp(std::atoi(argv[i] + 6), 0, 3);
        } else if (std::strcmp(argv[i], "--open-dropdown") == 0) {
            openDropdownOnStart = true;
        } else if (std::strcmp(argv[i], "--dock-compass") == 0) {
            showDockCompassPreview = true;
        } else if (std::strcmp(argv[i], "--dock-tabs") == 0) {
            startSharedDockTabs = true;
        } else if (std::strncmp(argv[i], "--out=", 6) == 0) {
            screenshotBmpPath = argv[i] + 6;
        } else if (std::strcmp(argv[i], "--debug-bounds") == 0) {
            s_ShowLayoutDebug = true;
        } else if (std::strncmp(argv[i], "--view=", 7) == 0) {
            const char* v = argv[i] + 7;
            if (std::strcmp(v, "widgets") == 0) s_ActiveView = DemoView::Widgets;
            else if (std::strcmp(v, "themes") == 0) s_ActiveView = DemoView::Themes;
            else if (std::strcmp(v, "radial") == 0) s_ActiveView = DemoView::Radial;
            else if (std::strcmp(v, "hud") == 0) s_ActiveView = DemoView::HUD;
            else if (std::strcmp(v, "settings") == 0) s_ActiveView = DemoView::Settings;
            else s_ActiveView = DemoView::Studio;
        }
    }

    glfwSetErrorCallback([](int error, const char* description) {
        fprintf(stderr, "[GLFW Error %d]: %s\n", error, description ? description : "Unknown");
    });

    if (!glfwInit()) {
        fprintf(stderr, "Failed to initialize GLFW\n");
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(1280, 720, "ForgeUI - Hardware OpenGL 3.3 Interactive Demo", nullptr, nullptr);
    if (!window) {
        const char* description = nullptr;
        int code = glfwGetError(&description);
        fprintf(stderr, "[ERROR] Failed to create OpenGL 3.3 Core GLFW window (code: %d): %s\n", code, description ? description : "Unknown error");
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    g_Backend.SetCustomLoader((forge::ForgeGLLoaderFunc)glfwGetProcAddress);

    glfwSetWindowUserPointer(window, &g_Context);
    glfwSetCursorPosCallback(window, MousePosCallback);
    glfwSetMouseButtonCallback(window, MouseButtonCallback);
    glfwSetScrollCallback(window, ScrollCallback);
    glfwSetCharCallback(window, CharCallback);
    glfwSetKeyCallback(window, KeyCallback);

    forge::SetCurrentContext(&g_Context);

    if (!g_Backend.Initialize()) {
        printf("Failed to initialize ForgeUI OpenGL 3.3 backend!\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    uint64_t fontAtlas = CreateDefaultFontAtlas(g_Backend);
    g_Context.GetFont().SetAtlasTextureHandle(fontAtlas);
    g_Backend.SetMSDFParams(forge::kDefaultFontPxRange, static_cast<float>(forge::kDefaultFontAtlasSize));

    g_ViewportBackend.Initialize(window, forge::kDefaultFontPxRange, static_cast<float>(forge::kDefaultFontAtlasSize));
    g_ViewportMgr.SetBackend(&g_ViewportBackend);
    int mainInitX = 0, mainInitY = 0;
    glfwGetWindowPos(window, &mainInitX, &mainInitY);
    g_ViewportMgr.RegisterMainViewport(forge::ForgeVec2(static_cast<float>(mainInitX), static_cast<float>(mainInitY)),
                                       forge::ForgeVec2(1280.0f, 720.0f),
                                       forge::ForgeVec2(1.0f, 1.0f),
                                       1u,
                                       g_ViewportBackend.GetViewportMonitorIndex(forge::FORGE_MAIN_VIEWPORT_ID));

    auto attachSecondaryCallbacks = [](GLFWwindow* secWin, forge::ForgeContext* secCtx) {
        glfwSetWindowUserPointer(secWin, secCtx);
        glfwSetCursorPosCallback(secWin, MousePosCallback);
        glfwSetMouseButtonCallback(secWin, MouseButtonCallback);
        glfwSetScrollCallback(secWin, ScrollCallback);
        glfwSetCharCallback(secWin, CharCallback);
        glfwSetKeyCallback(secWin, KeyCallback);
    };

    AmbientBackdrop backdrop;
    backdrop.Init();

    float winX = 40.0f;
    float winY = 40.0f;
    float winW = 540.0f;
    float winH = 640.0f;

    float vpX = 610.0f;
    float vpY = 40.0f;
    float vpW = 630.0f;
    float vpH = 640.0f;

    const char* tabs[] = { "Controls", "Audio", "Dynamics", "Presets" };
    int32_t activeTab = initialTab;
    int32_t activeThemeIdx = 0;
    float uiScale = 1.0f;

    auto applyThemePreset = [&](int32_t idx) {
        activeThemeIdx = std::clamp(idx, 0, 5);
        forge::ForgeTheme th;
        switch (activeThemeIdx) {
            case 0: th = forge::ForgeTheme::ObsidianIndigo(); break;
            case 1: th = forge::ForgeTheme::MonochromeSlate(); break;
            case 2: th = forge::ForgeTheme::DeepCanvasSky(); break;
            case 3: th = forge::ForgeTheme::CarbonCoral(); break;
            case 4: th = forge::ForgeTheme::Light(); break;
            case 5: th = forge::ForgeTheme::Cyberpunk(); break;
            default: th = forge::ForgeTheme::ObsidianIndigo(); break;
        }
        g_Context.SetTheme(th);
        g_ViewportBackend.SetClearColor(th.background);
    };

    const float kTopBarH = 38.0f;
    char profileName[64] = "Forge_Operator_01";
    float fov = 90.0f;
    float brightness = 1.0f;
    float renderScale = 1.0f;
    float objPos[3] = { 0.00f, 1.25f, -3.50f };
    int32_t shadingMode = 0; // 0 = Solid, 1 = Wireframe
    bool rayTracing = true;
    bool wireframeMode = false;
    bool showTelemetry = true;

    float masterVol = 0.85f;
    bool muteAll = false;

    float rotSpeed = 1.25f;
    float waveFreq = 4.0f;

    const char* qualityPresets[] = { "Low Performance", "Balanced Mode", "High Fidelity" };
    int32_t presetIndex = 2;
    bool presetDropdownOpen = openDropdownOnStart;

    forge::ForgeColor themeAccent = g_Context.GetTheme().accent;
    bool advancedColorOpen = false;
    applyThemePreset(0);

    auto lastTime = std::chrono::high_resolution_clock::now();
    auto prevFrameTime = lastTime;
    int frameCount = 0;
    double fps = 60.0;
    double simTime = 0.0;
    double layoutUs = 0.0;

    while (!glfwWindowShouldClose(window)) {
        auto currentTime = std::chrono::high_resolution_clock::now();
        const float frameDt = std::clamp(std::chrono::duration<float>(currentTime - prevFrameTime).count(), 0.0f, 0.1f);
        prevFrameTime = currentTime;
        frameCount++;
        double elapsed = std::chrono::duration<double>(currentTime - lastTime).count();
        if (elapsed >= 0.5) {
            fps = frameCount / elapsed;
            frameCount = 0;
            lastTime = currentTime;
        }
        simTime += static_cast<double>(frameDt);
        g_Context.SetDeltaTime(frameDt);
        g_Context.SetTime(simTime);

        int windowW = 0, windowH = 0;
        int fbW = 0, fbH = 0;
        glfwGetWindowSize(window, &windowW, &windowH);
        glfwGetFramebufferSize(window, &fbW, &fbH);

        float dpiScaleX = (windowW > 0) ? static_cast<float>(fbW) / static_cast<float>(windowW) : 1.0f;
        float dpiScaleY = (windowH > 0) ? static_cast<float>(fbH) / static_cast<float>(windowH) : 1.0f;

        static int prevW = 0, prevH = 0;
        if (windowW != prevW || windowH != prevH) {
            float fW = static_cast<float>(windowW);
            float fH = static_cast<float>(windowH);
            const float availH = std::max(180.0f, fH - kTopBarH);
            winX = fW * 0.02f;
            winY = kTopBarH + 8.0f;
            winW = fW * 0.47f;
            winH = availH - 18.0f;

            vpX = fW * 0.51f;
            vpY = kTopBarH + 8.0f;
            vpW = fW * 0.47f;
            vpH = availH - 18.0f;

            prevW = windowW;
            prevH = windowH;
        }

        g_Context.SetRootDimensions(static_cast<float>(windowW), static_cast<float>(windowH));
        g_Context.BeginFrame();
        g_Coordinator.BeginSecondaryFrames();
        glfwPollEvents();

        int mainScrX = 0, mainScrY = 0;
        glfwGetWindowPos(window, &mainScrX, &mainScrY);
        g_ViewportMgr.RegisterMainViewport(
            forge::ForgeVec2(static_cast<float>(mainScrX), static_cast<float>(mainScrY)),
            forge::ForgeVec2(static_cast<float>(windowW), static_cast<float>(windowH)),
            forge::ForgeVec2(dpiScaleX, dpiScaleY),
            1u,
            g_ViewportBackend.GetViewportMonitorIndex(forge::FORGE_MAIN_VIEWPORT_ID));
        g_Coordinator.UpdateDragAndTearOff();

        g_Backend.SetDisplayScale(dpiScaleX, dpiScaleY);
        g_Backend.BeginFrame(static_cast<uint32_t>(fbW), static_cast<uint32_t>(fbH));

        const forge::ForgeTheme& activeTheme = g_Context.GetTheme();
        glViewport(0, 0, fbW, fbH);
        glClearColor(activeTheme.background.r, activeTheme.background.g, activeTheme.background.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        backdrop.Draw(fbW, fbH, activeTheme.background, activeTheme.accent);

        const char* kCfgTitle = "Engine Configuration & Parameters";
        const char* kVpTitle  = "Live 3D Viewport & Audio Equalizer";
        static bool s_CfgOpen = true;
        static bool s_VpOpen = true;
        auto togglePanelPopout = [&](const char* title, float& x, float& y, float& w, float& h) {
            if (!g_Coordinator.IsWindowDetached(title)) {
                g_Coordinator.TearOffWindow(
                    title,
                    forge::ForgeVec2(static_cast<float>(mainScrX) + x, static_cast<float>(mainScrY) + y),
                    forge::ForgeVec2(std::max(320.0f, w), std::max(240.0f, h)),
                    false);
            } else {
                g_Coordinator.ReattachWindowToMain(title, &x, &y, &w, &h);
            }
        };
        if (s_RequestTogglePopoutCfg) {
            s_RequestTogglePopoutCfg = false;
            togglePanelPopout(kCfgTitle, winX, winY, winW, winH);
        }
        if (s_RequestTogglePopoutFocused) {
            s_RequestTogglePopoutFocused = false;
            const bool cursorOnLeft = (g_Context.GetInput().mousePos.x < static_cast<float>(windowW) * 0.5f);
            if (cursorOnLeft && !g_Coordinator.IsWindowDetached(kVpTitle)) {
                togglePanelPopout(kCfgTitle, winX, winY, winW, winH);
            } else {
                togglePanelPopout(kVpTitle, vpX, vpY, vpW, vpH);
            }
        }
        if (s_RequestReopenWindows) {
            s_RequestReopenWindows = false;
            s_CfgOpen = true;
            s_VpOpen = true;
            forge::SetWindowCollapsed(kCfgTitle, false, 0.0f, &g_Context);
            forge::SetWindowCollapsed(kVpTitle, false, 0.0f, &g_Context);
        }
        if (s_RequestResetLayout) {
            s_RequestResetLayout = false;
            g_Coordinator.ResetToMain();
            s_CfgOpen = true;
            s_VpOpen = true;
            const float fW = static_cast<float>(windowW);
            const float fH = static_cast<float>(windowH);
            const float availH = std::max(180.0f, fH - kTopBarH);
            winX = fW * 0.02f;
            winY = kTopBarH + 8.0f;
            winW = fW * 0.47f;
            winH = availH - 18.0f;
            vpX = fW * 0.51f;
            vpY = kTopBarH + 8.0f;
            vpW = fW * 0.47f;
            vpH = availH - 18.0f;
        }

        // Top runtime toolbar: theme presets, scale, panel pop-out toggles, and shortcuts.
        {
            auto& topDl = g_Context.GetDrawList();
            topDl.AddRect(forge::ForgeVec2(0.0f, 0.0f), forge::ForgeVec2(static_cast<float>(windowW), kTopBarH),
                          activeTheme.panelHeader.ToRGBA8());
            topDl.AddRect(forge::ForgeVec2(0.0f, kTopBarH - 1.0f), forge::ForgeVec2(static_cast<float>(windowW), kTopBarH),
                          activeTheme.border.ToRGBA8());
            forge::PushContainerLayout(10.0f, 6.0f, std::max(100.0f, static_cast<float>(windowW) - 20.0f), 5.0f, true);
            static const char* kThemeNames[6] = { "Obsidian", "Slate", "Sky", "Coral", "Light", "Cyber" };
            int32_t pendingToolbarThemeIdx = -1;
            for (int32_t ti = 0; ti < 6; ++ti) {
                forge::ForgeButtonStyle bs = forge::ForgeButtonStyle::FromTheme(activeTheme);
                bs.fontSize = 11.0f;
                bs.paddingX = 7.0f;
                if (ti == activeThemeIdx) {
                    bs.normalBg = activeTheme.accent;
                    bs.hoveredBg = activeTheme.accentHover;
                    bs.activeBg = activeTheme.accent;
                    bs.borderColor = activeTheme.accentHover;
                    const float lum = 0.2126f * activeTheme.accent.r + 0.7152f * activeTheme.accent.g + 0.0722f * activeTheme.accent.b;
                    bs.textColor = (lum > 0.55f) ? forge::ForgeColor(0.07f, 0.08f, 0.11f, 1.0f) : forge::ForgeColor(1.0f, 1.0f, 1.0f, 1.0f);
                }
                if (forge::Button(kThemeNames[ti], forge::ForgeDimension::Fit(), forge::ForgeDimension::Px(24.0f), bs, &g_Context)) {
                    pendingToolbarThemeIdx = ti;
                }
            }
            static const float kScales[3] = { 0.85f, 1.0f, 1.25f };
            static const char* kScaleLabels[3] = { "0.85x", "1.0x", "1.25x" };
            for (int si = 0; si < 3; ++si) {
                forge::ForgeButtonStyle bs = forge::ForgeButtonStyle::FromTheme(activeTheme);
                bs.fontSize = 11.0f;
                bs.paddingX = 6.0f;
                if (std::fabs(uiScale - kScales[si]) < 0.01f) {
                    bs.normalBg = activeTheme.widgetActive;
                    bs.borderColor = activeTheme.accent;
                }
                if (forge::Button(kScaleLabels[si], forge::ForgeDimension::Fit(), forge::ForgeDimension::Px(24.0f), bs, &g_Context)) {
                    uiScale = kScales[si];
                }
            }
            static const char* kViewLabels[6] = { "Studio", "Widgets", "Themes", "Radial", "HUD", "Settings" };
            for (int vi = 0; vi < 6; ++vi) {
                forge::ForgeButtonStyle bs = forge::ForgeButtonStyle::FromTheme(activeTheme);
                bs.fontSize = 11.0f;
                bs.paddingX = 7.0f;
                if (static_cast<int>(s_ActiveView) == vi) {
                    bs.normalBg = activeTheme.widgetActive;
                    bs.borderColor = activeTheme.accent;
                }
                if (forge::Button(kViewLabels[vi], forge::ForgeDimension::Fit(), forge::ForgeDimension::Px(24.0f), bs, &g_Context)) {
                    s_ActiveView = static_cast<DemoView>(vi);
                }
            }
            forge::ForgeButtonStyle actBs = forge::ForgeButtonStyle::FromTheme(activeTheme);
            actBs.fontSize = 11.0f;
            actBs.paddingX = 6.0f;
            if (s_ActiveView == DemoView::Studio) {
                const bool cfgDetBtn = g_Coordinator.IsWindowDetached(kCfgTitle);
                const bool vpDetBtn  = g_Coordinator.IsWindowDetached(kVpTitle);
                if (forge::Button(cfgDetBtn ? "Cfg Dock" : "Cfg Pop", forge::ForgeDimension::Fit(), forge::ForgeDimension::Px(24.0f), actBs, &g_Context)) {
                    togglePanelPopout(kCfgTitle, winX, winY, winW, winH);
                }
                if (forge::Button(vpDetBtn ? "VP Dock" : "VP Pop", forge::ForgeDimension::Fit(), forge::ForgeDimension::Px(24.0f), actBs, &g_Context)) {
                    togglePanelPopout(kVpTitle, vpX, vpY, vpW, vpH);
                }
                forge::ForgeButtonStyle dbgBs = actBs;
                if (s_ShowLayoutDebug) {
                    dbgBs.normalBg = activeTheme.widgetActive;
                    dbgBs.borderColor = activeTheme.accent;
                }
                if (forge::Button("F3 Dbg", forge::ForgeDimension::Fit(), forge::ForgeDimension::Px(24.0f), dbgBs, &g_Context)) {
                    s_ShowLayoutDebug = !s_ShowLayoutDebug;
                }
                if (forge::Button("F5 Reset", forge::ForgeDimension::Fit(), forge::ForgeDimension::Px(24.0f), actBs, &g_Context)) {
                    s_RequestResetLayout = true;
                }
                if (forge::Button("F6 Open", forge::ForgeDimension::Fit(), forge::ForgeDimension::Px(24.0f), actBs, &g_Context)) {
                    s_RequestReopenWindows = true;
                }
            }
            if (forge::Button("F12 Shot", forge::ForgeDimension::Fit(), forge::ForgeDimension::Px(24.0f), actBs, &g_Context)) {
                s_RequestScreenshot = true;
            }
            forge::PopContainerLayout();
            if (pendingToolbarThemeIdx >= 0) {
                applyThemePreset(pendingToolbarThemeIdx);
                themeAccent = g_Context.GetTheme().accent;
            }
        }

        // Root DockSpace for interactive window docking and splitting (offset below pinned toolbar).
        forge::DockSpace(1,
                         forge::ForgeVec2(static_cast<float>(windowW), std::max(100.0f, static_cast<float>(windowH) - kTopBarH)),
                         &g_Context,
                         forge::ForgeVec2(0.0f, kTopBarH));
        static bool s_AppliedStartDock = false;
        if (startSharedDockTabs && !s_AppliedStartDock) {
            s_AppliedStartDock = true;
            forge::DockBuilderDockWindow(kCfgTitle, 1u, &g_Context);
            forge::DockBuilderDockWindow(kVpTitle, 1u, &g_Context);
            forge::SetDockWindowFlags(kCfgTitle, forge::ForgeWindowFlags::NoClose);
        }
        const forge::ForgeID cfgId = g_Context.GetID(kCfgTitle);
        const forge::ForgeID vpId  = g_Context.GetID(kVpTitle);
        const uint32_t cfgNode = forge::GetWindowDockNode(kCfgTitle, &g_Context);
        const uint32_t vpNode  = forge::GetWindowDockNode(kVpTitle, &g_Context);
        const bool cfgDetached = g_Coordinator.IsWindowDetached(kCfgTitle);
        const bool vpDetached  = g_Coordinator.IsWindowDetached(kVpTitle);
        const bool sharedCenterDock = (!cfgDetached && !vpDetached && cfgNode != 0 && cfgNode == vpNode && forge::GetDockNodeWindowCount(cfgNode) >= 2);
        static int32_t s_SharedDockTab = 0;
        const float tabBarOffset = sharedCenterDock ? activeTheme.dockTabBarHeight : 0.0f;
        if (sharedCenterDock) {
            std::string_view undockedTabName;
            std::string_view closedTabName;
            forge::DrawDockNodeTabBar(cfgNode, &s_SharedDockTab, &undockedTabName, &g_Context, &closedTabName);
            if (!closedTabName.empty()) {
                if (closedTabName == kCfgTitle) s_CfgOpen = false;
                if (closedTabName == kVpTitle) s_VpOpen = false;
            }
            if (!undockedTabName.empty()) {
                forge::ForgeVec2 curScreen = forge::ForgeVec2(static_cast<float>(mainScrX), static_cast<float>(mainScrY)) + g_Context.GetInput().mousePos;
                g_ViewportBackend.GetGlobalCursorPos(&curScreen);
                const forge::ForgeVec2 grab(80.0f, 16.0f);
                g_Coordinator.TearOffWindow(undockedTabName, curScreen - grab, forge::ForgeVec2(480.0f, 560.0f), true, grab);
            }
        }
        const char* sharedWins[4]{};
        const size_t sharedWinCount = sharedCenterDock ? forge::GetDockNodeWindows(cfgNode, sharedWins, 4) : 0;
        const std::string_view activeSharedName = (sharedCenterDock && sharedWinCount > 0)
            ? std::string_view(sharedWins[std::clamp(s_SharedDockTab, 0, static_cast<int32_t>(sharedWinCount) - 1)])
            : std::string_view{};
        const bool showCfgWin = s_CfgOpen && !cfgDetached && (!sharedCenterDock || activeSharedName == kCfgTitle);
        const bool showVpWin  = s_VpOpen  && !vpDetached  && (!sharedCenterDock || activeSharedName == kVpTitle);

        if (!cfgDetached && cfgNode != 0 && g_Context.GetInput().activeId != cfgId) {
            const forge::ForgeRect r = forge::GetDockNodeRect(cfgNode, &g_Context);
            if (r.w > 80.0f && r.h > 80.0f) {
                const float clampedY = std::max(r.y, kTopBarH);
                const float clampedH = std::max(100.0f, (r.y + r.h) - clampedY);
                winX = r.x + 6.0f;
                winY = clampedY + 6.0f + tabBarOffset;
                winW = r.w - 12.0f;
                winH = std::max(100.0f, clampedH - 12.0f - tabBarOffset);
            }
        }
        if (!vpDetached && vpNode != 0 && g_Context.GetInput().activeId != vpId) {
            const forge::ForgeRect r = forge::GetDockNodeRect(vpNode, &g_Context);
            if (r.w > 80.0f && r.h > 80.0f) {
                const float clampedY = std::max(r.y, kTopBarH);
                const float clampedH = std::max(100.0f, (r.y + r.h) - clampedY);
                vpX = r.x + 6.0f;
                vpY = clampedY + 6.0f + tabBarOffset;
                vpW = r.w - 12.0f;
                vpH = std::max(100.0f, clampedH - 12.0f - tabBarOffset);
            }
        }

        // Shared body callbacks used by both the main window and detached viewports.
        auto renderCfgBody = [&](forge::ForgeContext& ctx, float x, float y, float, float h) {
            const forge::ForgeTheme& th = ctx.GetTheme();
            const float invScale = (uiScale > 0.0f) ? (1.0f / uiScale) : 1.0f;
            const float rawContentW = forge::GetContentWidth(&ctx);
            const float contentW = rawContentW * invScale;
            const uint32_t textPri = th.textPrimary.ToRGBA8();
            const uint32_t textMut = th.textMuted.ToRGBA8();
            const uint32_t cardBgTop = forge::ForgeColor(th.panelHeader.r, th.panelHeader.g, th.panelHeader.b, 0.50f).ToRGBA8();
            const uint32_t cardBgBot = forge::ForgeColor(th.widgetBase.r, th.widgetBase.g, th.widgetBase.b, 0.35f).ToRGBA8();
            const uint32_t cardBd = th.border.ToRGBA8();

            forge::TabBar("MainSettingsTabs", tabs, 4, &activeTab);
            forge::PushScale(uiScale, &ctx);

            if (activeTab == 0) {
                forge::Label("Live 3D Viewport Controls", 13.0f, th.textPrimary);
                forge::TextInput("Profile Identity", profileName, sizeof(profileName), forge::ForgeDimension::Px(contentW));

                forge::SliderFloat("Field of View (Zoom)", &fov, 60.0f, 120.0f, forge::ForgeDimension::Px(contentW));
                forge::SliderFloat("Scene Ambient Light", &brightness, 0.5f, 2.0f, forge::ForgeDimension::Px(contentW));
                forge::SliderFloat("3D Geometry Scale", &renderScale, 0.5f, 1.8f, forge::ForgeDimension::Px(contentW));

                forge::Label("Transform & Shading", 13.0f, th.textPrimary);
                forge::DragFloat3("Object Position", objPos, 0.05f, -50.0f, 50.0f, "%.2f");
                forge::RadioButton("Solid Shaded", &shadingMode, 0);
                forge::RadioButton("Wireframe Overlay", &shadingMode, 1);
                wireframeMode = (shadingMode == 1);

                forge::Checkbox("Neon Specular Glow", &rayTracing);
                forge::Checkbox("Display Performance Telemetry", &showTelemetry);

                if (forge::CollapsingHeader("Theme Accent Color", &advancedColorOpen)) {
                    forge::ColorPicker("Accent Color", &themeAccent, forge::ForgeDimension::Px(contentW));
                }

                if (forge::Button("Capture Showcase Screenshot (F12)", forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(32.0f))) {
                    s_RequestScreenshot = true;
                }

                // Bottom telemetry strip.
                float cardY = y + h - 58.0f;
                if (cardY > forge::GetLayoutCursor().y + 4.0f) {
                    const auto& st = g_Backend.GetBackendStats();
                    auto& dl = ctx.GetDrawList();
                    auto& font = ctx.GetFont();
                    float cardX = x + 16.0f;
                    dl.AddRoundedRectWithBorderGradient(
                        forge::ForgeVec2(cardX, cardY), forge::ForgeVec2(cardX + rawContentW, cardY + 44.0f), 8.0f,
                        cardBgTop, cardBgBot, 1.0f, cardBd, cardBd);
                    char strip1[128], strip2[128];
                    snprintf(strip1, sizeof(strip1), "D-GUI:  %u Draw Call  |  0 Heap Allocs  |  32B Prim / Dirty Patch", st.drawCallCount);
                    snprintf(strip2, sizeof(strip2), "BACKENDS:  DX11  |  OpenGL 3.3  |  GLES 3.0  |  Vulkan  |  Metal");
                    font.AppendTextToDrawList(&dl, strip1, forge::ForgeVec2(cardX + 12.0f, cardY + 8.0f), 11.2f, th.success.ToRGBA8());
                    font.AppendTextToDrawList(&dl, strip2, forge::ForgeVec2(cardX + 12.0f, cardY + 24.0f), 10.8f, textMut);
                }
            } else if (activeTab == 1) {
                forge::Label("Reactive Audio Equalizer", 13.0f, th.textPrimary);
                forge::Checkbox("Mute Equalizer Output", &muteAll);
                forge::SliderFloat("Master Wave Amplitude", &masterVol, 0.0f, 1.0f, forge::ForgeDimension::Px(contentW));

                forge::Label("Live Audio Buffer Output", 12.5f, th.textMuted);
                float audioLoad = muteAll ? 0.0f : masterVol;
                forge::ForgeProgressBarStyle pbs = forge::ForgeProgressBarStyle::FromTheme(th);
                pbs.fillColor = themeAccent;
                pbs.textMode = forge::ForgeProgressTextMode::Overlay;
                forge::ProgressBarStyled(audioLoad, forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(18.0f), pbs, &ctx);

                if (forge::Button("Capture Showcase Screenshot (F12)", forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(34.0f))) {
                    s_RequestScreenshot = true;
                }
            } else if (activeTab == 2) {
                forge::Label("Simulation Dynamics", 13.0f, th.textPrimary);
                forge::SliderFloat("Cube Rotation Speed", &rotSpeed, 0.0f, 5.0f, forge::ForgeDimension::Px(contentW));
                forge::SliderFloat("Audio Wave Frequency", &waveFreq, 1.0f, 10.0f, forge::ForgeDimension::Px(contentW));

                static int32_t targetFps = 60;
                forge::InputInt("Target Frame Cap", &targetFps, 15, 60);

                forge::Label("Backend Parity Matrix (Live Build)", 12.5f, th.textPrimary);
                if (forge::BeginTable("BackendTable", 3, rawContentW)) {
                    forge::TableSetupColumn("Backend", rawContentW * 0.36f);
                    forge::TableSetupColumn("Shader", rawContentW * 0.34f);
                    forge::TableSetupColumn("Parity", rawContentW * 0.30f);
                    forge::TableHeadersRow();
                    forge::TableNextRow();
                    if (forge::TableNextColumn()) forge::Label("DX11", 11.5f, th.textPrimary);
                    if (forge::TableNextColumn()) forge::Label("HLSL 5.0", 11.5f, th.textMuted);
                    if (forge::TableNextColumn()) forge::Label("100% <=1", 11.5f, th.success);
                    forge::TableNextRow();
                    if (forge::TableNextColumn()) forge::Label("OpenGL 3.3", 11.5f, th.textPrimary);
                    if (forge::TableNextColumn()) forge::Label("GLSL 330", 11.5f, th.textMuted);
                    if (forge::TableNextColumn()) forge::Label("Reference", 11.5f, th.success);
                    forge::TableNextRow();
                    if (forge::TableNextColumn()) forge::Label("GLES 3.0", 11.5f, th.textPrimary);
                    if (forge::TableNextColumn()) forge::Label("GLSL 300es", 11.5f, th.textMuted);
                    if (forge::TableNextColumn()) forge::Label("99.93% exact", 11.5f, th.success);
                    forge::EndTable();
                }

                if (forge::Button("Reset Rotation Speed to Normal", forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(34.0f))) {
                    rotSpeed = 1.25f;
                    waveFreq = 4.0f;
                    targetFps = 60;
                }

                if (forge::Button("Capture Showcase Screenshot (F12)", forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(34.0f))) {
                    s_RequestScreenshot = true;
                }
            } else if (activeTab == 3) {
                forge::Label("Graphics Quality Presets", 13.0f, th.textPrimary);
                if (forge::Dropdown("Active Profile", &presetIndex, qualityPresets, 3, &presetDropdownOpen, forge::ForgeDimension::Px(contentW))) {
                    if (presetIndex == 0) {
                        fov = 75.0f; renderScale = 0.75f; brightness = 0.7f; rayTracing = false; wireframeMode = true;
                    } else if (presetIndex == 1) {
                        fov = 85.0f; renderScale = 1.0f; brightness = 1.0f; rayTracing = false; wireframeMode = false;
                    } else if (presetIndex == 2) {
                        fov = 90.0f; renderScale = 1.0f; brightness = 1.2f; rayTracing = true; wireframeMode = false;
                    }
                }

                if (forge::Button("Reset All Parameters to Default", forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(34.0f))) {
                    fov = 90.0f;
                    brightness = 1.0f;
                    renderScale = 1.0f;
                    masterVol = 0.85f;
                    muteAll = false;
                    rotSpeed = 1.25f;
                    waveFreq = 4.0f;
                    rayTracing = true;
                    wireframeMode = false;
                    showTelemetry = true;
                    themeAccent = th.accent;
                }

                // Local splitter preview (isolated from root DockSpace 1).
                static float s_DemoSplitRatio = 0.42f;
                static int s_DockSlot = 0;

                forge::Label("Interactive Docking & Splitter Preview", 13.0f, th.textPrimary);
                forge::Label("Drag divider to resize, or press F5 to reset window layout:", 11.2f, th.textMuted);

                const forge::ForgeVec2 dockOrigin = forge::GetLayoutCursor();
                const float dockH = 112.0f;
                const forge::ForgeRect dockBounds(dockOrigin.x, dockOrigin.y, rawContentW, dockH);
                auto& dDl = ctx.GetDrawList();
                auto& dFont = ctx.GetFont();

                dDl.AddRoundedRectWithBorder(dockBounds.Position(), dockBounds.Position() + dockBounds.Size(), 8.0f,
                                             forge::ForgeColor(th.background.r, th.background.g, th.background.b, 0.72f).ToRGBA8(),
                                             1.0f, cardBd);

                forge::Splitter("DemoDockSplit", dockBounds, &s_DemoSplitRatio, forge::ForgeSplitDir::Left, 0.2f, 0.8f, &ctx);

                const float leftW = rawContentW * s_DemoSplitRatio - 6.0f;
                const float rightX = dockOrigin.x + rawContentW * s_DemoSplitRatio + 6.0f;
                const float rightW = rawContentW * (1.0f - s_DemoSplitRatio) - 6.0f;
                const forge::ForgeRect leftRect(dockOrigin.x + 4.0f, dockOrigin.y + 4.0f, std::max(24.0f, leftW - 2.0f), dockH - 8.0f);
                const forge::ForgeRect rightRect(rightX, dockOrigin.y + 4.0f, std::max(24.0f, rightW - 4.0f), dockH - 8.0f);

                const uint32_t leftBg = (s_DockSlot == 1 || s_DockSlot == 3)
                    ? forge::ForgeColor(th.accent.r, th.accent.g, th.accent.b, 0.22f).ToRGBA8()
                    : cardBgTop;
                const uint32_t rightBg = (s_DockSlot == 2 || s_DockSlot == 3)
                    ? forge::ForgeColor(th.accent.r, th.accent.g, th.accent.b, 0.22f).ToRGBA8()
                    : cardBgTop;

                dDl.AddRoundedRectWithBorder(leftRect.Position(), leftRect.Position() + leftRect.Size(), 6.0f, leftBg, 1.0f, cardBd);
                dDl.AddRoundedRectWithBorder(rightRect.Position(), rightRect.Position() + rightRect.Size(), 6.0f, rightBg, 1.0f, cardBd);

                char leftLbl[48], rightLbl[48];
                snprintf(leftLbl, sizeof(leftLbl), "Left  %.0f%%", s_DemoSplitRatio * 100.0f);
                snprintf(rightLbl, sizeof(rightLbl), "Right  %.0f%%", (1.0f - s_DemoSplitRatio) * 100.0f);
                dFont.AppendTextToDrawList(&dDl, leftLbl, forge::ForgeVec2(leftRect.x + 10.0f, leftRect.y + 10.0f), 11.5f, textPri);
                dFont.AppendTextToDrawList(&dDl, rightLbl, forge::ForgeVec2(rightRect.x + 10.0f, rightRect.y + 10.0f), 11.5f, textPri);

                const char* dockStatus = (s_DockSlot == 1) ? "Docked: Left"
                                       : (s_DockSlot == 2) ? "Docked: Right"
                                       : (s_DockSlot == 3) ? "Docked: Center"
                                       : "State: Floating";
                const forge::ForgeVec2 badgeTarget = (s_DockSlot == 2)
                    ? forge::ForgeVec2(rightRect.x + 10.0f, rightRect.y + 34.0f)
                    : forge::ForgeVec2(leftRect.x + 10.0f, leftRect.y + 34.0f);
                dFont.AppendTextToDrawList(&dDl, dockStatus, badgeTarget, 11.0f, th.success.ToRGBA8());

                forge::SetLayoutCursor(forge::ForgeVec2(dockOrigin.x, dockOrigin.y + dockH + 10.0f));

                const float btnGap = 6.0f;
                const float btnW = (contentW - (btnGap * 3.0f) * invScale) * 0.25f;
                forge::BeginRow(30.0f, btnGap, forge::ForgeAlignment::Center);
                if (forge::Button("Dock Left", forge::ForgeDimension::Px(btnW), forge::ForgeDimension::Px(28.0f))) s_DockSlot = 1;
                if (forge::Button("Dock Right", forge::ForgeDimension::Px(btnW), forge::ForgeDimension::Px(28.0f))) s_DockSlot = 2;
                if (forge::Button("Center", forge::ForgeDimension::Px(btnW), forge::ForgeDimension::Px(28.0f))) s_DockSlot = 3;
                if (forge::Button("Undock", forge::ForgeDimension::Px(btnW), forge::ForgeDimension::Px(28.0f))) s_DockSlot = 0;
                forge::EndRow();

                const float halfW = (contentW - btnGap * invScale) * 0.5f;
                forge::BeginRow(30.0f, btnGap, forge::ForgeAlignment::Center);
                if (forge::Button("Save Layout (.ini)", forge::ForgeDimension::Px(halfW), forge::ForgeDimension::Px(28.0f))) {
                    forge::RegisterWindowRect("EngineCfg", forge::ForgeRect(winX, winY, winW, winH), &ctx);
                    forge::RegisterWindowRect("ViewportWin", forge::ForgeRect(vpX, vpY, vpW, vpH), &ctx);
                    g_Coordinator.SaveIniToDisk("forgeui_layout.ini");
                }
                if (forge::Button("Load Layout (.ini)", forge::ForgeDimension::Px(halfW), forge::ForgeDimension::Px(28.0f))) {
                    g_Coordinator.LoadIniFromDisk("forgeui_layout.ini");
                }
                forge::EndRow();
            }

            forge::PopScale(&ctx);
        };

        auto renderVpBody = [&](forge::ForgeContext& ctx, float x, float y, float w, float h, int curFbW, int curFbH, float curDpi) {
            const forge::ForgeTheme& th = ctx.GetTheme();
            const uint32_t textPri = th.textPrimary.ToRGBA8();
            const uint32_t textMut = th.textMuted.ToRGBA8();
            const uint32_t cardBg = forge::ForgeColor(th.panelHeader.r, th.panelHeader.g, th.panelHeader.b, 0.50f).ToRGBA8();
            const uint32_t cardBgBot = forge::ForgeColor(th.widgetBase.r, th.widgetBase.g, th.widgetBase.b, 0.30f).ToRGBA8();
            const uint32_t cardBd = th.border.ToRGBA8();
            forge::Label("Real-Time Reactive Simulation Canvas", 13.0f, th.textPrimary);

            auto& drawList = ctx.GetDrawList();
            float canvasX = x + 16.0f;
            float canvasY = forge::GetLayoutCursor().y + 4.0f;
            float canvasW = w - 32.0f;
            float canvasH = 192.0f;

            uint32_t canvasBg = forge::ForgeColor(0.039f, 0.035f, 0.031f, 0.64f).ToRGBA8();
            drawList.AddRoundedRectWithBorderGradient(
                forge::ForgeVec2(canvasX, canvasY), forge::ForgeVec2(canvasX + canvasW, canvasY + canvasH), 8.0f,
                canvasBg, canvasBg, 1.0f,
                forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.16f).ToRGBA8(),
                forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.06f).ToRGBA8());

            // Clip geometry to canvas bounds.
            drawList.PushClipRect(forge::ForgeVec4(canvasX + 1.0f, canvasY + 1.0f, canvasX + canvasW - 1.0f, canvasY + canvasH - 1.0f));

            uint32_t gridCol = forge::ForgeColor(1.0f, 0.96f, 0.90f, 0.042f).ToRGBA8();
            for (float gx = canvasX + 30.0f; gx < canvasX + canvasW; gx += 30.0f) {
                drawList.AddRect(forge::ForgeVec2(gx, canvasY + 1.0f), forge::ForgeVec2(gx + 1.0f, canvasY + canvasH - 1.0f), gridCol);
            }
            for (float gy = canvasY + 30.0f; gy < canvasY + canvasH; gy += 30.0f) {
                drawList.AddRect(forge::ForgeVec2(canvasX + 1.0f, gy), forge::ForgeVec2(canvasX + canvasW - 1.0f, gy + 1.0f), gridCol);
            }

            float centerX = canvasX + canvasW * 0.5f;
            float centerY = canvasY + canvasH * 0.5f;

            uint32_t crosshairCol = forge::ForgeColor(1.0f, 0.96f, 0.90f, 0.16f).ToRGBA8();
            drawList.AddRect(forge::ForgeVec2(centerX - 12.0f, centerY), forge::ForgeVec2(centerX + 12.0f, centerY + 1.0f), crosshairCol);
            drawList.AddRect(forge::ForgeVec2(centerX, centerY - 12.0f), forge::ForgeVec2(centerX + 1.0f, centerY + 12.0f), crosshairCol);

            float fovScale = (fov / 90.0f) * renderScale;
            float rot = static_cast<float>(simTime) * rotSpeed;
            float cosR = std::cos(rot);
            float sinR = std::sin(rot);

            float boxSize = 46.0f * fovScale;
            float hx = boxSize * 0.707f;
            float hy = boxSize * 0.707f;

            forge::ForgeVec2 p0(centerX + (-hx * cosR - -hy * sinR), centerY + (-hx * sinR + -hy * cosR));
            forge::ForgeVec2 p1(centerX + ( hx * cosR - -hy * sinR), centerY + ( hx * sinR + -hy * cosR));
            forge::ForgeVec2 p2(centerX + ( hx * cosR -  hy * sinR), centerY + ( hx * sinR +  hy * cosR));
            forge::ForgeVec2 p3(centerX + (-hx * cosR -  hy * sinR), centerY + (-hx * sinR +  hy * cosR));

            if (!wireframeMode) {
                uint32_t solidFill = forge::ForgeColor(themeAccent.r, themeAccent.g, themeAccent.b, 0.24f).ToRGBA8();
                drawList.AddQuadFilled(p0, p1, p2, p3, solidFill);
            }
            uint32_t geomBorder = rayTracing ? forge::ForgeColor(0.95f, 0.97f, 1.00f, 0.96f).ToRGBA8() : forge::ForgeColor(0.76f, 0.81f, 0.89f, 0.88f).ToRGBA8();
            drawList.AddLine(p0, p1, 2.0f, geomBorder);
            drawList.AddLine(p1, p2, 2.0f, geomBorder);
            drawList.AddLine(p2, p3, 2.0f, geomBorder);
            drawList.AddLine(p3, p0, 2.0f, geomBorder);

            uint32_t specCol = forge::ForgeColor(1.0f, 0.97f, 0.92f, 1.0f).ToRGBA8();
            drawList.AddCircle(p0, 3.2f, specCol);
            drawList.AddCircle(p1, 3.2f, specCol);
            drawList.AddCircle(p2, 3.2f, specCol);
            drawList.AddCircle(p3, 3.2f, specCol);

            drawList.PopClipRect();

            // Corner status badges.
            {
                auto& hudFont = ctx.GetFont();
                const uint32_t pillBg = forge::ForgeColor(0.08f, 0.07f, 0.065f, 0.78f).ToRGBA8();
                const uint32_t pillBd = forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.16f).ToRGBA8();
                char resPill[48];
                snprintf(resPill, sizeof(resPill), "%dx%d  |  SDF + MSDF", curFbW, curFbH);
                drawList.AddRoundedRectWithBorder(forge::ForgeVec2(canvasX + 10.0f, canvasY + 10.0f), forge::ForgeVec2(canvasX + 158.0f, canvasY + 32.0f), 5.0f, pillBg, 1.0f, pillBd);
                hudFont.AppendTextToDrawList(&drawList, resPill, forge::ForgeVec2(canvasX + 18.0f, canvasY + 15.0f), 11.0f, forge::ForgeColor(0.88f, 0.85f, 0.81f, 1.0f).ToRGBA8());

                const char* dcPill = "1 DRAW CALL";
                drawList.AddRoundedRectWithBorder(forge::ForgeVec2(canvasX + canvasW - 102.0f, canvasY + 10.0f), forge::ForgeVec2(canvasX + canvasW - 10.0f, canvasY + 32.0f), 5.0f, pillBg, 1.0f, forge::ForgeColor(0.431f, 0.906f, 0.718f, 0.45f).ToRGBA8());
                hudFont.AppendTextToDrawList(&drawList, dcPill, forge::ForgeVec2(canvasX + canvasW - 92.0f, canvasY + 15.0f), 11.0f, forge::ForgeColor(0.431f, 0.906f, 0.718f, 1.0f).ToRGBA8());
            }

            float telY = canvasY + canvasH + 14.0f;
            if (showTelemetry) {
                const auto& stats = g_Backend.GetBackendStats();
                char buf1[128], buf2[128], buf3[128], buf4[128];
                snprintf(buf1, sizeof(buf1), "FPS: %.1f   |   Frame: %.2f ms   |   Layout: %.1f us", fps, (fps > 0.0 ? 1000.0 / fps : 16.6), layoutUs);
                snprintf(buf2, sizeof(buf2), "Draw Calls: %u   |   Vertices: %u   |   Indices: %u", stats.drawCallCount, stats.vertexCount, stats.indexCount);
                snprintf(buf3, sizeof(buf3), "VBO: %.1f KB   |   IBO: %.1f KB   |   DPI: %.2fx   |   %dx%d",
                         (float)stats.vboBytes / 1024.0f, (float)stats.iboBytes / 1024.0f, curDpi, curFbW, curFbH);
                snprintf(buf4, sizeof(buf4), "Specular: %s   |   Shading: %s   |   Speed: %.2fx", rayTracing ? "ON" : "OFF", wireframeMode ? "WIREFRAME" : "SOLID", rotSpeed);

                auto& font = ctx.GetFont();
                font.AppendTextToDrawList(&drawList, buf1, forge::ForgeVec2(canvasX, telY), 12.2f, th.success.ToRGBA8());
                font.AppendTextToDrawList(&drawList, buf2, forge::ForgeVec2(canvasX, telY + 18.0f), 12.2f, textPri);
                font.AppendTextToDrawList(&drawList, buf3, forge::ForgeVec2(canvasX, telY + 36.0f), 12.2f, textPri);
                font.AppendTextToDrawList(&drawList, buf4, forge::ForgeVec2(canvasX, telY + 54.0f), 12.2f, textMut);
            }

            float eqY = telY + (showTelemetry ? 80.0f : 14.0f);
            auto& font = ctx.GetFont();
            font.AppendTextToDrawList(&drawList, "Reactive Audio Frequency Equalizer (18 Bands)", forge::ForgeVec2(canvasX, eqY), 12.2f, textPri);

            const int numBands = 18;
            float bandW = (canvasW - (numBands - 1) * 5.0f) / numBands;
            float effVol = muteAll ? 0.0f : masterVol;
            float eqBarsY = eqY + 22.0f;
            float maxBarH = 54.0f;

            uint32_t slotBg = th.widgetBase.ToRGBA8();

            for (int b = 0; b < numBands; ++b) {
                const float stF = static_cast<float>(simTime);
                float freqAmp = std::abs(std::sin(stF * waveFreq + b * 0.45f)) * 0.7f + std::abs(std::cos(stF * 2.0f + b * 0.28f)) * 0.3f;
                float bandH = std::max(6.0f, freqAmp * maxBarH * effVol);
                float bx = canvasX + b * (bandW + 5.0f);
                float by = eqBarsY + (maxBarH - bandH);

                drawList.AddRoundedRect(forge::ForgeVec2(bx, eqBarsY), forge::ForgeVec2(bx + bandW, eqBarsY + maxBarH), 4.0f, slotBg);

                float t = static_cast<float>(b) / static_cast<float>(numBands - 1);
                forge::ForgeColor barTop(
                    std::clamp(th.accent.r + (th.accentHover.r - th.accent.r) * t, 0.0f, 1.0f),
                    std::clamp(th.accent.g + (th.accentHover.g - th.accent.g) * t, 0.0f, 1.0f),
                    std::clamp(th.accent.b + (th.accentHover.b - th.accent.b) * t, 0.0f, 1.0f), 0.94f);
                forge::ForgeColor barBot(barTop.r * 0.6f, barTop.g * 0.6f, barTop.b * 0.6f, 0.30f);

                drawList.AddRoundedRectGradient(forge::ForgeVec2(bx, by), forge::ForgeVec2(bx + bandW, eqBarsY + maxBarH), 4.0f, barTop.ToRGBA8(), barBot.ToRGBA8());
            }

            // Lower cards: scene hierarchy and radial SDF gauges.
            float treeY = eqBarsY + maxBarH + 18.0f;
            float treeCardH = (y + h - 16.0f) - treeY;
            if (treeCardH > 64.0f) {
                float splitGap = 10.0f;
                float leftCardW = canvasW * 0.54f;
                float rightCardX = canvasX + leftCardW + splitGap;
                float rightCardW = canvasW - leftCardW - splitGap;

                // Scene hierarchy card.
                drawList.AddRoundedRectWithBorderGradient(
                    forge::ForgeVec2(canvasX, treeY), forge::ForgeVec2(canvasX + leftCardW, treeY + treeCardH), 8.0f,
                    cardBg, cardBgBot, 1.0f, cardBd, cardBd);
                font.AppendTextToDrawList(&drawList, "Scene Hierarchy", forge::ForgeVec2(canvasX + 12.0f, treeY + 10.0f), 12.0f, textPri);
                forge::PushContainerLayout(canvasX + 12.0f, treeY + 32.0f, leftCardW - 24.0f, 3.0f, false);
                forge::SetNextItemOpen(true);
                if (forge::TreeNodeEx("World Root (Active)", true, false)) {
                    forge::TreeNodeEx("MainCamera [FOV 90]", false, true);
                    forge::TreeNodeEx("ViewportQuad [SDF]", false, true);
                    forge::TreeNodeEx("HUDGauges [Radial]", false, true);
                    forge::TreePop();
                }
                forge::PopContainerLayout();

                // Radial SDF gauge card.
                drawList.AddRoundedRectWithBorderGradient(
                    forge::ForgeVec2(rightCardX, treeY), forge::ForgeVec2(rightCardX + rightCardW, treeY + treeCardH), 8.0f,
                    cardBg, cardBgBot, 1.0f, cardBd, cardBd);
                font.AppendTextToDrawList(&drawList, "HUD Radial Gauges (SDF)", forge::ForgeVec2(rightCardX + 12.0f, treeY + 10.0f), 12.0f, textPri);

                const float gaugeR = 23.0f;
                const float gaugeInner = 16.0f;
                const float gaugeY = treeY + 58.0f;
                const float colStep = rightCardW / 3.0f;
                const uint32_t trackCol = th.widgetBase.ToRGBA8();
                struct GaugeSpec { const char* label; const char* pct; float val; uint32_t col; };
                const GaugeSpec gauges[3] = {
                    { "HP",  "84%", 0.84f, th.accentHover.ToRGBA8() },
                    { "GPU", "68%", 0.68f, th.accent.ToRGBA8() },
                    { "CD",  "52%", 0.52f, th.success.ToRGBA8() }
                };
                for (int gi = 0; gi < 3; ++gi) {
                    float gx = rightCardX + colStep * (static_cast<float>(gi) + 0.5f);
                    drawList.AddRadialGauge(forge::ForgeVec2(gx, gaugeY), gaugeR, gaugeInner, 1.0f, trackCol);
                    drawList.AddRadialGauge(forge::ForgeVec2(gx, gaugeY), gaugeR, gaugeInner, gauges[gi].val, gauges[gi].col);
                    forge::ForgeVec2 pSz = font.MeasureText(gauges[gi].pct, 10.5f);
                    font.AppendTextToDrawList(&drawList, gauges[gi].pct, forge::ForgeVec2(gx - pSz.x * 0.5f, gaugeY - 6.0f), 10.5f, textPri);
                    forge::ForgeVec2 lSz = font.MeasureText(gauges[gi].label, 10.5f);
                    font.AppendTextToDrawList(&drawList, gauges[gi].label, forge::ForgeVec2(gx - lSz.x * 0.5f, gaugeY + gaugeR + 6.0f), 10.5f, textMut);
                }
            }
        };

        struct DemoHostState {
            decltype(renderCfgBody)* cfgFn;
            decltype(renderVpBody)* vpFn;
            decltype(attachSecondaryCallbacks)* attachFn;
            uint64_t fontAtlas;
            const char* kCfgTitle;
            const char* kVpTitle;
            bool* sCfgOpen;
            bool* sVpOpen;
        };
        DemoHostState hostState{ &renderCfgBody, &renderVpBody, &attachSecondaryCallbacks, fontAtlas, kCfgTitle, kVpTitle, &s_CfgOpen, &s_VpOpen };
        forge::ForgeViewportHostCallbacks vpCallbacks{};
        vpCallbacks.userData = &hostState;
        vpCallbacks.onCreateContext = [](void* ud, forge::ForgeViewportID vpId, const forge::ForgeViewportDesc&) -> forge::ForgeContext* {
            auto* st = static_cast<DemoHostState*>(ud);
            auto* secCtx = new forge::ForgeContext();
            secCtx->GetFont().SetAtlasTextureHandle(st->fontAtlas);
            if (GLFWwindow* secWin = g_ViewportBackend.GetGLFWWindow(vpId)) {
                (*st->attachFn)(secWin, secCtx);
            }
            return secCtx;
        };
        vpCallbacks.onDestroyContext = [](void*, forge::ForgeViewportID, forge::ForgeContext* ctx) {
            delete ctx;
        };
        vpCallbacks.onWindowClosed = [](void* ud, std::string_view title) {
            auto* st = static_cast<DemoHostState*>(ud);
            if (title == st->kCfgTitle) *st->sCfgOpen = false;
            if (title == st->kVpTitle) *st->sVpOpen = false;
        };
        vpCallbacks.onRenderWindowBody = [](void* ud, forge::ForgeContext& ctx, std::string_view title,
                                            const forge::ForgeRect& bodyRect, forge::ForgeViewportID vpId,
                                            const forge::ForgeVec2& dpi) {
            auto* st = static_cast<DemoHostState*>(ud);
            if (title == st->kCfgTitle) {
                (*st->cfgFn)(ctx, bodyRect.x, bodyRect.y, bodyRect.w, bodyRect.h);
            } else if (title == st->kVpTitle) {
                GLFWwindow* secWin = g_ViewportBackend.GetGLFWWindow(vpId);
                int sFbW = static_cast<int>(bodyRect.w), sFbH = static_cast<int>(bodyRect.h);
                if (secWin) glfwGetFramebufferSize(secWin, &sFbW, &sFbH);
                (*st->vpFn)(ctx, bodyRect.x, bodyRect.y, bodyRect.w, bodyRect.h, sFbW, sFbH, dpi.x);
            }
        };
        static bool s_CoordInit = false;
        if (!s_CoordInit) {
            g_Coordinator.Initialize(&g_ViewportMgr, &g_Context, 1u, vpCallbacks);
            s_CoordInit = true;
        } else {
            g_Coordinator.SetCallbacks(vpCallbacks);
        }

        forge::SetCurrentContext(&g_Context);
        if (s_ActiveView == DemoView::Studio) {
            if (showCfgWin && forge::BeginWindow(kCfgTitle, &winX, &winY, &winW, &winH, &s_CfgOpen)) {
                renderCfgBody(g_Context, winX, winY, winW, winH);
                forge::EndWindow(&g_Context);
            }
            g_Coordinator.TrackMainWindowTearOff(kCfgTitle, cfgId, &winX, &winY, &winW, &winH, 16.0f);

            if (showVpWin && forge::BeginWindow(kVpTitle, &vpX, &vpY, &vpW, &vpH, &s_VpOpen)) {
                renderVpBody(g_Context, vpX, vpY, vpW, vpH, fbW, fbH, dpiScaleX);
                forge::EndWindow(&g_Context);
            }
            g_Coordinator.TrackMainWindowTearOff(kVpTitle, vpId, &vpX, &vpY, &vpW, &vpH, 16.0f);

            if (showDockCompassPreview) {
                forge::QueueDockCompassOverlayForRect(1u, forge::ForgeRect(vpX, vpY, vpW, vpH),
                                                      forge::ForgeDockDropZone::Center, true);
            }
            forge::FlushDockCompassOverlay(&g_Context);
        } else if (s_ActiveView == DemoView::Widgets) {
            static char s_HintBuf[64] = "";
            static char s_NotesBuf[256] = "Multiline text input.\nClick to place caret or use arrow keys.";
            static float s_DragVal = 1.5f;
            static float s_Drag2[2] = { 0.4f, 0.8f };
            static int32_t s_DragInt = 42;
            static int32_t s_ComboIdx = 1;
            static const char* kComboItems[3] = { "Perspective", "Orthographic", "Isometric" };
            static bool s_SelItems[3] = { true, false, false };
            static float s_BareVal = 0.62f;
            static float s_LeftVal = 0.78f;
            static float s_AboveVal = 0.45f;
            static float s_RightVal = 0.35f;
            static float s_InnerScroll = 0.0f;
            static bool s_ShowModal = false;
            static char s_DroppedAsset[48] = "Drop item here";
            static char s_LastPopupAction[48] = "None";

            auto& dl = g_Context.GetDrawList();
            auto& font = g_Context.GetFont();
            const float pad = 16.0f;
            const float gap = 16.0f;
            const float fW = static_cast<float>(windowW);
            const float fH = static_cast<float>(windowH);
            const float cardW = (fW - pad * 2.0f - gap) * 0.5f;
            const float cardH = std::max(240.0f, fH - kTopBarH - pad * 2.0f);
            const float leftX = pad;
            const float rightX = pad + cardW + gap;
            const float cardY = kTopBarH + pad;
            const float innerW = cardW - 36.0f;
            const float safeScale = std::max(uiScale, 0.25f);
            const float scaledW = innerW / safeScale;

            dl.AddRoundedRectWithBorder(forge::ForgeVec2(leftX, cardY), forge::ForgeVec2(leftX + cardW, cardY + cardH),
                                        10.0f, activeTheme.panelBg.ToRGBA8(), 1.0f, activeTheme.border.ToRGBA8());
            dl.AddRoundedRectEx(forge::ForgeVec2(leftX + 1.0f, cardY + 1.0f), forge::ForgeVec2(leftX + cardW - 1.0f, cardY + 34.0f),
                                9.0f, forge::FORGE_CORNER_TOP, activeTheme.panelHeader.ToRGBA8());
            font.AppendTextToDrawList(&dl, "Text, Scrubbers, Combo & Slider Layouts",
                                      forge::ForgeVec2(leftX + 18.0f, cardY + 10.0f), 13.0f, activeTheme.textPrimary.ToRGBA8());

            dl.AddRoundedRectWithBorder(forge::ForgeVec2(rightX, cardY), forge::ForgeVec2(rightX + cardW, cardY + cardH),
                                        10.0f, activeTheme.panelBg.ToRGBA8(), 1.0f, activeTheme.border.ToRGBA8());
            dl.AddRoundedRectEx(forge::ForgeVec2(rightX + 1.0f, cardY + 1.0f), forge::ForgeVec2(rightX + cardW - 1.0f, cardY + 34.0f),
                                9.0f, forge::FORGE_CORNER_TOP, activeTheme.panelHeader.ToRGBA8());
            font.AppendTextToDrawList(&dl, "Popups, Modal, Cross-Theme, Drag-Drop & Scroll",
                                      forge::ForgeVec2(rightX + 18.0f, cardY + 10.0f), 13.0f, activeTheme.textPrimary.ToRGBA8());

            // Left column.
            forge::PushContainerLayout(leftX + 18.0f, cardY + 48.0f, innerW, 10.0f, false);
            forge::PushScale(uiScale, &g_Context);
            forge::InputTextWithHint("Search", "Filter assets...", s_HintBuf, sizeof(s_HintBuf), forge::ForgeDimension::Px(scaledW), &g_Context);
            forge::InputTextMultiline("Notes", s_NotesBuf, sizeof(s_NotesBuf), forge::ForgeVec2(innerW, 74.0f), &g_Context);
            forge::DragFloat("Drag Float", &s_DragVal, 0.05f, -10.0f, 10.0f, "%.2f", &g_Context);
            forge::DragFloat2("UV Offset", s_Drag2, 0.01f, 0.0f, 1.0f, "%.2f", &g_Context);
            forge::DragInt("Iterations", &s_DragInt, 1.0f, 1, 256, &g_Context);
            if (forge::BeginCombo("Projection", kComboItems[s_ComboIdx], forge::ForgeDimension::Px(scaledW), &g_Context)) {
                for (int ci = 0; ci < 3; ++ci) {
                    if (forge::Selectable(kComboItems[ci], s_ComboIdx == ci, forge::ForgeVec2(0.0f, 0.0f), &g_Context)) {
                        s_ComboIdx = ci;
                    }
                }
                forge::EndCombo(&g_Context);
            }

            forge::Label("Slider Layouts (Bare, Left, Above, Right)", 12.5f, activeTheme.textPrimary);
            forge::ForgeSliderStyle bareSt = forge::ForgeSliderStyle::FromTheme(activeTheme);
            bareSt.layout = forge::ForgeSliderLayout::Bare;
            bareSt.thumbShape = forge::ForgeSliderThumbShape::Circle;
            bareSt.trackHeight = 5.0f;
            bareSt.thumbWidth = 12.0f;
            bareSt.thumbHeight = 12.0f;
            forge::SliderFloat("BareSlider", &s_BareVal, 0.0f, 1.0f, forge::ForgeDimension::Px(scaledW), bareSt, &g_Context);

            forge::ForgeSliderStyle leftSt = forge::ForgeSliderStyle::FromTheme(activeTheme);
            leftSt.layout = forge::ForgeSliderLayout::LabelLeft;
            leftSt.thumbShape = forge::ForgeSliderThumbShape::Circle;
            leftSt.trackHeight = 5.0f;
            leftSt.thumbWidth = 12.0f;
            leftSt.thumbHeight = 12.0f;
            forge::SliderFloat("Bloom", &s_LeftVal, 0.0f, 1.0f, forge::ForgeDimension::Px(scaledW), leftSt, &g_Context);

            forge::ForgeSliderStyle aboveSt = forge::ForgeSliderStyle::FromTheme(activeTheme);
            aboveSt.layout = forge::ForgeSliderLayout::LabelAbove;
            aboveSt.trackHeight = 8.0f;
            aboveSt.height = 30.0f;
            forge::SliderFloat("Sharpness", &s_AboveVal, 0.0f, 1.0f, forge::ForgeDimension::Px(scaledW), aboveSt, &g_Context);

            forge::ForgeSliderStyle rightSt = forge::ForgeSliderStyle::FromTheme(activeTheme);
            rightSt.layout = forge::ForgeSliderLayout::LabelRight;
            rightSt.thumbShape = forge::ForgeSliderThumbShape::Rect;
            rightSt.trackHeight = 10.0f;
            forge::SliderFloat("Bias", &s_RightVal, 0.0f, 1.0f, forge::ForgeDimension::Px(scaledW), rightSt, &g_Context);
            forge::PopScale(&g_Context);
            forge::PopContainerLayout();

            // Right column.
            forge::PushContainerLayout(rightX + 18.0f, cardY + 48.0f, innerW, 12.0f, false);
            forge::Label("Overlays & Cross-Theme Override", 12.5f, activeTheme.textPrimary);
            bool popupHovered = false;
            forge::BeginRow(32.0f, 8.0f, forge::ForgeAlignment::Center, &g_Context);
            if (forge::Button("Popup", forge::ForgeDimension::Px(84.0f), forge::ForgeDimension::Px(28.0f), {}, &g_Context)) {
                forge::OpenPopup("DemoActionsPopup", &g_Context);
            }
            popupHovered = forge::IsItemHovered(&g_Context);
            if (forge::Button("Modal", forge::ForgeDimension::Px(84.0f), forge::ForgeDimension::Px(28.0f), {}, &g_Context)) {
                s_ShowModal = true;
            }
            const forge::ForgeTheme coral = forge::ForgeTheme::CarbonCoral();
            forge::PushTheme(coral, &g_Context);
            forge::ForgeButtonStyle coralBs = forge::ForgeButtonStyle::FromTheme(coral);
            coralBs.normalBg = coral.accent;
            coralBs.hoveredBg = coral.accentHover;
            coralBs.borderColor = coral.accentHover;
            coralBs.textColor = forge::ForgeColor(0.06f, 0.06f, 0.08f, 1.0f);
            forge::Button("Coral Override", forge::ForgeDimension::Px(124.0f), forge::ForgeDimension::Px(28.0f), coralBs, &g_Context);
            forge::PopTheme(&g_Context);
            forge::ColorButton("AccentSwatch", themeAccent, forge::ForgeVec2(28.0f, 28.0f), &g_Context);
            forge::EndRow(&g_Context);

            char actionStatus[96];
            snprintf(actionStatus, sizeof(actionStatus), "Last popup action: %s", s_LastPopupAction);
            forge::Label(actionStatus, 11.5f, activeTheme.textMuted);

            forge::Label("Drag & Drop Payload", 12.5f, activeTheme.textPrimary);
            forge::BeginRow(30.0f, 10.0f, forge::ForgeAlignment::Center, &g_Context);
            forge::Selectable("Hero.mesh", &s_SelItems[0], forge::ForgeVec2(116.0f, 26.0f), &g_Context);
            if (forge::BeginDragDropSource(&g_Context)) {
                const char asset[] = "Hero.mesh";
                forge::SetDragDropPayload("ASSET", asset, sizeof(asset), &g_Context);
                forge::EndDragDropSource(&g_Context);
            }
            forge::Button(s_DroppedAsset, forge::ForgeDimension::Px(180.0f), forge::ForgeDimension::Px(26.0f), {}, &g_Context);
            if (forge::BeginDragDropTarget(&g_Context)) {
                if (const auto* payload = forge::AcceptDragDropPayload("ASSET", &g_Context)) {
                    snprintf(s_DroppedAsset, sizeof(s_DroppedAsset), "Got: %s", reinterpret_cast<const char*>(payload->data));
                }
                forge::EndDragDropTarget(&g_Context);
            }
            forge::EndRow(&g_Context);

            forge::Label("Scrollable List (Wheel Down Scrolls Down)", 12.5f, activeTheme.textPrimary);
            forge::ForgeScrollbarStyle sb = forge::ForgeScrollbarStyle::FromTheme(activeTheme);
            sb.mode = forge::ForgeScrollbarMode::AlwaysShow;
            const float scrollH = std::max(140.0f, cardH - 250.0f);
            if (forge::BeginScrollViewStyled("GalleryScroll", forge::ForgeDimension::Px(innerW), forge::ForgeDimension::Px(scrollH), &s_InnerScroll, sb, &g_Context)) {
                for (int ri = 0; ri < 16; ++ri) {
                    char rlbl[32];
                    snprintf(rlbl, sizeof(rlbl), "Scrollable Item %d", ri + 1);
                    forge::Selectable(rlbl, ri == 0, forge::ForgeVec2(0.0f, 0.0f), &g_Context);
                }
                forge::EndScrollView(&g_Context);
            }
            forge::PopContainerLayout();

            // Overlays drawn last so they appear above both columns without clipping.
            if (popupHovered && !forge::IsPopupOpen("DemoActionsPopup", &g_Context)) {
                forge::SetTooltip("Opens context menu popup above all widgets", &g_Context);
            }
            if (forge::BeginPopup("DemoActionsPopup", &g_Context)) {
                if (forge::MenuItem("Duplicate", "Ctrl+D", false, true, &g_Context)) {
                    snprintf(s_LastPopupAction, sizeof(s_LastPopupAction), "Duplicate");
                    forge::CloseCurrentPopup(&g_Context);
                }
                if (forge::MenuItem("Delete", "Del", false, true, &g_Context)) {
                    snprintf(s_LastPopupAction, sizeof(s_LastPopupAction), "Delete");
                    forge::CloseCurrentPopup(&g_Context);
                }
                forge::EndPopup(&g_Context);
            }
            if (forge::ModalDialog("ForgeUI Modal", &s_ShowModal, forge::ForgeDimension::Px(360.0f), forge::ForgeDimension::Px(160.0f), &g_Context)) {
                forge::Label("Centered modal rendered above active panels.", 12.0f, activeTheme.textPrimary);
                forge::Label("Click outside or press Escape to dismiss.", 11.5f, activeTheme.textMuted);
                if (forge::Button("Close", forge::ForgeDimension::Px(96.0f), forge::ForgeDimension::Px(28.0f), {}, &g_Context)) {
                    s_ShowModal = false;
                }
                forge::EndModalDialog(&g_Context);
            }
        } else if (s_ActiveView == DemoView::Themes) {
            struct ThemeCard { const char* title; int presetIdx; forge::ForgeTheme (*factory)(); };
            static const ThemeCard kCards[4] = {
                { "Obsidian Indigo (Default)", 0, forge::ForgeTheme::ObsidianIndigo },
                { "Monochrome Slate",          1, forge::ForgeTheme::MonochromeSlate },
                { "Deep Canvas Sky",           2, forge::ForgeTheme::DeepCanvasSky },
                { "Carbon Coral",              3, forge::ForgeTheme::CarbonCoral }
            };
            static int32_t s_CardTab[4] = { 1, 1, 1, 1 };
            static float s_CardFov[4] = { 95.0f, 95.0f, 95.0f, 95.0f };
            static float s_CardSharp[4] = { 0.65f, 0.65f, 0.65f, 0.65f };
            static float s_CardBlur[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            static float s_CardGamma[4] = { 2.2f, 2.2f, 2.2f, 2.2f };
            static bool s_CardSr[4] = { true, true, true, true };
            static bool s_CardRt[4] = { true, true, true, true };
            static bool s_CardVsync[4] = { false, false, false, false };
            const char* kSetTabs[4] = { "DISPLAY", "GRAPHICS", "AUDIO", "CONTROLS" };

            auto& dl = g_Context.GetDrawList();
            auto& font = g_Context.GetFont();
            const float pad = 14.0f;
            const float gap = 14.0f;
            const float fW = static_cast<float>(windowW);
            const float fH = static_cast<float>(windowH);
            const float cellW = (fW - pad * 2.0f - gap) * 0.5f;
            const float cellH = (fH - kTopBarH - pad * 2.0f - gap) * 0.5f;
            int32_t pendingThemeIdx = -1;
            for (int ci = 0; ci < 4; ++ci) {
                const int col = ci % 2;
                const int row = ci / 2;
                const float cx = pad + col * (cellW + gap);
                const float cy = kTopBarH + pad + row * (cellH + gap);
                const forge::ForgeTheme cTheme = kCards[ci].factory();
                forge::PushTheme(cTheme, &g_Context);
                g_Context.PushID(1000 + ci);

                // Card background matched to the preset being previewed.
                dl.AddRoundedRectWithBorder(
                    forge::ForgeVec2(cx, cy), forge::ForgeVec2(cx + cellW, cy + cellH), 10.0f,
                    cTheme.background.ToRGBA8(), 1.0f, cTheme.border.ToRGBA8());
                font.AppendTextToDrawList(&dl, kCards[ci].title, forge::ForgeVec2(cx + 16.0f, cy + 12.0f), 13.0f, cTheme.textPrimary.ToRGBA8());

                const bool isActive = (activeThemeIdx == kCards[ci].presetIdx);
                forge::ForgeButtonStyle useBs = forge::ForgeButtonStyle::FromTheme(cTheme);
                useBs.fontSize = 11.0f;
                if (isActive) {
                    useBs.normalBg = cTheme.accent;
                    useBs.hoveredBg = cTheme.accentHover;
                    useBs.activeBg = cTheme.accent;
                    useBs.borderColor = cTheme.accentHover;
                    const float lum = 0.2126f * cTheme.accent.r + 0.7152f * cTheme.accent.g + 0.0722f * cTheme.accent.b;
                    useBs.textColor = (lum > 0.55f) ? forge::ForgeColor(0.07f, 0.08f, 0.11f, 1.0f) : forge::ForgeColor(1.0f, 1.0f, 1.0f, 1.0f);
                }
                forge::PushContainerLayout(cx + cellW - 116.0f, cy + 8.0f, 100.0f, 4.0f, true);
                if (forge::Button(isActive ? "Active Theme" : "Use Theme", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(24.0f), useBs, &g_Context)) {
                    pendingThemeIdx = kCards[ci].presetIdx;
                }
                forge::PopContainerLayout();

                // Inner settings panel.
                const float px = cx + 18.0f;
                const float py = cy + 40.0f;
                const float pw = cellW - 36.0f;
                const float ph = cellH - 54.0f;
                dl.AddRoundedRectWithBorder(
                    forge::ForgeVec2(px, py), forge::ForgeVec2(px + pw, py + ph), 8.0f,
                    cTheme.panelBg.ToRGBA8(), 1.0f, cTheme.border.ToRGBA8());
                dl.AddRoundedRectEx(
                    forge::ForgeVec2(px + 1.0f, py + 1.0f), forge::ForgeVec2(px + pw - 1.0f, py + 24.0f), 7.0f,
                    forge::FORGE_CORNER_TOP, cTheme.panelHeader.ToRGBA8());
                dl.AddRect(
                    forge::ForgeVec2(px + 1.0f, py + 24.0f), forge::ForgeVec2(px + pw - 1.0f, py + 25.0f),
                    cTheme.border.ToRGBA8());
                font.AppendTextToDrawList(&dl, "SETTINGS  //  VIDEO & GRAPHICS", forge::ForgeVec2(px + 12.0f, py + 6.0f), 10.5f, cTheme.textPrimary.ToRGBA8());

                const float iw = pw - 24.0f;
                forge::PushContainerLayout(px + 12.0f, py + 28.0f, iw, 4.0f, false);
                forge::TabBar("ThemeCardTabs", kSetTabs, 4, &s_CardTab[ci], &g_Context);

                forge::ForgeSliderStyle sl = forge::ForgeSliderStyle::FromTheme(cTheme);
                sl.layout = forge::ForgeSliderLayout::LabelLeft;
                sl.thumbShape = forge::ForgeSliderThumbShape::Circle;
                sl.trackHeight = 5.0f;
                sl.thumbWidth = 10.0f;
                sl.thumbHeight = 10.0f;
                sl.height = 20.0f;
                sl.fontSize = 11.0f;
                forge::SliderFloat("Field of View", &s_CardFov[ci], 60.0f, 120.0f, forge::ForgeDimension::Px(iw), sl, &g_Context);
                forge::SliderFloat("Image Sharpening", &s_CardSharp[ci], 0.0f, 1.0f, forge::ForgeDimension::Px(iw), sl, &g_Context);
                forge::SliderFloat("Motion Blur", &s_CardBlur[ci], 0.0f, 1.0f, forge::ForgeDimension::Px(iw), sl, &g_Context);
                forge::SliderFloat("Display Gamma", &s_CardGamma[ci], 1.6f, 2.8f, forge::ForgeDimension::Px(iw), sl, &g_Context);

                forge::ForgeCheckboxStyle cbSt = forge::ForgeCheckboxStyle::FromTheme(cTheme);
                cbSt.fontSize = 11.0f;
                forge::BeginRow(22.0f, 14.0f, forge::ForgeAlignment::Center, &g_Context);
                forge::Checkbox("Super Resolution", &s_CardSr[ci], cbSt, &g_Context);
                forge::Checkbox("Ray-Traced GI", &s_CardRt[ci], cbSt, &g_Context);
                forge::Checkbox("VSync", &s_CardVsync[ci], cbSt, &g_Context);
                forge::EndRow(&g_Context);

                forge::ForgeButtonStyle btnSt = forge::ForgeButtonStyle::FromTheme(cTheme);
                btnSt.fontSize = 11.0f;
                forge::BeginRow(26.0f, 8.0f, forge::ForgeAlignment::Center, &g_Context);
                if (forge::Button("Reset Defaults", forge::ForgeDimension::Px(120.0f), forge::ForgeDimension::Px(24.0f), btnSt, &g_Context)) {
                    s_CardFov[ci] = 95.0f;
                    s_CardSharp[ci] = 0.65f;
                    s_CardBlur[ci] = 0.0f;
                    s_CardGamma[ci] = 2.2f;
                }
                forge::Button("Apply Changes", forge::ForgeDimension::Px(120.0f), forge::ForgeDimension::Px(24.0f), btnSt, &g_Context);
                forge::EndRow(&g_Context);
                forge::PopContainerLayout();

                g_Context.PopID();
                forge::PopTheme(&g_Context);
            }
            if (pendingThemeIdx >= 0) {
                applyThemePreset(pendingThemeIdx);
                themeAccent = g_Context.GetTheme().accent;
            }
        } else if (s_ActiveView == DemoView::Radial) {
            auto& dl = g_Context.GetDrawList();
            auto& font = g_Context.GetFont();
            const float fW = static_cast<float>(windowW);
            const float fH = static_cast<float>(windowH);
            const float cx = fW * 0.5f;
            const float cy = kTopBarH + (fH - kTopBarH) * 0.5f;
            const float maxR = std::min(fW, fH - kTopBarH) * 0.36f;
            const float outerR = std::clamp(maxR, 170.0f, 230.0f);
            const float innerR = outerR * 0.51f;
            constexpr float kTwoPi = 6.28318530717958647692f;
            constexpr float kHalfPi = 1.57079632679489661923f;
            constexpr int kSlices = 8;
            static const char* kItems[kSlices] = {
                "PRIMARY", "SIDEARM", "GRENADE", "MEDKIT",
                "SCANNER", "SHIELD",  "DRONE",   "MELEE"
            };
            static const char* kDetails[kSlices] = {
                "MK-IV RIFLE  |  30 / 120",
                "P-9 PISTOL  |  15 / 60",
                "FRAG GRENADE  |  3",
                "TRAUMA KIT  |  2",
                "PULSE SCAN  |  READY",
                "AEGIS CELL  |  64%",
                "RECON DRONE  |  1",
                "CARBON BLADE  |  EQUIPPED"
            };
            static const char* kKeys[kSlices] = { "1", "2", "3", "4", "5", "6", "7", "8" };

            // Hover updates active slice via clockwise angle from 12 o'clock.
            const auto& inp = g_Context.GetInput();
            const float dx = inp.mousePos.x - cx;
            const float dy = inp.mousePos.y - cy;
            const float dist = std::sqrt(dx * dx + dy * dy);
            const float step = kTwoPi / static_cast<float>(kSlices);
            if (dist >= innerR * 0.65f && dist <= outerR + 36.0f) {
                float a = std::atan2(dx, -dy);
                if (a < 0.0f) a += kTwoPi;
                const int hovered = static_cast<int>(std::fmod(a + step * 0.5f, kTwoPi) / step) % kSlices;
                s_RadialSelectedIdx = hovered;
            }

            const forge::ForgeColor panelCol(activeTheme.panelBg.r, activeTheme.panelBg.g, activeTheme.panelBg.b, 0.86f);
            const forge::ForgeColor rimCol(activeTheme.border.r, activeTheme.border.g, activeTheme.border.b, 0.90f);
            const forge::ForgeColor idleSlice(activeTheme.widgetBase.r, activeTheme.widgetBase.g, activeTheme.widgetBase.b, 0.72f);
            const forge::ForgeColor selSlice(activeTheme.accent.r, activeTheme.accent.g, activeTheme.accent.b, 0.28f);
            dl.AddCircle(forge::ForgeVec2(cx, cy), outerR + 18.0f, panelCol.ToRGBA8());
            dl.AddRadialGauge(forge::ForgeVec2(cx, cy), outerR + 18.0f, outerR + 16.0f, 1.0f, rimCol.ToRGBA8());

            const float gap = 0.045f;
            for (int i = 0; i < kSlices; ++i) {
                const float startA = -kHalfPi + static_cast<float>(i) * step - step * 0.5f + gap * 0.5f;
                const float frac = (step - gap) / kTwoPi;
                const bool selected = (i == s_RadialSelectedIdx);
                dl.AddRadialGauge(forge::ForgeVec2(cx, cy), outerR, innerR, frac,
                                  (selected ? selSlice : idleSlice).ToRGBA8(), startA, true, false);
                if (selected) {
                    dl.AddRadialGauge(forge::ForgeVec2(cx, cy), outerR, outerR - 3.5f, frac,
                                      activeTheme.accent.ToRGBA8(), startA, true, false);
                }
                const float midA = startA + (step - gap) * 0.5f;
                const float lr = (outerR + innerR) * 0.5f;
                const float lx = cx + std::cos(midA) * lr;
                const float ly = cy + std::sin(midA) * lr;
                const forge::ForgeVec2 sz = font.MeasureText(kItems[i], 12.0f);
                font.AppendTextToDrawList(&dl, kItems[i], forge::ForgeVec2(lx - sz.x * 0.5f, ly - 10.0f), 12.0f,
                                          (selected ? activeTheme.textPrimary : activeTheme.textMuted).ToRGBA8());
                const forge::ForgeVec2 ksz = font.MeasureText(kKeys[i], 10.5f);
                font.AppendTextToDrawList(&dl, kKeys[i], forge::ForgeVec2(lx - ksz.x * 0.5f, ly + 6.0f), 10.5f,
                                          activeTheme.textMuted.ToRGBA8());
            }

            dl.AddCircle(forge::ForgeVec2(cx, cy), innerR - 10.0f, activeTheme.panelHeader.ToRGBA8());
            dl.AddRadialGauge(forge::ForgeVec2(cx, cy), innerR - 10.0f, innerR - 12.0f, 1.0f, rimCol.ToRGBA8());
            const char* curTitle = kItems[s_RadialSelectedIdx];
            const char* curSub = kDetails[s_RadialSelectedIdx];
            const forge::ForgeVec2 titleSz = font.MeasureText(curTitle, 16.0f);
            const forge::ForgeVec2 subSz = font.MeasureText(curSub, 11.0f);
            font.AppendTextToDrawList(&dl, curTitle, forge::ForgeVec2(cx - titleSz.x * 0.5f, cy - 16.0f), 16.0f, activeTheme.textPrimary.ToRGBA8());
            font.AppendTextToDrawList(&dl, curSub, forge::ForgeVec2(cx - subSz.x * 0.5f, cy + 8.0f), 11.0f, activeTheme.textMuted.ToRGBA8());

            const char* hint = "Move cursor or press keys 1-8 to select slice";
            const forge::ForgeVec2 hSz = font.MeasureText(hint, 11.0f);
            font.AppendTextToDrawList(&dl, hint, forge::ForgeVec2(cx - hSz.x * 0.5f, cy + outerR + 34.0f), 11.0f, activeTheme.textMuted.ToRGBA8());
        } else if (s_ActiveView == DemoView::HUD) {
            for (int i = 0; i < 3; ++i) {
                if (s_HudCooldownTimer[i] > 0.0f) {
                    s_HudCooldownTimer[i] = std::max(0.0f, s_HudCooldownTimer[i] - 0.004f);
                }
            }
            auto& dl = g_Context.GetDrawList();
            auto& font = g_Context.GetFont();
            const float fW = static_cast<float>(windowW);
            const float fH = static_cast<float>(windowH);
            const uint32_t glassBg = forge::ForgeColor(activeTheme.panelBg.r, activeTheme.panelBg.g, activeTheme.panelBg.b, 0.80f).ToRGBA8();
            const uint32_t rimTop  = forge::ForgeColor(activeTheme.border.r, activeTheme.border.g, activeTheme.border.b, 0.90f).ToRGBA8();
            const uint32_t rimBot  = forge::ForgeColor(activeTheme.border.r, activeTheme.border.g, activeTheme.border.b, 0.35f).ToRGBA8();
            const uint32_t txtHi   = activeTheme.textPrimary.ToRGBA8();
            const uint32_t txtMut  = activeTheme.textMuted.ToRGBA8();

            const float compW = 460.0f, compH = 38.0f;
            const float compX = (fW - compW) * 0.5f, compY = kTopBarH + 20.0f;
            dl.AddRoundedRectWithBorderGradient({compX, compY}, {compX + compW, compY + compH}, 8.0f, glassBg, glassBg, 1.0f, rimTop, rimBot);
            for (int i = 0; i <= 16; ++i) {
                const float tx = compX + 24.0f + i * ((compW - 48.0f) / 16.0f);
                const float thk = (i % 4 == 0) ? 10.0f : 5.0f;
                const uint32_t tickCol = (i % 4 == 0) ? txtHi : txtMut;
                dl.AddRect({tx, compY + compH - thk - 4.0f}, {tx + 1.0f, compY + compH - 4.0f}, tickCol);
            }
            const char* dirs[5] = { "NW", "N", "045", "NE", "E" };
            for (int i = 0; i < 5; ++i) {
                const float dx = compX + 36.0f + i * 94.0f;
                font.AppendTextToDrawList(&dl, dirs[i], {dx - 8.0f, compY + 9.0f}, 11.5f, i == 2 ? txtHi : txtMut);
            }

            const float objY = kTopBarH + 20.0f;
            dl.AddRoundedRectWithBorderGradient({24.0f, objY}, {284.0f, objY + 84.0f}, 10.0f, glassBg, glassBg, 1.0f, rimTop, rimBot);
            font.AppendTextToDrawList(&dl, "OBJECTIVE  //  SECTOR 04", {38.0f, objY + 14.0f}, 11.0f, txtMut);
            font.AppendTextToDrawList(&dl, "Disable Relay Array", {38.0f, objY + 34.0f}, 14.0f, txtHi);
            font.AppendTextToDrawList(&dl, "142 m   |   2 / 3 Nodes", {38.0f, objY + 56.0f}, 11.5f, activeTheme.success.ToRGBA8());

            const float mmS = 148.0f;
            const float mmX = fW - mmS - 24.0f, mmY = kTopBarH + 20.0f;
            dl.AddRoundedRectWithBorderGradient({mmX, mmY}, {mmX + mmS, mmY + mmS}, 10.0f, glassBg, glassBg, 1.0f, rimTop, rimBot);
            const uint32_t gridCol = forge::ForgeColor(activeTheme.textMuted.r, activeTheme.textMuted.g, activeTheme.textMuted.b, 0.14f).ToRGBA8();
            for (int i = 1; i < 4; ++i) {
                const float gx = mmX + i * (mmS / 4.0f), gy = mmY + i * (mmS / 4.0f);
                dl.AddRect({gx, mmY + 8.0f}, {gx + 1.0f, mmY + mmS - 8.0f}, gridCol);
                dl.AddRect({mmX + 8.0f, gy}, {mmX + mmS - 8.0f, gy + 1.0f}, gridCol);
            }
            dl.AddCircle({mmX + mmS * 0.5f, mmY + mmS * 0.5f}, 4.5f, txtHi);
            const float stF = static_cast<float>(simTime);
            const float blipX = mmX + mmS * (0.5f + 0.24f * std::cos(stF * 0.5f));
            const float blipY = mmY + mmS * (0.5f + 0.24f * std::sin(stF * 0.5f));
            dl.AddCircle({blipX, blipY}, 4.0f, activeTheme.success.ToRGBA8());

            const float vitX = 24.0f, vitY = fH - 128.0f;
            dl.AddRoundedRectWithBorderGradient({vitX, vitY}, {vitX + 320.0f, vitY + 104.0f}, 10.0f, glassBg, glassBg, 1.0f, rimTop, rimBot);
            auto drawBar = [&](float y, const char* lbl, const char* valTxt, float frac, uint32_t fill) {
                font.AppendTextToDrawList(&dl, lbl, {vitX + 14.0f, y}, 10.5f, txtMut);
                const float bx = vitX + 58.0f, bw = 200.0f, bh = 10.0f;
                dl.AddRoundedRect({bx, y + 1.0f}, {bx + bw, y + 1.0f + bh}, 5.0f, activeTheme.widgetBase.ToRGBA8());
                dl.AddRoundedRect({bx, y + 1.0f}, {bx + bw * frac, y + 1.0f + bh}, 5.0f, fill);
                font.AppendTextToDrawList(&dl, valTxt, {bx + bw + 12.0f, y}, 10.5f, txtHi);
            };
            drawBar(vitY + 19.0f, "HP",  "86", 0.86f, forge::ForgeColor::FromHex(0x22C55EFF).ToRGBA8());
            drawBar(vitY + 47.0f, "SHD", "64", 0.64f, forge::ForgeColor::FromHex(0x38BDF8FF).ToRGBA8());
            drawBar(vitY + 75.0f, "STM", "92", 0.92f, activeTheme.textPrimary.ToRGBA8());

            const float retX = fW * 0.5f, retY = kTopBarH + (fH - kTopBarH) * 0.5f;
            dl.AddCircle({retX, retY}, 2.0f, txtHi);
            dl.AddRect({retX - 12.0f, retY - 0.5f}, {retX - 5.0f, retY + 0.5f}, txtMut);
            dl.AddRect({retX + 5.0f,  retY - 0.5f}, {retX + 12.0f, retY + 0.5f}, txtMut);
            dl.AddRect({retX - 0.5f,  retY - 12.0f}, {retX + 0.5f, retY - 5.0f}, txtMut);
            dl.AddRect({retX - 0.5f,  retY + 5.0f},  {retX + 0.5f, retY + 12.0f}, txtMut);

            const float brW = 290.0f, brH = 98.0f;
            const float brX = fW - brW - 24.0f, brY = fH - brH - 24.0f;
            dl.AddRoundedRectWithBorderGradient({brX, brY}, {brX + brW, brY + brH}, 10.0f, glassBg, glassBg, 1.0f, rimTop, rimBot);
            const char* cdKeys[3] = { "Q", "E", "R" };
            for (int i = 0; i < 3; ++i) {
                const float gcx = brX + 38.0f + i * 54.0f;
                const float gcy = brY + 49.0f;
                const float readyFrac = 1.0f - s_HudCooldownTimer[i];
                dl.AddRadialGauge({gcx, gcy}, 21.0f, 16.0f, 1.0f, activeTheme.widgetBase.ToRGBA8());
                dl.AddRadialGauge({gcx, gcy}, 21.0f, 16.0f, readyFrac,
                                  (readyFrac >= 0.99f ? activeTheme.accent : activeTheme.accentHover).ToRGBA8());
                const forge::ForgeVec2 ksz = font.MeasureText(cdKeys[i], 11.5f);
                font.AppendTextToDrawList(&dl, cdKeys[i], {gcx - ksz.x * 0.5f, gcy - 6.0f}, 11.5f, txtHi);
            }
            font.AppendTextToDrawList(&dl, "30", {brX + 200.0f, brY + 26.0f}, 26.0f, txtHi);
            font.AppendTextToDrawList(&dl, "/ 120", {brX + 240.0f, brY + 40.0f}, 12.0f, txtMut);
            font.AppendTextToDrawList(&dl, "AUTO  |  5.56", {brX + 200.0f, brY + 64.0f}, 10.0f, txtMut);

            const char* hint = "Press Q, E, or R to trigger ability cooldown rings";
            const forge::ForgeVec2 hSz = font.MeasureText(hint, 11.0f);
            font.AppendTextToDrawList(&dl, hint, {fW * 0.5f - hSz.x * 0.5f, fH - 36.0f}, 11.0f, txtMut);
        } else if (s_ActiveView == DemoView::Settings) {
            static int32_t s_FullSetTab = 1;
            static float s_FullFov = 95.0f;
            static float s_FullSharp = 0.65f;
            static float s_FullBlur = 0.0f;
            static float s_FullGamma = 2.2f;
            static bool s_FullSr = true;
            static bool s_FullRt = true;
            static bool s_FullVsync = false;
            static float s_AppliedFlash = 0.0f;
            if (s_AppliedFlash > 0.0f) s_AppliedFlash = std::max(0.0f, s_AppliedFlash - 0.016f);

            const float fW = static_cast<float>(windowW);
            const float fH = static_cast<float>(windowH);
            const float pw = std::min(760.0f, fW - 48.0f);
            const float ph = std::min(460.0f, fH - kTopBarH - 48.0f);
            const float px = (fW - pw) * 0.5f;
            const float py = kTopBarH + (fH - kTopBarH - ph) * 0.5f;

            auto& dl = g_Context.GetDrawList();
            auto& font = g_Context.GetFont();
            dl.AddRoundedRectWithBorder(
                forge::ForgeVec2(px, py), forge::ForgeVec2(px + pw, py + ph), 10.0f,
                activeTheme.panelBg.ToRGBA8(), 1.0f, activeTheme.border.ToRGBA8());
            dl.AddRoundedRectEx(
                forge::ForgeVec2(px + 1.0f, py + 1.0f), forge::ForgeVec2(px + pw - 1.0f, py + 34.0f), 9.0f,
                forge::FORGE_CORNER_TOP, activeTheme.panelHeader.ToRGBA8());
            dl.AddRect(
                forge::ForgeVec2(px + 1.0f, py + 34.0f), forge::ForgeVec2(px + pw - 1.0f, py + 35.0f),
                activeTheme.border.ToRGBA8());
            font.AppendTextToDrawList(&dl, "SETTINGS  //  VIDEO & GRAPHICS", forge::ForgeVec2(px + 18.0f, py + 10.0f), 13.0f, activeTheme.textPrimary.ToRGBA8());

            const float iw = pw - 40.0f;
            forge::PushContainerLayout(px + 20.0f, py + 48.0f, iw, 10.0f, false);
            const char* kSetTabs[4] = { "DISPLAY", "GRAPHICS", "AUDIO", "CONTROLS" };
            forge::TabBar("FullSetTabs", kSetTabs, 4, &s_FullSetTab, &g_Context);

            forge::ForgeSliderStyle sl = forge::ForgeSliderStyle::FromTheme(activeTheme);
            sl.layout = forge::ForgeSliderLayout::LabelLeft;
            sl.thumbShape = forge::ForgeSliderThumbShape::Circle;
            sl.trackHeight = 6.0f;
            sl.thumbWidth = 12.0f;
            sl.thumbHeight = 12.0f;
            sl.height = 30.0f;
            forge::SliderFloat("Field of View", &s_FullFov, 60.0f, 120.0f, forge::ForgeDimension::Px(iw), sl, &g_Context);
            forge::SliderFloat("Image Sharpening", &s_FullSharp, 0.0f, 1.0f, forge::ForgeDimension::Px(iw), sl, &g_Context);
            forge::SliderFloat("Motion Blur", &s_FullBlur, 0.0f, 1.0f, forge::ForgeDimension::Px(iw), sl, &g_Context);
            forge::SliderFloat("Display Gamma", &s_FullGamma, 1.6f, 2.8f, forge::ForgeDimension::Px(iw), sl, &g_Context);

            forge::Checkbox("Super Resolution (Quality)", &s_FullSr, {}, &g_Context);
            forge::Checkbox("Ray-Traced Global Illumination", &s_FullRt, {}, &g_Context);
            forge::Checkbox("Vertical Sync (VSync)", &s_FullVsync, {}, &g_Context);

            forge::BeginRow(38.0f, 10.0f, forge::ForgeAlignment::Center, &g_Context);
            if (forge::Button("Reset Defaults", forge::ForgeDimension::Px(150.0f), forge::ForgeDimension::Px(32.0f), {}, &g_Context)) {
                s_FullFov = 95.0f;
                s_FullSharp = 0.65f;
                s_FullBlur = 0.0f;
                s_FullGamma = 2.2f;
                s_FullSr = true;
                s_FullRt = true;
                s_FullVsync = false;
            }
            if (forge::Button("Apply Changes", forge::ForgeDimension::Px(150.0f), forge::ForgeDimension::Px(32.0f), {}, &g_Context)) {
                s_AppliedFlash = 2.0f;
            }
            if (s_AppliedFlash > 0.0f) {
                forge::Label("Applied", 12.0f, activeTheme.success);
            }
            forge::EndRow(&g_Context);
            forge::PopContainerLayout();
        }
        forge::DrawLayoutDebugOverlay(s_ShowLayoutDebug && (s_ActiveView == DemoView::Studio || s_ActiveView == DemoView::Widgets), &g_Context);
        g_ViewportBackend.SetViewportCursor(forge::FORGE_MAIN_VIEWPORT_ID, g_Context.GetMouseCursor());

        auto tLayoutStart = std::chrono::high_resolution_clock::now();
        g_Context.EndFrame();
        auto tLayoutEnd = std::chrono::high_resolution_clock::now();
        layoutUs = std::chrono::duration<double, std::micro>(tLayoutEnd - tLayoutStart).count();

        g_Backend.RenderDrawList(&g_Context.GetDrawList());
        g_Backend.EndFrame();

        if (autoScreenshot && frameCount >= 10) {
            s_RequestScreenshot = true;
        }

        if (s_RequestScreenshot) {
            s_RequestScreenshot = false;
            SaveScreenshotTGA("forge_showcase.tga", fbW, fbH);
            SaveScreenshotBMP(screenshotBmpPath, fbW, fbH);
            if (autoScreenshot) {
                break;
            }
        }

        glfwSwapBuffers(window);

        if (s_ActiveView == DemoView::Studio) {
            g_Coordinator.RenderSecondaryViewports();
        }
        forge::SetCurrentContext(&g_Context);
    }

    g_Coordinator.Shutdown();
    g_ViewportBackend.Shutdown();
    backdrop.Shutdown();
    g_Backend.Shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
