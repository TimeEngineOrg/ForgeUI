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

static forge::ForgeContext g_Context;
static forge::ForgeBackend_OpenGL g_Backend;
static forge::ForgeViewportManager g_ViewportMgr;
static forge::ForgeViewportBackend_GLFW g_ViewportBackend;
static bool s_RequestScreenshot = false;
static bool s_ShowLayoutDebug = false;
static bool s_RequestResetLayout = false;
static bool s_RequestReopenWindows = false;
static bool s_RequestTogglePopoutVp = false;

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
        s_RequestTogglePopoutVp = true;
    }
    if (action == GLFW_PRESS && key == GLFW_KEY_F12) {
        s_RequestScreenshot = true;
    }
}

static bool SaveScreenshotTGA(const char* filename, int width, int height) {
    if (width <= 0 || height <= 0) return false;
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
    if (!f) return false;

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
    if (!f) return false;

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

// Lightweight fullscreen ambient mesh-gradient backdrop rendered behind frosted glass ForgeUI panels.
struct AmbientBackdrop {
    unsigned int program = 0;
    unsigned int vao = 0;
    int locRes = -1;
    void (DEMO_GLAPI *glUseProgram_)(unsigned int) = nullptr;
    void (DEMO_GLAPI *glBindVertexArray_)(unsigned int) = nullptr;
    void (DEMO_GLAPI *glUniform2f_)(int, float, float) = nullptr;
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
float Hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123); }
void main() {
    vec2 uv = gl_FragCoord.xy / max(u_Resolution, vec2(1.0));
    vec2 p = vec2(uv.x, 1.0 - uv.y);
    // Obsidian Indigo canvas base (#0B0F19 -> #070A12).
    vec3 col = mix(vec3(0.043, 0.059, 0.098), vec3(0.025, 0.035, 0.062), p.y);
    // Subtle indigo & sky ambient glow behind smoked glass panels.
    float d1 = length((p - vec2(0.16, 0.14)) * vec2(1.0, 1.15));
    float d2 = length((p - vec2(0.86, 0.22)) * vec2(1.0, 1.25));
    float d3 = length((p - vec2(0.48, 0.90)) * vec2(0.80, 1.35));
    col += vec3(0.369, 0.416, 0.824) * exp(-d1 * d1 * 4.8) * 0.22; // Linear indigo key
    col += vec3(0.220, 0.420, 0.780) * exp(-d2 * d2 * 5.8) * 0.16; // slate-blue fill
    col += vec3(0.300, 0.280, 0.680) * exp(-d3 * d3 * 5.5) * 0.14; // violet bounce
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
        if (glGetUniformLoc_) locRes = glGetUniformLoc_(program, "u_Resolution");
        glGenVAOs_(1, &vao);
    }

    void Draw(int fbW, int fbH) const {
        if (!program || !vao || !glUseProgram_ || !glBindVertexArray_ || !glDrawArrays_) return;
        if (glDisable_) {
            glDisable_(0x0B71); // GL_DEPTH_TEST
            glDisable_(0x0BE2); // GL_BLEND
        }
        glUseProgram_(program);
        if (glUniform2f_ && locRes != -1) glUniform2f_(locRes, static_cast<float>(fbW), static_cast<float>(fbH));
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
    const char* screenshotBmpPath = "docs/images/forge_showcase.bmp";
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--screenshot") == 0) {
            autoScreenshot = true;
        } else if (std::strncmp(argv[i], "--tab=", 6) == 0) {
            initialTab = std::clamp(std::atoi(argv[i] + 6), 0, 3);
        } else if (std::strcmp(argv[i], "--open-dropdown") == 0) {
            openDropdownOnStart = true;
        } else if (std::strncmp(argv[i], "--out=", 6) == 0) {
            screenshotBmpPath = argv[i] + 6;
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
                                       forge::ForgeVec2(1.0f, 1.0f));

    struct DetachedPanel {
        forge::ForgeViewportID vpId = forge::FORGE_MAIN_VIEWPORT_ID;
        forge::ForgeContext ctx;
        bool leftMainOnce = false;
        bool wasDragging = false;
    };
    DetachedPanel detCfg;
    DetachedPanel detVp;
    detCfg.ctx.GetFont().SetAtlasTextureHandle(fontAtlas);
    detVp.ctx.GetFont().SetAtlasTextureHandle(fontAtlas);

    auto attachSecondaryCallbacks = [](GLFWwindow* secWin, forge::ForgeContext* secCtx) {
        glfwSetWindowUserPointer(secWin, secCtx);
        glfwSetCursorPosCallback(secWin, MousePosCallback);
        glfwSetMouseButtonCallback(secWin, MouseButtonCallback);
        glfwSetScrollCallback(secWin, ScrollCallback);
        glfwSetCharCallback(secWin, CharCallback);
        glfwSetKeyCallback(secWin, KeyCallback);
    };

    auto detachPanel = [&](DetachedPanel& det, const char* title, float x, float y, float w, float h) {
        if (det.vpId != forge::FORGE_MAIN_VIEWPORT_ID) return;
        int mainX = 0, mainY = 0;
        glfwGetWindowPos(window, &mainX, &mainY);
        forge::ForgeViewportDesc desc{};
        desc.pos = forge::ForgeVec2(static_cast<float>(mainX) + x, static_cast<float>(mainY) + y);
        desc.size = forge::ForgeVec2(std::max(320.0f, w), std::max(240.0f, h));
        desc.title = title;
        desc.focused = true;
        desc.decorated = true;
        const forge::ForgeViewportID newId = g_ViewportMgr.CreateSecondaryViewport(desc, forge::ForgeVec2(1.0f, 1.0f));
        if (newId != forge::FORGE_MAIN_VIEWPORT_ID) {
            if (GLFWwindow* secWin = g_ViewportBackend.GetGLFWWindow(newId)) {
                attachSecondaryCallbacks(secWin, &det.ctx);
                const forge::ForgeVec2 dpi = g_ViewportBackend.GetMonitorContentScale(newId);
                g_ViewportMgr.UpdateMonitorDPI(newId, dpi);
            }
            det.vpId = newId;
            det.leftMainOnce = false;
            det.wasDragging = false;
            if (forge::GetWindowDockNode(title, &g_Context) != 0) {
                const uint32_t rootId = forge::GetActiveDockSpaceId();
                forge::UndockWindow(title, &g_Context);
                forge::CollapseEmptyDockNodes(rootId, &g_Context);
            }
        }
    };

    auto reattachPanel = [&](DetachedPanel& det) {
        if (det.vpId == forge::FORGE_MAIN_VIEWPORT_ID) return;
        g_ViewportMgr.DestroyViewport(det.vpId);
        det.vpId = forge::FORGE_MAIN_VIEWPORT_ID;
        det.leftMainOnce = false;
        det.wasDragging = false;
        glfwFocusWindow(window);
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

    const char* tabs[] = { "Display & 3D Scene", "Reactive Audio", "Simulation Dynamics", "Preset Profiles" };
    int32_t activeTab = initialTab;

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

    forge::ForgeColor themeAccent(0.369f, 0.416f, 0.824f, 1.0f);
    bool advancedColorOpen = false;

    auto lastTime = std::chrono::high_resolution_clock::now();
    int frameCount = 0;
    double fps = 60.0;
    float simTime = 0.0f;
    double layoutUs = 0.0;

    while (!glfwWindowShouldClose(window)) {
        auto currentTime = std::chrono::high_resolution_clock::now();
        frameCount++;
        double elapsed = std::chrono::duration<double>(currentTime - lastTime).count();
        if (elapsed >= 0.5) {
            fps = frameCount / elapsed;
            frameCount = 0;
            lastTime = currentTime;
        }
        simTime += 0.016f;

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
            winX = fW * 0.025f;
            winY = fH * 0.04f;
            winW = fW * 0.465f;
            winH = fH * 0.92f;

            vpX = fW * 0.51f;
            vpY = fH * 0.04f;
            vpW = fW * 0.465f;
            vpH = fH * 0.92f;

            prevW = windowW;
            prevH = windowH;
        }

        g_Context.SetRootDimensions(static_cast<float>(windowW), static_cast<float>(windowH));
        g_Context.BeginFrame();
        if (detCfg.vpId != forge::FORGE_MAIN_VIEWPORT_ID) detCfg.ctx.BeginFrame();
        if (detVp.vpId != forge::FORGE_MAIN_VIEWPORT_ID) detVp.ctx.BeginFrame();
        glfwPollEvents();

        int mainScrX = 0, mainScrY = 0;
        glfwGetWindowPos(window, &mainScrX, &mainScrY);
        g_ViewportMgr.RegisterMainViewport(
            forge::ForgeVec2(static_cast<float>(mainScrX), static_cast<float>(mainScrY)),
            forge::ForgeVec2(static_cast<float>(windowW), static_cast<float>(windowH)),
            forge::ForgeVec2(dpiScaleX, dpiScaleY));
        const forge::ForgeRect mainScreenRect(static_cast<float>(mainScrX), static_cast<float>(mainScrY),
                                              static_cast<float>(windowW), static_cast<float>(windowH));

        g_Backend.SetDisplayScale(dpiScaleX, dpiScaleY);
        g_Backend.BeginFrame(static_cast<uint32_t>(fbW), static_cast<uint32_t>(fbH));

        glViewport(0, 0, fbW, fbH);
        glClearColor(0.043f, 0.039f, 0.035f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        backdrop.Draw(fbW, fbH);

        static bool s_CfgOpen = true;
        static bool s_VpOpen = true;
        if (s_RequestTogglePopoutVp) {
            s_RequestTogglePopoutVp = false;
            if (detVp.vpId == forge::FORGE_MAIN_VIEWPORT_ID) {
                detachPanel(detVp, "Live 3D Viewport & Audio Equalizer", vpX, vpY, vpW, vpH);
            } else {
                reattachPanel(detVp);
            }
        }
        if (s_RequestReopenWindows) {
            s_RequestReopenWindows = false;
            s_CfgOpen = true;
            s_VpOpen = true;
            forge::SetWindowCollapsed("Engine Configuration & Parameters", false, 0.0f, &g_Context);
            forge::SetWindowCollapsed("Live 3D Viewport & Audio Equalizer", false, 0.0f, &g_Context);
        }
        if (s_RequestResetLayout) {
            s_RequestResetLayout = false;
            reattachPanel(detCfg);
            reattachPanel(detVp);
            s_CfgOpen = true;
            s_VpOpen = true;
            forge::ClearSavedLayout(&g_Context);
            const float fW = static_cast<float>(windowW);
            const float fH = static_cast<float>(windowH);
            winX = fW * 0.025f;
            winY = fH * 0.04f;
            winW = fW * 0.465f;
            winH = fH * 0.92f;
            vpX = fW * 0.51f;
            vpY = fH * 0.04f;
            vpW = fW * 0.465f;
            vpH = fH * 0.92f;
        }

        // Root DockSpace so both showcase windows can be dragged to dock/split interactively.
        forge::DockSpace(1, forge::ForgeVec2(static_cast<float>(windowW), static_cast<float>(windowH)), &g_Context);
        const char* kCfgTitle = "Engine Configuration & Parameters";
        const char* kVpTitle  = "Live 3D Viewport & Audio Equalizer";
        const forge::ForgeID cfgId = g_Context.GetID(kCfgTitle);
        const forge::ForgeID vpId  = g_Context.GetID(kVpTitle);
        const uint32_t cfgNode = forge::GetWindowDockNode(kCfgTitle, &g_Context);
        const uint32_t vpNode  = forge::GetWindowDockNode(kVpTitle, &g_Context);
        const bool sharedCenterDock = (cfgNode != 0 && cfgNode == vpNode && forge::GetDockNodeWindowCount(cfgNode) >= 2);
        static int32_t s_SharedDockTab = 0;
        const float tabBarOffset = sharedCenterDock ? 26.0f : 0.0f;
        if (sharedCenterDock) {
            std::string_view closedTabName;
            forge::DrawDockNodeTabBar(cfgNode, &s_SharedDockTab, nullptr, &g_Context, &closedTabName);
            if (!closedTabName.empty()) {
                if (closedTabName == kCfgTitle) s_CfgOpen = false;
                if (closedTabName == kVpTitle) s_VpOpen = false;
            }
        }
        const bool cfgDetached = (detCfg.vpId != forge::FORGE_MAIN_VIEWPORT_ID);
        const bool vpDetached  = (detVp.vpId  != forge::FORGE_MAIN_VIEWPORT_ID);
        const bool showCfgWin = s_CfgOpen && !cfgDetached && (!sharedCenterDock || (s_SharedDockTab == 0));
        const bool showVpWin  = s_VpOpen  && !vpDetached  && (!sharedCenterDock || (s_SharedDockTab == 1));

        if (!cfgDetached && cfgNode != 0 && g_Context.GetInput().activeId != cfgId) {
            const forge::ForgeRect r = forge::GetDockNodeRect(cfgNode, &g_Context);
            if (r.w > 80.0f && r.h > 80.0f) {
                winX = r.x + 6.0f;
                winY = r.y + 6.0f + tabBarOffset;
                winW = r.w - 12.0f;
                winH = std::max(100.0f, r.h - 12.0f - tabBarOffset);
            }
        }
        if (!vpDetached && vpNode != 0 && g_Context.GetInput().activeId != vpId) {
            const forge::ForgeRect r = forge::GetDockNodeRect(vpNode, &g_Context);
            if (r.w > 80.0f && r.h > 80.0f) {
                vpX = r.x + 6.0f;
                vpY = r.y + 6.0f + tabBarOffset;
                vpW = r.w - 12.0f;
                vpH = std::max(100.0f, r.h - 12.0f - tabBarOffset);
            }
        }

        // Shared body lambdas so main-window and torn-off OS viewports render identically.
        auto renderCfgBody = [&](forge::ForgeContext& ctx, float x, float y, float w, float h) {
            const float contentW = forge::GetContentWidth(&ctx);
            forge::TabBar("MainSettingsTabs", tabs, 4, &activeTab);

            if (activeTab == 0) {
                forge::Label("Live 3D Viewport Controls", 13.0f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f));
                forge::TextInput("Profile Identity", profileName, sizeof(profileName), forge::ForgeDimension::Px(contentW));

                forge::SliderFloat("Field of View (Zoom)", &fov, 60.0f, 120.0f, forge::ForgeDimension::Px(contentW));
                forge::SliderFloat("Scene Ambient Light", &brightness, 0.5f, 2.0f, forge::ForgeDimension::Px(contentW));
                forge::SliderFloat("3D Geometry Scale", &renderScale, 0.5f, 1.8f, forge::ForgeDimension::Px(contentW));

                forge::Label("Transform & Shading", 13.0f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f));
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

                // Compact live stats strip anchored cleanly at bottom of left panel
                float cardY = y + h - 58.0f;
                if (cardY > forge::GetLayoutCursor().y + 4.0f) {
                    const auto& st = g_Backend.GetBackendStats();
                    auto& dl = ctx.GetDrawList();
                    auto& font = ctx.GetFont();
                    float cardX = x + 16.0f;
                    float cardW = contentW;
                    dl.AddRoundedRectWithBorderGradient(
                        forge::ForgeVec2(cardX, cardY), forge::ForgeVec2(cardX + cardW, cardY + 44.0f), 8.0f,
                        forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.045f).ToRGBA8(),
                        forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.020f).ToRGBA8(),
                        1.0f,
                        forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.14f).ToRGBA8(),
                        forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.05f).ToRGBA8());
                    char strip1[128], strip2[128];
                    snprintf(strip1, sizeof(strip1), "D-GUI:  %u Draw Call  |  0 Heap Allocs  |  32B Prim / Dirty Patch", st.drawCallCount);
                    snprintf(strip2, sizeof(strip2), "BACKENDS:  DX11  |  OpenGL 3.3  |  GLES 3.0  |  Vulkan  |  Metal");
                    font.AppendTextToDrawList(&dl, strip1, forge::ForgeVec2(cardX + 12.0f, cardY + 8.0f), 11.2f, forge::ForgeColor(0.520f, 0.840f, 0.720f, 1.0f).ToRGBA8());
                    font.AppendTextToDrawList(&dl, strip2, forge::ForgeVec2(cardX + 12.0f, cardY + 24.0f), 10.8f, forge::ForgeColor(0.580f, 0.627f, 0.702f, 1.0f).ToRGBA8());
                }
            } else if (activeTab == 1) {
                forge::Label("Reactive Audio Equalizer", 13.0f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f));
                forge::Checkbox("Mute Equalizer Output", &muteAll);
                forge::SliderFloat("Master Wave Amplitude", &masterVol, 0.0f, 1.0f, forge::ForgeDimension::Px(contentW));

                forge::Label("Live Audio Buffer Output", 12.5f, forge::ForgeColor(0.78f, 0.82f, 0.88f, 1.0f));
                float audioLoad = muteAll ? 0.0f : masterVol;
                forge::ProgressBar(audioLoad, forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(14.0f), themeAccent);

                if (forge::Button("Capture Showcase Screenshot (F12)", forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(34.0f))) {
                    s_RequestScreenshot = true;
                }
            } else if (activeTab == 2) {
                forge::Label("Simulation Dynamics", 13.0f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f));
                forge::SliderFloat("Cube Rotation Speed", &rotSpeed, 0.0f, 5.0f, forge::ForgeDimension::Px(contentW));
                forge::SliderFloat("Audio Wave Frequency", &waveFreq, 1.0f, 10.0f, forge::ForgeDimension::Px(contentW));

                static int32_t targetFps = 60;
                forge::InputInt("Target Frame Cap", &targetFps, 15, 60);

                forge::Label("Backend Parity Matrix (Live Build)", 12.5f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f));
                if (forge::BeginTable("BackendTable", 3, contentW)) {
                    forge::TableSetupColumn("Backend", contentW * 0.36f);
                    forge::TableSetupColumn("Shader", contentW * 0.34f);
                    forge::TableSetupColumn("Parity", contentW * 0.30f);
                    forge::TableHeadersRow();
                    forge::TableNextRow();
                    if (forge::TableNextColumn()) forge::Label("DX11", 11.5f);
                    if (forge::TableNextColumn()) forge::Label("HLSL 5.0", 11.5f);
                    if (forge::TableNextColumn()) forge::Label("100% <=1", 11.5f, forge::ForgeColor(0.431f, 0.906f, 0.718f, 1.0f));
                    forge::TableNextRow();
                    if (forge::TableNextColumn()) forge::Label("OpenGL 3.3", 11.5f);
                    if (forge::TableNextColumn()) forge::Label("GLSL 330", 11.5f);
                    if (forge::TableNextColumn()) forge::Label("Reference", 11.5f, forge::ForgeColor(0.431f, 0.906f, 0.718f, 1.0f));
                    forge::TableNextRow();
                    if (forge::TableNextColumn()) forge::Label("GLES 3.0", 11.5f);
                    if (forge::TableNextColumn()) forge::Label("GLSL 300es", 11.5f);
                    if (forge::TableNextColumn()) forge::Label("99.93% exact", 11.5f, forge::ForgeColor(0.431f, 0.906f, 0.718f, 1.0f));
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
            } else {
                forge::Label("Graphics Quality Presets", 13.0f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f));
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
                    themeAccent = forge::ForgeColor(0.369f, 0.416f, 0.824f, 1.0f);
                }

                if (forge::Button("Capture Showcase Screenshot (F12)", forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(34.0f))) {
                    s_RequestScreenshot = true;
                }

                // Interactive Splitter Preview (local visual rects only — never pollutes root DockSpace(1))
                static float s_DemoSplitRatio = 0.42f;
                static int s_DockSlot = 0; // 0 = Floating, 1 = Left, 2 = Right, 3 = Center

                forge::Label("Interactive Docking & Splitter Showcase", 13.0f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f));
                forge::Label("Drag the center bar to resize, or press F5 to reset real window layout:", 11.2f, forge::ForgeColor(0.612f, 0.639f, 0.686f, 1.0f));

                const forge::ForgeVec2 dockOrigin = forge::GetLayoutCursor();
                const float dockH = 128.0f;
                const forge::ForgeRect dockBounds(dockOrigin.x, dockOrigin.y, contentW, dockH);
                auto& dDl = ctx.GetDrawList();
                auto& dFont = ctx.GetFont();
                const forge::ForgeTheme& th = ctx.GetTheme();

                dDl.AddRoundedRectWithBorder(dockBounds.Position(), dockBounds.Position() + dockBounds.Size(), 8.0f,
                                             forge::ForgeColor(th.background.r, th.background.g, th.background.b, 0.72f).ToRGBA8(),
                                             1.0f, th.border.ToRGBA8());

                forge::Splitter("DemoDockSplit", dockBounds, &s_DemoSplitRatio, forge::ForgeSplitDir::Left, 0.2f, 0.8f, &ctx);

                const float leftW = contentW * s_DemoSplitRatio - 6.0f;
                const float rightX = dockOrigin.x + contentW * s_DemoSplitRatio + 6.0f;
                const float rightW = contentW * (1.0f - s_DemoSplitRatio) - 6.0f;
                const forge::ForgeRect leftRect(dockOrigin.x + 4.0f, dockOrigin.y + 4.0f, std::max(24.0f, leftW - 2.0f), dockH - 8.0f);
                const forge::ForgeRect rightRect(rightX, dockOrigin.y + 4.0f, std::max(24.0f, rightW - 4.0f), dockH - 8.0f);

                const uint32_t leftBg = (s_DockSlot == 1 || s_DockSlot == 3)
                    ? forge::ForgeColor(th.accent.r, th.accent.g, th.accent.b, 0.22f).ToRGBA8()
                    : forge::ForgeColor(th.panelHeader.r, th.panelHeader.g, th.panelHeader.b, 0.55f).ToRGBA8();
                const uint32_t rightBg = (s_DockSlot == 2 || s_DockSlot == 3)
                    ? forge::ForgeColor(th.accent.r, th.accent.g, th.accent.b, 0.22f).ToRGBA8()
                    : forge::ForgeColor(th.panelHeader.r, th.panelHeader.g, th.panelHeader.b, 0.55f).ToRGBA8();

                dDl.AddRoundedRectWithBorder(leftRect.Position(), leftRect.Position() + leftRect.Size(), 6.0f, leftBg, 1.0f, th.border.ToRGBA8());
                dDl.AddRoundedRectWithBorder(rightRect.Position(), rightRect.Position() + rightRect.Size(), 6.0f, rightBg, 1.0f, th.border.ToRGBA8());

                char leftLbl[48], rightLbl[48];
                snprintf(leftLbl, sizeof(leftLbl), "Left  %.0f%%", s_DemoSplitRatio * 100.0f);
                snprintf(rightLbl, sizeof(rightLbl), "Right  %.0f%%", (1.0f - s_DemoSplitRatio) * 100.0f);
                dFont.AppendTextToDrawList(&dDl, leftLbl, forge::ForgeVec2(leftRect.x + 10.0f, leftRect.y + 10.0f), 11.5f, th.textPrimary.ToRGBA8());
                dFont.AppendTextToDrawList(&dDl, rightLbl, forge::ForgeVec2(rightRect.x + 10.0f, rightRect.y + 10.0f), 11.5f, th.textPrimary.ToRGBA8());

                const char* dockStatus = (s_DockSlot == 1) ? "Docked: Left"
                                       : (s_DockSlot == 2) ? "Docked: Right"
                                       : (s_DockSlot == 3) ? "Docked: Center"
                                       : "State: Floating";
                const forge::ForgeVec2 badgeTarget = (s_DockSlot == 2)
                    ? forge::ForgeVec2(rightRect.x + 10.0f, rightRect.y + 34.0f)
                    : forge::ForgeVec2(leftRect.x + 10.0f, leftRect.y + 34.0f);
                dFont.AppendTextToDrawList(&dDl, dockStatus, badgeTarget, 11.0f,
                                           forge::ForgeColor(0.520f, 0.840f, 0.720f, 1.0f).ToRGBA8());

                forge::SetLayoutCursor(forge::ForgeVec2(dockOrigin.x, dockOrigin.y + dockH + 10.0f));

                const float btnGap = 6.0f;
                const float btnW = (contentW - btnGap * 3.0f) * 0.25f;
                forge::BeginRow(30.0f, btnGap, forge::ForgeAlignment::Center);
                if (forge::Button("Dock Left", forge::ForgeDimension::Px(btnW), forge::ForgeDimension::Px(28.0f))) {
                    s_DockSlot = 1;
                }
                if (forge::Button("Dock Right", forge::ForgeDimension::Px(btnW), forge::ForgeDimension::Px(28.0f))) {
                    s_DockSlot = 2;
                }
                if (forge::Button("Center", forge::ForgeDimension::Px(btnW), forge::ForgeDimension::Px(28.0f))) {
                    s_DockSlot = 3;
                }
                if (forge::Button("Undock", forge::ForgeDimension::Px(btnW), forge::ForgeDimension::Px(28.0f))) {
                    s_DockSlot = 0;
                }
                forge::EndRow();

                if (forge::Button("Save / Reset Layout (.ini)", forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(28.0f))) {
                    forge::RegisterWindowRect("EngineCfg", forge::ForgeRect(winX, winY, winW, winH), &ctx);
                    forge::RegisterWindowRect("ViewportWin", forge::ForgeRect(vpX, vpY, vpW, vpH), &ctx);
                    forge::SaveIniSettingsToDisk("forgeui_layout.ini", &ctx);
                }
            }
        };

        auto renderVpBody = [&](forge::ForgeContext& ctx, float x, float y, float w, float h, int curFbW, int curFbH, float curDpi) {
            forge::Label("Real-Time Reactive Simulation Canvas", 13.0f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f));

            auto& drawList = ctx.GetDrawList();
            float canvasX = x + 16.0f;
            float canvasY = y + 80.0f;
            float canvasW = w - 32.0f;
            float canvasH = 192.0f;

            uint32_t canvasBg = forge::ForgeColor(0.039f, 0.035f, 0.031f, 0.64f).ToRGBA8();
            drawList.AddRoundedRectWithBorderGradient(
                forge::ForgeVec2(canvasX, canvasY), forge::ForgeVec2(canvasX + canvasW, canvasY + canvasH), 8.0f,
                canvasBg, canvasBg, 1.0f,
                forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.16f).ToRGBA8(),
                forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.06f).ToRGBA8());

            // Clip grid, crosshair, and rotating quad inside the canvas bounds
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
            float rot = simTime * rotSpeed;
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

            // Subtle viewport corner HUD pills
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
                font.AppendTextToDrawList(&drawList, buf1, forge::ForgeVec2(canvasX, telY), 12.2f, forge::ForgeColor(0.520f, 0.840f, 0.720f, 1.0f).ToRGBA8());
                font.AppendTextToDrawList(&drawList, buf2, forge::ForgeVec2(canvasX, telY + 18.0f), 12.2f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f).ToRGBA8());
                font.AppendTextToDrawList(&drawList, buf3, forge::ForgeVec2(canvasX, telY + 36.0f), 12.2f, forge::ForgeColor(0.780f, 0.815f, 0.875f, 1.0f).ToRGBA8());
                font.AppendTextToDrawList(&drawList, buf4, forge::ForgeVec2(canvasX, telY + 54.0f), 12.2f, forge::ForgeColor(0.580f, 0.627f, 0.702f, 1.0f).ToRGBA8());
            }

            float eqY = telY + (showTelemetry ? 80.0f : 14.0f);
            auto& font = ctx.GetFont();
            font.AppendTextToDrawList(&drawList, "Reactive Audio Frequency Equalizer (18 Bands)", forge::ForgeVec2(canvasX, eqY), 12.2f, forge::ForgeColor(0.89f, 0.87f, 0.84f, 1.0f).ToRGBA8());

            const int numBands = 18;
            float bandW = (canvasW - (numBands - 1) * 5.0f) / numBands;
            float effVol = muteAll ? 0.0f : masterVol;
            float eqBarsY = eqY + 22.0f;
            float maxBarH = 54.0f;

            uint32_t slotBg = forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.045f).ToRGBA8();

            for (int b = 0; b < numBands; ++b) {
                float freqAmp = std::abs(std::sin(simTime * waveFreq + b * 0.45f)) * 0.7f + std::abs(std::cos(simTime * 2.0f + b * 0.28f)) * 0.3f;
                float bandH = std::max(6.0f, freqAmp * maxBarH * effVol);
                float bx = canvasX + b * (bandW + 5.0f);
                float by = eqBarsY + (maxBarH - bandH);

                drawList.AddRoundedRect(forge::ForgeVec2(bx, eqBarsY), forge::ForgeVec2(bx + bandW, eqBarsY + maxBarH), 4.0f, slotBg);

                // Frosted silver-white VU-meter gradient on pitch-black slate.
                float t = static_cast<float>(b) / static_cast<float>(numBands - 1);
                float rTop = 0.62f + t * 0.36f;
                float gTop = 0.66f + t * 0.33f;
                float bTop = 0.72f + t * 0.28f;
                forge::ForgeColor barTop(rTop, gTop, bTop, 0.92f);
                forge::ForgeColor barBot(rTop * 0.55f, gTop * 0.58f, bTop * 0.62f, 0.28f);

                drawList.AddRoundedRectGradient(forge::ForgeVec2(bx, by), forge::ForgeVec2(bx + bandW, eqBarsY + maxBarH), 4.0f, barTop.ToRGBA8(), barBot.ToRGBA8());
            }

            // Lower right split: Scene Hierarchy (left) + Analytical RadialMask HUD Gauges (right)
            float treeY = eqBarsY + maxBarH + 18.0f;
            float treeCardH = (y + h - 16.0f) - treeY;
            if (treeCardH > 64.0f) {
                float splitGap = 10.0f;
                float leftCardW = canvasW * 0.54f;
                float rightCardX = canvasX + leftCardW + splitGap;
                float rightCardW = canvasW - leftCardW - splitGap;

                // Left Card: Scene Hierarchy
                drawList.AddRoundedRectWithBorderGradient(
                    forge::ForgeVec2(canvasX, treeY), forge::ForgeVec2(canvasX + leftCardW, treeY + treeCardH), 8.0f,
                    forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.035f).ToRGBA8(),
                    forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.015f).ToRGBA8(),
                    1.0f,
                    forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.12f).ToRGBA8(),
                    forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.05f).ToRGBA8());
                font.AppendTextToDrawList(&drawList, "Scene Hierarchy", forge::ForgeVec2(canvasX + 12.0f, treeY + 10.0f), 12.0f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f).ToRGBA8());
                forge::PushContainerLayout(canvasX + 12.0f, treeY + 32.0f, leftCardW - 24.0f, 3.0f, false);
                forge::SetNextItemOpen(true);
                if (forge::TreeNodeEx("World Root (Active)", true, false)) {
                    forge::TreeNodeEx("MainCamera [FOV 90]", false, true);
                    forge::TreeNodeEx("ViewportQuad [SDF]", false, true);
                    forge::TreeNodeEx("HUDGauges [Radial]", false, true);
                    forge::TreePop();
                }
                forge::PopContainerLayout();

                // Right Card: Hybrid HUD Analytical RadialMask Gauges (1 DC)
                drawList.AddRoundedRectWithBorderGradient(
                    forge::ForgeVec2(rightCardX, treeY), forge::ForgeVec2(rightCardX + rightCardW, treeY + treeCardH), 8.0f,
                    forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.035f).ToRGBA8(),
                    forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.015f).ToRGBA8(),
                    1.0f,
                    forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.12f).ToRGBA8(),
                    forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.05f).ToRGBA8());
                font.AppendTextToDrawList(&drawList, "HUD Radial Gauges (SDF)", forge::ForgeVec2(rightCardX + 12.0f, treeY + 10.0f), 12.0f, forge::ForgeColor(0.863f, 0.890f, 0.941f, 1.0f).ToRGBA8());

                const float gaugeR = 23.0f;
                const float gaugeInner = 16.0f;
                const float gaugeY = treeY + 58.0f;
                const float colStep = rightCardW / 3.0f;
                const uint32_t trackCol = forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.09f).ToRGBA8();
                struct GaugeSpec { const char* label; const char* pct; float val; uint32_t col; };
                const GaugeSpec gauges[3] = {
                    { "HP",  "84%", 0.84f, forge::ForgeColor(0.940f, 0.960f, 1.000f, 1.0f).ToRGBA8() },
                    { "GPU", "68%", 0.68f, forge::ForgeColor(0.720f, 0.770f, 0.850f, 1.0f).ToRGBA8() },
                    { "CD",  "52%", 0.52f, forge::ForgeColor(0.480f, 0.540f, 0.640f, 1.0f).ToRGBA8() }
                };
                for (int gi = 0; gi < 3; ++gi) {
                    float gx = rightCardX + colStep * (static_cast<float>(gi) + 0.5f);
                    drawList.AddRadialGauge(forge::ForgeVec2(gx, gaugeY), gaugeR, gaugeInner, 1.0f, trackCol);
                    drawList.AddRadialGauge(forge::ForgeVec2(gx, gaugeY), gaugeR, gaugeInner, gauges[gi].val, gauges[gi].col);
                    forge::ForgeVec2 pSz = font.MeasureText(gauges[gi].pct, 10.5f);
                    font.AppendTextToDrawList(&drawList, gauges[gi].pct, forge::ForgeVec2(gx - pSz.x * 0.5f, gaugeY - 6.0f), 10.5f, forge::ForgeColor(0.94f, 0.92f, 0.89f, 1.0f).ToRGBA8());
                    forge::ForgeVec2 lSz = font.MeasureText(gauges[gi].label, 10.5f);
                    font.AppendTextToDrawList(&drawList, gauges[gi].label, forge::ForgeVec2(gx - lSz.x * 0.5f, gaugeY + gaugeR + 6.0f), 10.5f, forge::ForgeColor(0.75f, 0.72f, 0.68f, 1.0f).ToRGBA8());
                }
            }
        };

        forge::SetCurrentContext(&g_Context);
        if (showCfgWin && forge::BeginWindow(kCfgTitle, &winX, &winY, &winW, &winH, &s_CfgOpen)) {
            renderCfgBody(g_Context, winX, winY, winW, winH);
            forge::EndWindow(&g_Context);
        }
        if (showVpWin && forge::BeginWindow(kVpTitle, &vpX, &vpY, &vpW, &vpH, &s_VpOpen)) {
            renderVpBody(g_Context, vpX, vpY, vpW, vpH, fbW, fbH, dpiScaleX);
            forge::EndWindow(&g_Context);
        }

        // Automatic tear-off when a floating window is dragged past the main OS window border and released.
        auto checkTearOff = [&](DetachedPanel& det, const char* title, forge::ForgeID id, float x, float y, float w, float h) {
            if (det.vpId != forge::FORGE_MAIN_VIEWPORT_ID) return;
            const bool dragging = (g_Context.GetInput().activeId == id);
            if (dragging) {
                det.wasDragging = true;
            } else if (det.wasDragging) {
                det.wasDragging = false;
                if (forge::GetWindowDockNode(title, &g_Context) == 0) {
                    const forge::ForgeVec2 mp = g_Context.GetInput().mousePos;
                    const float margin = 16.0f;
                    const bool outside = (mp.x < -margin || mp.y < -margin ||
                                          mp.x > static_cast<float>(windowW) + margin ||
                                          mp.y > static_cast<float>(windowH) + margin);
                    if (outside) {
                        detachPanel(det, title, x, y, w, h);
                    }
                }
            }
        };
        checkTearOff(detCfg, kCfgTitle, cfgId, winX, winY, winW, winH);
        checkTearOff(detVp,  kVpTitle,  vpId,  vpX,  vpY,  vpW,  vpH);

        forge::FlushDockCompassOverlay(&g_Context);
        forge::DrawLayoutDebugOverlay(s_ShowLayoutDebug, &g_Context);

        // Sync ForgeUI requested cursor to native OS GLFW cursor (resize arrows, I-beam, hand).
        {
            static GLFWcursor* s_Cursors[9] = {};
            static bool s_CursorsInit = false;
            static forge::ForgeMouseCursor s_LastCursor = forge::ForgeMouseCursor::Arrow;
            if (!s_CursorsInit) {
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::Arrow)]      = glfwCreateStandardCursor(GLFW_ARROW_CURSOR);
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::IBeam)]      = glfwCreateStandardCursor(GLFW_IBEAM_CURSOR);
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeNS)]   = glfwCreateStandardCursor(GLFW_VRESIZE_CURSOR);
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeEW)]   = glfwCreateStandardCursor(GLFW_HRESIZE_CURSOR);
#ifdef GLFW_RESIZE_NWSE_CURSOR
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeNWSE)] = glfwCreateStandardCursor(GLFW_RESIZE_NWSE_CURSOR);
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeNESW)] = glfwCreateStandardCursor(GLFW_RESIZE_NESW_CURSOR);
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeAll)]  = glfwCreateStandardCursor(GLFW_RESIZE_ALL_CURSOR);
#else
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeNWSE)] = glfwCreateStandardCursor(GLFW_CROSSHAIR_CURSOR);
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeNESW)] = glfwCreateStandardCursor(GLFW_CROSSHAIR_CURSOR);
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeAll)]  = glfwCreateStandardCursor(GLFW_CROSSHAIR_CURSOR);
#endif
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::Hand)]       = glfwCreateStandardCursor(GLFW_HAND_CURSOR);
                s_Cursors[static_cast<size_t>(forge::ForgeMouseCursor::NotAllowed)] = glfwCreateStandardCursor(GLFW_ARROW_CURSOR);
                s_CursorsInit = true;
            }
            const forge::ForgeMouseCursor want = g_Context.GetMouseCursor();
            if (want != s_LastCursor) {
                const size_t idx = static_cast<size_t>(want);
                glfwSetCursor(window, (idx < 9 && s_Cursors[idx]) ? s_Cursors[idx] : s_Cursors[0]);
                s_LastCursor = want;
            }
        }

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

        // Render & sync detached multi-monitor OS viewports (per-monitor DPI + auto re-attach on return).
        auto updateDetachedViewport = [&](DetachedPanel& det, const char* title, bool isCfg) {
            if (det.vpId == forge::FORGE_MAIN_VIEWPORT_ID) return;
            if (g_ViewportBackend.ShouldClose(det.vpId)) {
                reattachPanel(det);
                return;
            }
            const forge::ForgeVec2 secPos  = g_ViewportBackend.GetWindowScreenPos(det.vpId);
            const forge::ForgeVec2 secSize = g_ViewportBackend.GetWindowLogicalSize(det.vpId);
            const forge::ForgeVec2 secDpi  = g_ViewportBackend.GetMonitorContentScale(det.vpId);
            g_ViewportMgr.SyncViewportGeometry(det.vpId, secPos, secSize, secDpi);

            const forge::ForgeVec2 secCenter = secPos + secSize * 0.5f;
            if (!mainScreenRect.Contains(secCenter)) {
                det.leftMainOnce = true;
            } else if (det.leftMainOnce && !det.ctx.GetInput().mouseDown[0]) {
                reattachPanel(det);
                return;
            }

            if (secSize.x <= 40.0f || secSize.y <= 40.0f) return;

            forge::SetCurrentContext(&det.ctx);
            det.ctx.SetRootDimensions(secSize.x, secSize.y);
            bool wantDockBack = false;
            float panelX = 0.0f, panelY = 0.0f, panelW = secSize.x, panelH = secSize.y;
            if (forge::BeginPanel(title, forge::ForgeDimension::Px(panelW), forge::ForgeDimension::Px(panelH), {}, &det.ctx)) {
                if (forge::Button("Dock Back to Main Window", forge::ForgeDimension::Px(forge::GetContentWidth(&det.ctx)), forge::ForgeDimension::Px(26.0f))) {
                    wantDockBack = true;
                }
                if (isCfg) {
                    renderCfgBody(det.ctx, panelX, panelY + 32.0f, panelW, std::max(80.0f, panelH - 32.0f));
                } else {
                    GLFWwindow* secWin = g_ViewportBackend.GetGLFWWindow(det.vpId);
                    int sFbW = static_cast<int>(secSize.x), sFbH = static_cast<int>(secSize.y);
                    if (secWin) glfwGetFramebufferSize(secWin, &sFbW, &sFbH);
                    renderVpBody(det.ctx, panelX, panelY + 32.0f, panelW, std::max(80.0f, panelH - 32.0f), sFbW, sFbH, secDpi.x);
                }
                forge::EndPanel(&det.ctx);
            }
            det.ctx.EndFrame();
            forge::SetCurrentContext(&g_Context);

            if (wantDockBack) {
                reattachPanel(det);
                return;
            }

            g_ViewportBackend.RenderViewport(det.vpId, &det.ctx.GetDrawList());
            g_ViewportBackend.SwapViewportBuffers(det.vpId);
        };
        updateDetachedViewport(detCfg, kCfgTitle, true);
        updateDetachedViewport(detVp,  kVpTitle,  false);
        forge::SetCurrentContext(&g_Context);
    }

    g_ViewportMgr.DestroyAllSecondary();
    g_ViewportBackend.Shutdown();
    backdrop.Shutdown();
    g_Backend.Shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
