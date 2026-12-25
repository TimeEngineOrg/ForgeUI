#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <chrono>
#include <vector>
#include <algorithm>
#include <unordered_map>

#include "ForgeUI.h"
#include "ForgeUI/Backend/ForgeBackend_OpenGL.h"
#include "ForgeUI/Font/ForgeDefaultFontData.h"

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#endif

// Lightweight OpenGL 3.3 timer query loader (avoids needing GLAD)
#ifndef GL_TIME_ELAPSED
#define GL_TIME_ELAPSED 0x88BF
#endif
#ifndef GL_QUERY_RESULT
#define GL_QUERY_RESULT 0x8866
#endif

typedef void (APIENTRY *PFN_GLGENQUERIES)(GLsizei, GLuint*);
typedef void (APIENTRY *PFN_GLDELETEQUERIES)(GLsizei, const GLuint*);
typedef void (APIENTRY *PFN_GLBEGINQUERY)(GLenum, GLuint);
typedef void (APIENTRY *PFN_GLENDQUERY)(GLenum);
typedef void (APIENTRY *PFN_GLGETQUERYOBJECTUI64V)(GLuint, GLenum, uint64_t*);

static PFN_GLGENQUERIES pfnGenQueries = nullptr;
static PFN_GLDELETEQUERIES pfnDeleteQueries = nullptr;
static PFN_GLBEGINQUERY pfnBeginQuery = nullptr;
static PFN_GLENDQUERY pfnEndQuery = nullptr;
static PFN_GLGETQUERYOBJECTUI64V pfnGetQueryObjectui64v = nullptr;

static bool InitTimerQueries() {
    pfnGenQueries = reinterpret_cast<PFN_GLGENQUERIES>(glfwGetProcAddress("glGenQueries"));
    pfnDeleteQueries = reinterpret_cast<PFN_GLDELETEQUERIES>(glfwGetProcAddress("glDeleteQueries"));
    pfnBeginQuery = reinterpret_cast<PFN_GLBEGINQUERY>(glfwGetProcAddress("glBeginQuery"));
    pfnEndQuery = reinterpret_cast<PFN_GLENDQUERY>(glfwGetProcAddress("glEndQuery"));
    pfnGetQueryObjectui64v = reinterpret_cast<PFN_GLGETQUERYOBJECTUI64V>(glfwGetProcAddress("glGetQueryObjectui64v"));
    return pfnGenQueries && pfnDeleteQueries && pfnBeginQuery && pfnEndQuery && pfnGetQueryObjectui64v;
}

// Exact Dear ImGui heap memory & allocation tracker
struct ImGuiAllocTracker {
    size_t liveBytes = 0;
    size_t peakBytes = 0;
    uint32_t frameAllocs = 0;
    std::unordered_map<void*, size_t> sizes;
};
static ImGuiAllocTracker g_ImGuiAlloc;

static void* TrackedImGuiAlloc(size_t sz, void*) {
    void* p = std::malloc(sz);
    if (p) {
        g_ImGuiAlloc.sizes[p] = sz;
        g_ImGuiAlloc.liveBytes += sz;
        if (g_ImGuiAlloc.liveBytes > g_ImGuiAlloc.peakBytes) {
            g_ImGuiAlloc.peakBytes = g_ImGuiAlloc.liveBytes;
        }
        g_ImGuiAlloc.frameAllocs++;
    }
    return p;
}

static void TrackedImGuiFree(void* p, void*) {
    if (!p) return;
    auto it = g_ImGuiAlloc.sizes.find(p);
    if (it != g_ImGuiAlloc.sizes.end()) {
        g_ImGuiAlloc.liveBytes -= it->second;
        g_ImGuiAlloc.sizes.erase(it);
    }
    std::free(p);
}

static double GetProcessWorkingSetMB() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
    }
#endif
    return 0.0;
}

static bool SaveFramebufferBMP(const char* filename, int width, int height) {
    std::vector<uint8_t> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

    std::vector<uint8_t> flipped(pixels.size());
    const size_t rowBytes = static_cast<size_t>(width) * 4;
    for (int y = 0; y < height; ++y) {
        std::memcpy(&flipped[static_cast<size_t>(y) * rowBytes],
                    &pixels[static_cast<size_t>(height - 1 - y) * rowBytes], rowBytes);
    }
    for (size_t i = 0; i < static_cast<size_t>(width) * static_cast<size_t>(height); ++i) {
        uint8_t r = flipped[i * 4 + 0];
        flipped[i * 4 + 0] = flipped[i * 4 + 2];
        flipped[i * 4 + 2] = r;
    }

    FILE* f = nullptr;
#if defined(_MSC_VER)
    if (fopen_s(&f, filename, "wb") != 0 || !f) return false;
#else
    f = std::fopen(filename, "wb");
    if (!f) return false;
#endif
    uint32_t imageSize = static_cast<uint32_t>(width * height * 4);
    uint32_t fileSize = 54 + imageSize;
    uint8_t header[54] = {
        'B', 'M',
        static_cast<uint8_t>(fileSize & 0xFF), static_cast<uint8_t>((fileSize >> 8) & 0xFF),
        static_cast<uint8_t>((fileSize >> 16) & 0xFF), static_cast<uint8_t>((fileSize >> 24) & 0xFF),
        0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0,
        static_cast<uint8_t>(width & 0xFF), static_cast<uint8_t>((width >> 8) & 0xFF),
        static_cast<uint8_t>((width >> 16) & 0xFF), static_cast<uint8_t>((width >> 24) & 0xFF),
        static_cast<uint8_t>(-height & 0xFF), static_cast<uint8_t>((-height >> 8) & 0xFF),
        static_cast<uint8_t>((-height >> 16) & 0xFF), static_cast<uint8_t>((-height >> 24) & 0xFF),
        1, 0, 32, 0, 0, 0, 0, 0,
        static_cast<uint8_t>(imageSize & 0xFF), static_cast<uint8_t>((imageSize >> 8) & 0xFF),
        static_cast<uint8_t>((imageSize >> 16) & 0xFF), static_cast<uint8_t>((imageSize >> 24) & 0xFF),
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    std::fwrite(header, 1, 54, f);
    std::fwrite(flipped.data(), 1, imageSize, f);
    std::fclose(f);
    return true;
}

struct BenchResult {
    const char* name;
    double cpuMs = 0.0;
    double gpuMs = 0.0;
    uint32_t drawCalls = 0;
    uint32_t vertices = 0;
    uint32_t indices = 0;
    double vboIboKiB = 0.0;
    uint32_t allocsPerFrame = 0;
    double contextRamMiB = 0.0;
};

static void PrintResultRow(const char* engine, const BenchResult& r) {
    printf("  %-9s | CPU %6.3f ms | GPU %6.3f ms | DC %3u | V %7u | I %7u | Buf %7.1f KiB | Allocs %u | RAM %5.2f MiB\n",
           engine, r.cpuMs, r.gpuMs, r.drawCalls, r.vertices, r.indices, r.vboIboKiB, r.allocsPerFrame, r.contextRamMiB);
}

// Matching upgraded Showcase 2-Window UI (ForgeUI) — 1:1 parity with WindowedDemo & RunImGuiShowcase
static void RunForgeShowcase(forge::ForgeContext& ctx, forge::ForgeBackend_OpenGL& backend, int w, int h) {
    float winX = w * 0.025f, winY = h * 0.04f, winW = w * 0.465f, winH = h * 0.92f;
    float vpX = w * 0.51f, vpY = h * 0.04f, vpW = w * 0.465f, vpH = h * 0.92f;
    const float contentW = winW - 32.0f;
    static const char* tabs[] = { "Display & 3D Scene", "Reactive Audio", "Simulation Dynamics", "Preset Profiles" };
    int32_t activeTab = 0;
    char profileName[64] = "Forge_Operator_01";
    float fov = 90.0f, brightness = 1.0f, renderScale = 1.0f;
    float objPos[3] = { 0.0f, 1.25f, -3.50f };
    int32_t shadingMode = 0;
    bool glow = true, telemetry = true, advanced = false;

    if (forge::BeginWindow("Engine Configuration & Parameters", &winX, &winY, &winW, &winH, nullptr, {}, &ctx)) {
        forge::TabBar("Tabs", tabs, 4, &activeTab, &ctx);
        forge::Label("Live 3D Viewport Controls", 13.0f, forge::ForgeColor(0.965f, 0.722f, 0.376f, 1.0f), &ctx);
        forge::TextInput("Profile Identity", profileName, sizeof(profileName), forge::ForgeDimension::Px(contentW), &ctx);
        forge::SliderFloat("Field of View (Zoom)", &fov, 60.0f, 120.0f, forge::ForgeDimension::Px(contentW), {}, &ctx);
        forge::SliderFloat("Scene Ambient Light", &brightness, 0.5f, 2.0f, forge::ForgeDimension::Px(contentW), {}, &ctx);
        forge::SliderFloat("3D Geometry Scale", &renderScale, 0.5f, 1.8f, forge::ForgeDimension::Px(contentW), {}, &ctx);
        forge::Label("Transform & Shading", 13.0f, forge::ForgeColor(0.965f, 0.722f, 0.376f, 1.0f), &ctx);
        forge::DragFloat3("Object Position", objPos, 0.05f, -50.0f, 50.0f, "%.2f", &ctx);
        forge::RadioButton("Solid Shaded", &shadingMode, 0, &ctx);
        forge::RadioButton("Wireframe Overlay", &shadingMode, 1, &ctx);
        forge::Checkbox("Neon Specular Glow", &glow, {}, &ctx);
        forge::Checkbox("Display Performance Telemetry", &telemetry, {}, &ctx);
        forge::CollapsingHeader("Theme Accent Color", &advanced, &ctx);
        forge::Button("Capture Showcase Screenshot (F12)", forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(32.0f), {}, &ctx);

        auto& dl = ctx.GetDrawList();
        auto& font = ctx.GetFont();
        float cardY = winY + winH - 58.0f;
        float cardX = winX + 16.0f;
        dl.AddRoundedRectWithBorder(
            {cardX, cardY}, {cardX + contentW, cardY + 44.0f}, 8.0f,
            forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.04f).ToRGBA8(), 1.0f,
            forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.14f).ToRGBA8());
        font.AppendTextToDrawList(&dl, "D-GUI:  1 Draw Call  |  0 Heap Allocs  |  32B Prim / Dirty Patch", {cardX + 12.0f, cardY + 8.0f}, 11.2f, forge::ForgeColor(0.431f, 0.906f, 0.718f, 1.0f).ToRGBA8());
        font.AppendTextToDrawList(&dl, "BACKENDS:  DX11  |  OpenGL 3.3  |  GLES 3.0  |  Vulkan  |  Metal", {cardX + 12.0f, cardY + 24.0f}, 10.8f, forge::ForgeColor(0.75f, 0.72f, 0.68f, 1.0f).ToRGBA8());
    }
    forge::EndWindow(&ctx);

    if (forge::BeginWindow("Live 3D Viewport & Audio Equalizer", &vpX, &vpY, &vpW, &vpH, nullptr, {}, &ctx)) {
        forge::Label("Real-Time Reactive Simulation Canvas", 13.0f, forge::ForgeColor(0.965f, 0.722f, 0.376f, 1.0f), &ctx);
        auto& dl = ctx.GetDrawList();
        auto& font = ctx.GetFont();
        float cx = vpX + 16.0f, cy = vpY + 80.0f, cw = vpW - 32.0f, ch = 192.0f;
        dl.AddRoundedRectWithBorder({cx, cy}, {cx + cw, cy + ch}, 8.0f,
                                    forge::ForgeColor(0.039f, 0.035f, 0.031f, 0.64f).ToRGBA8(), 1.0f,
                                    forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.14f).ToRGBA8());
        dl.PushClipRect({cx + 1.0f, cy + 1.0f, cx + cw - 1.0f, cy + ch - 1.0f});
        uint32_t gridCol = forge::ForgeColor(1.0f, 0.96f, 0.90f, 0.042f).ToRGBA8();
        for (float gx = cx + 30.0f; gx < cx + cw; gx += 30.0f) dl.AddRect({gx, cy + 1.0f}, {gx + 1.0f, cy + ch - 1.0f}, gridCol);
        for (float gy = cy + 30.0f; gy < cy + ch; gy += 30.0f) dl.AddRect({cx + 1.0f, gy}, {cx + cw - 1.0f, gy + 1.0f}, gridCol);
        float midX = cx + cw * 0.5f, midY = cy + ch * 0.5f;
        dl.AddQuadFilled({midX - 31, midY - 31}, {midX + 31, midY - 31}, {midX + 31, midY + 31}, {midX - 31, midY + 31}, forge::ForgeColor(0.91f, 0.58f, 0.20f, 0.24f).ToRGBA8());
        uint32_t bdCol = forge::ForgeColor(0.96f, 0.69f, 0.34f, 0.96f).ToRGBA8();
        dl.AddLine({midX - 31, midY - 31}, {midX + 31, midY - 31}, 2.0f, bdCol);
        dl.AddLine({midX + 31, midY - 31}, {midX + 31, midY + 31}, 2.0f, bdCol);
        dl.AddLine({midX + 31, midY + 31}, {midX - 31, midY + 31}, 2.0f, bdCol);
        dl.AddLine({midX - 31, midY + 31}, {midX - 31, midY - 31}, 2.0f, bdCol);
        uint32_t dotCol = forge::ForgeColor(1.0f, 0.97f, 0.92f, 1.0f).ToRGBA8();
        dl.AddCircle({midX - 31, midY - 31}, 3.2f, dotCol);
        dl.AddCircle({midX + 31, midY - 31}, 3.2f, dotCol);
        dl.AddCircle({midX + 31, midY + 31}, 3.2f, dotCol);
        dl.AddCircle({midX - 31, midY + 31}, 3.2f, dotCol);
        dl.PopClipRect();

        float eqBarsY = cy + ch + 116.0f;
        float maxBarH = 54.0f;
        float bandW = (cw - 17 * 5.0f) / 18.0f;
        for (int b = 0; b < 18; ++b) {
            float bx = cx + b * (bandW + 5.0f);
            float bh = 18.0f + (b % 5) * 8.0f;
            dl.AddRoundedRect({bx, eqBarsY}, {bx + bandW, eqBarsY + maxBarH}, 4.0f, forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.045f).ToRGBA8());
            dl.AddRoundedRect({bx, eqBarsY + maxBarH - bh}, {bx + bandW, eqBarsY + maxBarH}, 4.0f, forge::ForgeColor(0.92f, 0.68f, 0.28f, 0.92f).ToRGBA8());
        }

        // Split lower card: Scene Hierarchy (left) + 3 RadialMask Donut Gauges (right)
        float treeY = eqBarsY + maxBarH + 18.0f;
        float treeCardH = (vpY + vpH - 16.0f) - treeY;
        if (treeCardH > 64.0f) {
            float splitGap = 10.0f;
            float leftCardW = cw * 0.54f;
            float rightCardX = cx + leftCardW + splitGap;
            float rightCardW = cw - leftCardW - splitGap;

            dl.AddRoundedRectWithBorder({cx, treeY}, {cx + leftCardW, treeY + treeCardH}, 8.0f,
                                        forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.03f).ToRGBA8(), 1.0f,
                                        forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.12f).ToRGBA8());
            font.AppendTextToDrawList(&dl, "Scene Hierarchy", {cx + 12.0f, treeY + 10.0f}, 12.0f, forge::ForgeColor(0.965f, 0.722f, 0.376f, 1.0f).ToRGBA8());
            forge::PushContainerLayout(cx + 12.0f, treeY + 32.0f, leftCardW - 24.0f, 3.0f, false);
            forge::SetNextItemOpen(true);
            if (forge::TreeNodeEx("World Root (Active)", true, false)) {
                forge::TreeNodeEx("MainCamera [FOV 90]", false, true);
                forge::TreeNodeEx("ViewportQuad [SDF]", false, true);
                forge::TreeNodeEx("HUDGauges [Radial]", false, true);
                forge::TreePop();
            }
            forge::PopContainerLayout();

            dl.AddRoundedRectWithBorder({rightCardX, treeY}, {rightCardX + rightCardW, treeY + treeCardH}, 8.0f,
                                        forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.03f).ToRGBA8(), 1.0f,
                                        forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.12f).ToRGBA8());
            font.AppendTextToDrawList(&dl, "HUD Radial Gauges (SDF)", {rightCardX + 12.0f, treeY + 10.0f}, 12.0f, forge::ForgeColor(0.965f, 0.722f, 0.376f, 1.0f).ToRGBA8());
            const float gaugeY = treeY + 58.0f;
            const float colStep = rightCardW / 3.0f;
            const uint32_t trackCol = forge::ForgeColor(1.0f, 0.97f, 0.93f, 0.09f).ToRGBA8();
            const float vals[3] = { 0.84f, 0.68f, 0.52f };
            const uint32_t cols[3] = {
                forge::ForgeColor(0.431f, 0.906f, 0.718f, 1.0f).ToRGBA8(),
                forge::ForgeColor(0.957f, 0.722f, 0.376f, 1.0f).ToRGBA8(),
                forge::ForgeColor(0.898f, 0.451f, 0.251f, 1.0f).ToRGBA8()
            };
            const char* pcts[3] = { "84%", "68%", "52%" };
            const char* lbls[3] = { "HP", "GPU", "CD" };
            for (int gi = 0; gi < 3; ++gi) {
                float gx = rightCardX + colStep * (static_cast<float>(gi) + 0.5f);
                dl.AddRadialGauge({gx, gaugeY}, 23.0f, 16.0f, 1.0f, trackCol);
                dl.AddRadialGauge({gx, gaugeY}, 23.0f, 16.0f, vals[gi], cols[gi]);
                forge::ForgeVec2 pSz = font.MeasureText(pcts[gi], 10.5f);
                font.AppendTextToDrawList(&dl, pcts[gi], {gx - pSz.x * 0.5f, gaugeY - 6.0f}, 10.5f, forge::ForgeColor(0.94f, 0.92f, 0.89f, 1.0f).ToRGBA8());
                forge::ForgeVec2 lSz = font.MeasureText(lbls[gi], 10.5f);
                font.AppendTextToDrawList(&dl, lbls[gi], {gx - lSz.x * 0.5f, gaugeY + 29.0f}, 10.5f, forge::ForgeColor(0.75f, 0.72f, 0.68f, 1.0f).ToRGBA8());
            }
        }
    }
    forge::EndWindow(&ctx);
    (void)backend;
}

// Matching upgraded Showcase 2-Window UI (Dear ImGui v1.91.8 Default) — exact same layout & elements
static void RunImGuiShowcase(int w, int h) {
    ImGui::SetNextWindowPos({w * 0.025f, h * 0.04f}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({w * 0.465f, h * 0.92f}, ImGuiCond_Always);
    ImGui::Begin("Engine Configuration & Parameters", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    if (ImGui::BeginTabBar("Tabs")) {
        if (ImGui::BeginTabItem("Display & 3D Scene")) ImGui::EndTabItem();
        if (ImGui::BeginTabItem("Reactive Audio")) ImGui::EndTabItem();
        if (ImGui::BeginTabItem("Simulation Dynamics")) ImGui::EndTabItem();
        if (ImGui::BeginTabItem("Preset Profiles")) ImGui::EndTabItem();
        ImGui::EndTabBar();
    }
    char profileName[64] = "Forge_Operator_01";
    float fov = 90.0f, brightness = 1.0f, renderScale = 1.0f;
    float objPos[3] = { 0.0f, 1.25f, -3.50f };
    int shadingMode = 0;
    bool glow = true, telemetry = true;
    ImGui::TextColored({0.25f, 0.72f, 1.0f, 1.0f}, "Live 3D Viewport Controls");
    ImGui::InputText("Profile Identity", profileName, sizeof(profileName));
    ImGui::SliderFloat("Field of View (Zoom)", &fov, 60.0f, 120.0f);
    ImGui::SliderFloat("Scene Ambient Light", &brightness, 0.5f, 2.0f);
    ImGui::SliderFloat("3D Geometry Scale", &renderScale, 0.5f, 1.8f);
    ImGui::TextColored({0.25f, 0.72f, 1.0f, 1.0f}, "Transform & Shading");
    ImGui::DragFloat3("Object Position", objPos, 0.05f, -50.0f, 50.0f, "%.2f");
    ImGui::RadioButton("Solid Shaded", &shadingMode, 0);
    ImGui::RadioButton("Wireframe Overlay", &shadingMode, 1);
    ImGui::Checkbox("Neon Specular Glow", &glow);
    ImGui::Checkbox("Display Performance Telemetry", &telemetry);
    ImGui::CollapsingHeader("Theme Accent Color");
    ImGui::Button("Capture Showcase Screenshot (F12)", {-1, 32});
    ImGui::Spacing();
    ImGui::BeginChild("PipelineStrip", {-1, 46}, ImGuiChildFlags_Borders);
    ImGui::TextColored({0.43f, 0.91f, 0.72f, 1.0f}, "PIPELINE:  9 Draw Calls  |  ImGui OpenGL3  |  20B Vertex");
    ImGui::TextDisabled("BACKENDS:  OpenGL 3.3 (Dear ImGui v1.91.8 Default)");
    ImGui::EndChild();
    ImGui::End();

    ImGui::SetNextWindowPos({w * 0.51f, h * 0.04f}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({w * 0.465f, h * 0.92f}, ImGuiCond_Always);
    ImGui::Begin("Live 3D Viewport & Audio Equalizer", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::TextColored({0.25f, 0.72f, 1.0f, 1.0f}, "Real-Time Reactive Simulation Canvas:");
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float cw = ImGui::GetContentRegionAvail().x, ch = 192.0f;
    dl->AddRectFilled(p, {p.x + cw, p.y + ch}, IM_COL32(10, 15, 23, 255), 8.0f);
    dl->PushClipRect({p.x + 1, p.y + 1}, {p.x + cw - 1, p.y + ch - 1}, true);
    for (float gx = 30.0f; gx < cw; gx += 30.0f) dl->AddLine({p.x + gx, p.y}, {p.x + gx, p.y + ch}, IM_COL32(23, 31, 46, 255));
    for (float gy = 30.0f; gy < ch; gy += 30.0f) dl->AddLine({p.x, p.y + gy}, {p.x + cw, p.y + gy}, IM_COL32(23, 31, 46, 255));
    float mx = p.x + cw * 0.5f, my = p.y + ch * 0.5f;
    dl->AddQuadFilled({mx - 31, my - 31}, {mx + 31, my - 31}, {mx + 31, my + 31}, {mx - 31, my + 31}, IM_COL32(13, 64, 115, 184));
    dl->AddQuad({mx - 31, my - 31}, {mx + 31, my - 31}, {mx + 31, my + 31}, {mx - 31, my + 31}, IM_COL32(64, 217, 255, 255), 2.0f);
    dl->AddCircleFilled({mx - 31, my - 31}, 3.2f, IM_COL32(0, 255, 255, 255));
    dl->AddCircleFilled({mx + 31, my - 31}, 3.2f, IM_COL32(0, 255, 255, 255));
    dl->AddCircleFilled({mx + 31, my + 31}, 3.2f, IM_COL32(0, 255, 255, 255));
    dl->AddCircleFilled({mx - 31, my + 31}, 3.2f, IM_COL32(0, 255, 255, 255));
    dl->PopClipRect();
    dl->AddRect(p, {p.x + cw, p.y + ch}, IM_COL32(46, 61, 82, 255), 8.0f, 0, 1.0f);
    dl->AddText({p.x + 12, p.y + 10}, IM_COL32(200, 210, 225, 255), "1280x720  |  ImGui");
    dl->AddText({p.x + cw - 92, p.y + 10}, IM_COL32(110, 230, 185, 255), "9 DRAW CALLS");
    ImGui::Dummy({cw, ch + 8.0f});

    ImGui::TextColored({0.43f, 0.91f, 0.72f, 1.0f}, "FPS: 60.0  |  Frame: 16.67 ms  |  Backend: ImGui OpenGL3");
    ImGui::TextColored({0.96f, 0.72f, 0.38f, 1.0f}, "Draw Calls: 9  |  Tessellated Arcs + Quads");
    ImGui::Text("DPI: 1.00x  |  FB: 1280x720  |  Shading: SOLID");
    ImGui::Spacing();
    ImGui::Text("Reactive Audio Frequency Equalizer (18 Bands):");
    ImVec2 eqP = ImGui::GetCursorScreenPos();
    float bandW = (cw - 17 * 5.0f) / 18.0f;
    float maxBarH = 54.0f;
    for (int b = 0; b < 18; ++b) {
        float bx = eqP.x + b * (bandW + 5.0f);
        float bh = 18.0f + (b % 5) * 8.0f;
        dl->AddRectFilled({bx, eqP.y}, {bx + bandW, eqP.y + maxBarH}, IM_COL32(26, 33, 46, 255), 3.0f);
        dl->AddRectFilled({bx, eqP.y + maxBarH - bh}, {bx + bandW, eqP.y + maxBarH}, IM_COL32(18, 181, 245, 255), 3.0f);
    }
    ImGui::Dummy({cw, maxBarH + 14.0f});

    // Lower split: Scene Hierarchy (left) + 3 Radial Donut Gauges (right)
    float leftW = cw * 0.54f;
    float rightW = cw - leftW - 10.0f;
    float remainH = std::max(108.0f, ImGui::GetContentRegionAvail().y - 4.0f);

    ImGui::BeginChild("SceneTreeChild", {leftW, remainH}, ImGuiChildFlags_Borders);
    ImGui::TextColored({0.25f, 0.72f, 1.0f, 1.0f}, "Scene Hierarchy");
    ImGui::SetNextItemOpen(true);
    if (ImGui::TreeNode("World Root (Active)")) {
        ImGui::Text("  MainCamera [FOV 90]");
        ImGui::Text("  ViewportQuad [SDF]");
        ImGui::Text("  HUDGauges [Radial]");
        ImGui::TreePop();
    }
    ImGui::EndChild();
    ImGui::SameLine(0.0f, 10.0f);
    ImGui::BeginChild("RadialGaugesChild", {rightW, remainH}, ImGuiChildFlags_Borders);
    ImGui::TextColored({0.25f, 0.72f, 1.0f, 1.0f}, "HUD Radial Gauges");
    ImDrawList* gdl = ImGui::GetWindowDrawList();
    ImVec2 gp = ImGui::GetCursorScreenPos();
    const float gStep = (rightW - 16.0f) / 3.0f;
    const float gY = gp.y + 32.0f;
    const float vals[3] = { 0.84f, 0.68f, 0.52f };
    const ImU32 cols[3] = { IM_COL32(110, 231, 183, 255), IM_COL32(244, 184, 96, 255), IM_COL32(229, 115, 64, 255) };
    const char* pcts[3] = { "84%", "68%", "52%" };
    const char* lbls[3] = { "HP", "GPU", "CD" };
    constexpr float kTwoPi = 6.28318530717958647692f;
    constexpr float kStart = -1.57079632679f;
    for (int gi = 0; gi < 3; ++gi) {
        float gx = gp.x + gStep * (static_cast<float>(gi) + 0.5f);
        gdl->PathArcTo({gx, gY}, 19.5f, 0.0f, kTwoPi, 32);
        gdl->PathStroke(IM_COL32(255, 255, 255, 24), 0, 7.0f);
        gdl->PathArcTo({gx, gY}, 19.5f, kStart, kStart + vals[gi] * kTwoPi, 32);
        gdl->PathStroke(cols[gi], 0, 7.0f);
        gdl->AddText({gx - 11.0f, gY - 7.0f}, IM_COL32(235, 235, 235, 255), pcts[gi]);
        gdl->AddText({gx - 9.0f, gY + 25.0f}, IM_COL32(180, 185, 195, 255), lbls[gi]);
    }
    ImGui::EndChild();
    ImGui::End();
}

int main(int argc, char** argv) {
    const char* captureImGuiPath = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--capture-imgui") == 0 && i + 1 < argc) {
            captureImGuiPath = argv[++i];
        }
    }

    if (!glfwInit()) {
        fprintf(stderr, "Failed to initialize GLFW\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    const int W = 1280, H = 720;
    GLFWwindow* window = glfwCreateWindow(W, H, "ForgeUI Hardware Benchmark", nullptr, nullptr);
    if (!window) {
        fprintf(stderr, "Failed to create hidden OpenGL 3.3 Core window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(0);

    bool hasQueries = InitTimerQueries();
    GLuint query = 0;
    if (hasQueries) pfnGenQueries(1, &query);

    // Initialize Dear ImGui v1.91.8 + OpenGL3 backend with exact heap memory tracking
    ImGui::SetAllocatorFunctions(TrackedImGuiAlloc, TrackedImGuiFree, nullptr);
    IMGUI_CHECKVERSION();
    ImGuiContext* imCtx = ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, false);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    if (captureImGuiPath) {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(W), static_cast<float>(H));
        io.DeltaTime = 1.0f / 60.0f;
        for (int f = 0; f < 5; ++f) {
            glViewport(0, 0, W, H);
            glClearColor(0.06f, 0.07f, 0.09f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
            RunImGuiShowcase(W, H);
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            glfwSwapBuffers(window);
        }
        glFinish();
        SaveFramebufferBMP(captureImGuiPath, W, H);
        printf("[ForgeBenchmark] Captured matching ImGui v1.91.8 showcase to '%s'\n", captureImGuiPath);
        if (hasQueries) pfnDeleteQueries(1, &query);
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext(imCtx);
        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    }

    // Initialize ForgeUI + OpenGL 3.3 backend
    forge::ForgeContext forgeCtx;
    forge::SetCurrentContext(&forgeCtx);
    forge::ForgeBackend_OpenGL forgeBackend;
    forgeBackend.SetCustomLoader((forge::ForgeGLLoaderFunc)glfwGetProcAddress);
    if (!forgeBackend.Initialize()) {
        fprintf(stderr, "Failed to initialize ForgeBackend_OpenGL\n");
        return 1;
    }
    std::vector<uint8_t> fontPixels(forge::kDefaultFontAtlasSize * forge::kDefaultFontAtlasSize * 4, 0);
    forge::UnpackDefaultFontAtlas(fontPixels.data(), forge::kDefaultFontAtlasSize);
    uint64_t fontAtlas = forgeBackend.CreateTexture(forge::kDefaultFontAtlasSize, forge::kDefaultFontAtlasSize, fontPixels.data(), true);
    forgeCtx.GetFont().SetAtlasTextureHandle(fontAtlas);
    forgeBackend.SetMSDFParams(forge::kDefaultFontPxRange, static_cast<float>(forge::kDefaultFontAtlasSize));

    printf("========================================================================================================\n");
    printf("     ForgeUI vs Dear ImGui v1.91.8 — Hardware OpenGL 3.3 Core Benchmark (1280x720)\n");
    printf("     GPU: %s\n", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    printf("     GPU Timer Queries: %s | Working Set: %.2f MiB | Forge Initial RAM: %.2f MiB | ImGui Init RAM: %.2f MiB\n",
           hasQueries ? "ENABLED" : "UNAVAILABLE",
           GetProcessWorkingSetMB(),
           static_cast<double>(forgeCtx.GetAllocatedMemoryBytes()) / (1024.0 * 1024.0),
           static_cast<double>(g_ImGuiAlloc.liveBytes) / (1024.0 * 1024.0));
    printf("========================================================================================================\n\n");

    const int WARMUP = 20;
    const int FRAMES = 60;

    auto runWorkload = [&](const char* title, auto&& forgeFn, auto&& imguiFn) {
        printf("Workload: %s (%d frames, %d warmup)\n", title, FRAMES, WARMUP);

        // --- ForgeUI ---
        BenchResult fr{ title };
        for (int f = 0; f < WARMUP; ++f) {
            glClear(GL_COLOR_BUFFER_BIT);
            forgeCtx.SetRootDimensions(static_cast<float>(W), static_cast<float>(H));
            forgeCtx.BeginFrame();
            forgeBackend.BeginFrame(W, H);
            forgeFn();
            forgeCtx.EndFrame();
            forgeBackend.RenderDrawList(&forgeCtx.GetDrawList());
            forgeBackend.EndFrame();
            glfwSwapBuffers(window);
        }
        glFinish();

        double totalCpuMs = 0.0, totalGpuMs = 0.0;
        uint32_t totalAllocs = 0;
        for (int f = 0; f < FRAMES; ++f) {
            glClear(GL_COLOR_BUFFER_BIT);
            if (hasQueries) pfnBeginQuery(GL_TIME_ELAPSED, query);
            auto t0 = std::chrono::high_resolution_clock::now();
            forgeCtx.SetRootDimensions(static_cast<float>(W), static_cast<float>(H));
            forgeCtx.BeginFrame();
            forgeBackend.BeginFrame(W, H);
            forgeFn();
            forgeCtx.EndFrame();
            forgeBackend.RenderDrawList(&forgeCtx.GetDrawList());
            forgeBackend.EndFrame();
            auto t1 = std::chrono::high_resolution_clock::now();
            if (hasQueries) {
                pfnEndQuery(GL_TIME_ELAPSED);
                uint64_t ns = 0;
                pfnGetQueryObjectui64v(query, GL_QUERY_RESULT, &ns);
                totalGpuMs += static_cast<double>(ns) / 1e6;
            }
            totalCpuMs += std::chrono::duration<double, std::milli>(t1 - t0).count();
            totalAllocs += forgeCtx.GetFrameAllocCount();
        }
        const auto& st = forgeBackend.GetBackendStats();
        fr.cpuMs = totalCpuMs / FRAMES;
        fr.gpuMs = hasQueries ? (totalGpuMs / FRAMES) : 0.0;
        fr.drawCalls = st.drawCallCount;
        fr.vertices = st.vertexCount;
        fr.indices = st.indexCount;
        fr.vboIboKiB = static_cast<double>(st.vboBytes + st.iboBytes) / 1024.0;
        fr.allocsPerFrame = totalAllocs;
        fr.contextRamMiB = static_cast<double>(forgeCtx.GetAllocatedMemoryBytes()) / (1024.0 * 1024.0);

        // --- Dear ImGui ---
        BenchResult ir{ title };
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(W), static_cast<float>(H));
        io.DeltaTime = 1.0f / 60.0f;

        for (int f = 0; f < WARMUP; ++f) {
            glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
            imguiFn();
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            glfwSwapBuffers(window);
        }
        glFinish();

        totalCpuMs = 0.0; totalGpuMs = 0.0;
        g_ImGuiAlloc.frameAllocs = 0;
        for (int f = 0; f < FRAMES; ++f) {
            glClear(GL_COLOR_BUFFER_BIT);
            if (hasQueries) pfnBeginQuery(GL_TIME_ELAPSED, query);
            auto t0 = std::chrono::high_resolution_clock::now();
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
            imguiFn();
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            auto t1 = std::chrono::high_resolution_clock::now();
            if (hasQueries) {
                pfnEndQuery(GL_TIME_ELAPSED);
                uint64_t ns = 0;
                pfnGetQueryObjectui64v(query, GL_QUERY_RESULT, &ns);
                totalGpuMs += static_cast<double>(ns) / 1e6;
            }
            totalCpuMs += std::chrono::duration<double, std::milli>(t1 - t0).count();
        }
        ImDrawData* dd = ImGui::GetDrawData();
        uint32_t dc = 0;
        for (int l = 0; l < dd->CmdListsCount; ++l) dc += static_cast<uint32_t>(dd->CmdLists[l]->CmdBuffer.Size);
        ir.cpuMs = totalCpuMs / FRAMES;
        ir.gpuMs = hasQueries ? (totalGpuMs / FRAMES) : 0.0;
        ir.drawCalls = dc;
        ir.vertices = static_cast<uint32_t>(dd->TotalVtxCount);
        ir.indices = static_cast<uint32_t>(dd->TotalIdxCount);
        ir.vboIboKiB = static_cast<double>(ir.vertices * sizeof(ImDrawVert) + ir.indices * sizeof(ImDrawIdx)) / 1024.0;
        ir.allocsPerFrame = g_ImGuiAlloc.frameAllocs;
        ir.contextRamMiB = static_cast<double>(g_ImGuiAlloc.liveBytes) / (1024.0 * 1024.0);

        PrintResultRow("ForgeUI", fr);
        PrintResultRow("ImGui",   ir);
        printf("  Speedup   | CPU %.2fx | GPU %.2fx | VBO+IBO %.2fx smaller | DC %u vs %u | RAM %.2f vs %.2f MiB (ImGui Peak %.2f MiB)\n\n",
               ir.cpuMs / std::max(fr.cpuMs, 1e-6),
               hasQueries ? (ir.gpuMs / std::max(fr.gpuMs, 1e-6)) : 0.0,
               ir.vboIboKiB / std::max(fr.vboIboKiB, 1e-6),
               fr.drawCalls, ir.drawCalls,
               fr.contextRamMiB, ir.contextRamMiB,
               static_cast<double>(g_ImGuiAlloc.peakBytes) / (1024.0 * 1024.0));
    };

    // 1. Exact Matching Upgraded Showcase 2-Window UI (Multi-Bucket Specialized, 1280x720)
    runWorkload(
        "Matching Upgraded Showcase 2-Window UI (Multi-Bucket Specialized, 1280x720)",
        [&]() {
            RunForgeShowcase(forgeCtx, forgeBackend, W, H);
        },
        [&]() { RunImGuiShowcase(W, H); }
    );

    // 1b. Static Retained Subtree Cache (BeginRetainedPanel / ForgeDrawCache O(1) replay)
    forge::ForgeID staticSigId = forgeCtx.GetID("StaticShowcaseSignal");
    forgeCtx.GetSignals().UpdateScalar(staticSigId, 1u);
    forgeCtx.GetDrawCache().InvalidateAll();
    runWorkload(
        "Static Showcase UI (Retained Subtree Cache vs ImGui Rebuild, 1280x720)",
        [&]() {
            forgeCtx.GetInput().ResetFrameDeltas();
            forgeCtx.GetInput().mouseDelta = {0.0f, 0.0f};
            if (forge::BeginRetainedPanel("Retained Showcase", forge::ForgeDimension::Px(1248.0f), forge::ForgeDimension::Px(688.0f), &staticSigId, 1, {}, &forgeCtx)) {
                RunForgeShowcase(forgeCtx, forgeBackend, W, H);
                forge::EndRetainedPanel(&forgeCtx);
            }
        },
        [&]() { RunImGuiShowcase(W, H); }
    );

    // 2. 10,000 Rounded Cards + Borders (100x100 grid, all visible)
    runWorkload(
        "10,000 Rounded Cards + Borders (all visible)",
        [&]() {
            auto& dl = forgeCtx.GetDrawList();
            const uint32_t bg = forge::ForgeColor::FromHex(0x1E2530FF).ToRGBA8();
            const uint32_t bd = forge::ForgeColor::FromHex(0x3D495CFF).ToRGBA8();
            for (int y = 0; y < 100; ++y) {
                for (int x = 0; x < 100; ++x) {
                    float px = x * 12.6f, py = y * 7.0f;
                    dl.AddRoundedRectWithBorder({px, py}, {px + 10.6f, py + 5.0f}, 2.0f, bg, 1.0f, bd);
                }
            }
        },
        [&]() {
            ImDrawList* dl = ImGui::GetBackgroundDrawList();
            for (int y = 0; y < 100; ++y) {
                for (int x = 0; x < 100; ++x) {
                    float px = x * 12.6f, py = y * 7.0f;
                    dl->AddRectFilled({px, py}, {px + 10.6f, py + 5.0f}, IM_COL32(30, 37, 48, 255), 2.0f);
                    dl->AddRect({px, py}, {px + 10.6f, py + 5.0f}, IM_COL32(61, 73, 92, 255), 2.0f, 0, 1.0f);
                }
            }
        }
    );

    // 3. 50,000 Buttons (culled vertical list in 1280x720 window, unique PushID/PopID in BOTH)
    const int BTN_COUNT = 50000;
    runWorkload(
        "50,000 Buttons (PushID/PopID, scrolled/clipped)",
        [&]() {
            float scrollY = 0.0f;
            if (forge::BeginScrollView("BenchScroll", forge::ForgeDimension::Px(400.0f), forge::ForgeDimension::Px(680.0f), &scrollY, &forgeCtx)) {
                for (int i = 0; i < BTN_COUNT; ++i) {
                    forgeCtx.PushID(i);
                    forge::Button("Test", forge::ForgeDimension::Px(120.0f), forge::ForgeDimension::Px(24.0f), {}, &forgeCtx);
                    forgeCtx.PopID();
                }
            }
            forge::EndScrollView(&forgeCtx);
        },
        [&]() {
            ImGui::SetNextWindowPos({0, 0}, ImGuiCond_Always);
            ImGui::SetNextWindowSize({400, 680}, ImGuiCond_Always);
            ImGui::Begin("BenchScroll", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
            for (int i = 0; i < BTN_COUNT; ++i) {
                ImGui::PushID(i);
                ImGui::Button("Test", {120.0f, 24.0f});
                ImGui::PopID();
            }
            ImGui::End();
        }
    );

    // 4. 50,000 Buttons Raw Unclipped Throughput (DrawList primitives, zero drops)
    runWorkload(
        "50,000 Buttons (raw unclipped throughput, 0 drops)",
        [&]() {
            auto& dl = forgeCtx.GetDrawList();
            const uint32_t bg = forge::ForgeColor::FromHex(0x2D5A9EFF).ToRGBA8();
            for (int i = 0; i < BTN_COUNT; ++i) {
                float px = static_cast<float>((i % 250) * 5);
                float py = static_cast<float>((i / 250) * 3);
                dl.AddRoundedRect({px, py}, {px + 4.0f, py + 2.5f}, 1.0f, bg);
            }
        },
        [&]() {
            ImDrawList* dl = ImGui::GetBackgroundDrawList();
            for (int i = 0; i < BTN_COUNT; ++i) {
                float px = static_cast<float>((i % 250) * 5);
                float py = static_cast<float>((i / 250) * 3);
                dl->AddRectFilled({px, py}, {px + 4.0f, py + 2.5f}, IM_COL32(45, 90, 158, 255), 1.0f);
            }
        }
    );

    // 5. 100,000 Stress Elements (Raw Rounded Rects + Memory Comparison)
    const int STRESS_COUNT = 100000;
    runWorkload(
        "100,000 Stress Elements (raw rounded quads, 0 drops)",
        [&]() {
            auto& dl = forgeCtx.GetDrawList();
            const uint32_t bg = forge::ForgeColor::FromHex(0x2D5A9EFF).ToRGBA8();
            for (int i = 0; i < STRESS_COUNT; ++i) {
                float px = static_cast<float>((i % 400) * 3);
                float py = static_cast<float>((i / 400) * 2.5f);
                dl.AddRoundedRect({px, py}, {px + 2.5f, py + 2.0f}, 0.5f, bg);
            }
        },
        [&]() {
            ImDrawList* dl = ImGui::GetBackgroundDrawList();
            for (int i = 0; i < STRESS_COUNT; ++i) {
                float px = static_cast<float>((i % 400) * 3);
                float py = static_cast<float>((i / 400) * 2.5f);
                dl->AddRectFilled({px, py}, {px + 2.5f, py + 2.0f}, IM_COL32(45, 90, 158, 255), 0.5f);
            }
        }
    );

    // 6. D-GUI Persistent Scene Buffer (10,000 Rounded Cards + Borders, 1 HUD card updating/frame)
    {
        printf("Workload: D-GUI Persistent Scene Buffer (10,000 Cards, 1 Dirty Slot/Frame) (%d frames, %d warmup)\n", FRAMES, WARMUP);
        forge::ForgeSceneBuffer sb(10000);
        const uint32_t bg = forge::ForgeColor::FromHex(0x1E2530FF).ToRGBA8();
        const uint32_t bd = forge::ForgeColor::FromHex(0x3D495CFF).ToRGBA8();
        for (int y = 0; y < 100; ++y) {
            for (int x = 0; x < 100; ++x) {
                uint32_t slot = sb.AllocSlot();
                float px = x * 12.6f, py = y * 7.0f;
                sb.WriteSlot(slot, forge::ForgeGpuPrimitive::MakeRoundedRectWithBorder(px, py, 10.6f, 5.0f, 2.0f, bg, 1.0f, bd));
            }
        }
        forgeBackend.BeginFrame(W, H);
        forgeBackend.SyncSceneBuffer(sb.Data(), sb.ActiveSpan(), sb.DirtyRanges(), sb.DirtyRangeCount());
        sb.ClearDirty();
        forgeBackend.EndFrame();

        for (int f = 0; f < WARMUP; ++f) {
            glClear(GL_COLOR_BUFFER_BIT);
            uint32_t col = (f & 1) ? forge::ForgeColor::FromHex(0x22C55EFF).ToRGBA8() : forge::ForgeColor::FromHex(0xF59E0BFF).ToRGBA8();
            sb.WriteSlot(0, forge::ForgeGpuPrimitive::MakeRoundedRectWithBorder(0.0f, 0.0f, 10.6f, 5.0f, 2.0f, col, 1.0f, bd));
            forgeBackend.BeginFrame(W, H);
            forgeBackend.SyncSceneBuffer(sb.Data(), sb.ActiveSpan(), sb.DirtyRanges(), sb.DirtyRangeCount());
            sb.ClearDirty();
            forgeBackend.RenderSceneBuffer(sb.ActiveSpan());
            forgeBackend.EndFrame();
            glfwSwapBuffers(window);
        }
        glFinish();

        double totalCpuMs = 0.0, totalGpuMs = 0.0;
        uint32_t lastUploadBytes = 0;
        for (int f = 0; f < FRAMES; ++f) {
            glClear(GL_COLOR_BUFFER_BIT);
            if (hasQueries) pfnBeginQuery(GL_TIME_ELAPSED, query);
            auto t0 = std::chrono::high_resolution_clock::now();
            uint32_t col = (f & 1) ? forge::ForgeColor::FromHex(0x22C55EFF).ToRGBA8() : forge::ForgeColor::FromHex(0xF59E0BFF).ToRGBA8();
            sb.WriteSlot(0, forge::ForgeGpuPrimitive::MakeRoundedRectWithBorder(0.0f, 0.0f, 10.6f, 5.0f, 2.0f, col, 1.0f, bd));
            forgeBackend.BeginFrame(W, H);
            forgeBackend.SyncSceneBuffer(sb.Data(), sb.ActiveSpan(), sb.DirtyRanges(), sb.DirtyRangeCount());
            sb.ClearDirty();
            forgeBackend.RenderSceneBuffer(sb.ActiveSpan());
            forgeBackend.EndFrame();
            auto t1 = std::chrono::high_resolution_clock::now();
            if (hasQueries) {
                pfnEndQuery(GL_TIME_ELAPSED);
                uint64_t ns = 0;
                pfnGetQueryObjectui64v(query, GL_QUERY_RESULT, &ns);
                totalGpuMs += static_cast<double>(ns) / 1e6;
            }
            totalCpuMs += std::chrono::duration<double, std::milli>(t1 - t0).count();
            lastUploadBytes = forgeBackend.GetBackendStats().sceneUploadBytes;
        }
        printf("  D-GUI SB  | CPU %6.3f ms | GPU %6.3f ms | DC   1 | Prim %7u | Upload %4u B/frame | SceneBuf %6.1f KiB | HostRAM %.2f MiB\n\n",
               totalCpuMs / FRAMES,
               hasQueries ? (totalGpuMs / FRAMES) : 0.0,
               sb.ActiveSpan(),
               lastUploadBytes,
               static_cast<double>(sb.ActiveSpan() * sizeof(forge::ForgeGpuPrimitive)) / 1024.0,
               static_cast<double>(sb.AllocatedBytes()) / (1024.0 * 1024.0));
    }

    if (hasQueries) pfnDeleteQueries(1, &query);
    forgeBackend.DestroyTexture(fontAtlas);
    forgeBackend.Shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext(imCtx);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
