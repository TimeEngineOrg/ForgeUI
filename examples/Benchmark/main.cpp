#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <chrono>
#include <vector>
#include <algorithm>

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

static double GetProcessWorkingSetMB() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
    }
#endif
    return 0.0;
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
    printf("  %-9s | CPU %6.3f ms | GPU %6.3f ms | DC %3u | V %7u | I %7u | Buf %7.1f KiB | Allocs %u | Ctx %5.2f MiB\n",
           engine, r.cpuMs, r.gpuMs, r.drawCalls, r.vertices, r.indices, r.vboIboKiB, r.allocsPerFrame, r.contextRamMiB);
}

static void RunForgeShowcase(forge::ForgeContext& ctx, forge::ForgeBackend_OpenGL& backend, int w, int h) {
    float winX = w * 0.025f, winY = h * 0.04f, winW = w * 0.465f, winH = h * 0.92f;
    float vpX = w * 0.51f, vpY = h * 0.04f, vpW = w * 0.465f, vpH = h * 0.92f;
    const float contentW = winW - 24.0f;
    static const char* tabs[] = { "Display & 3D Scene", "Reactive Audio", "Simulation Dynamics", "Preset Profiles" };
    int32_t activeTab = 0;
    char profileName[64] = "Forge_Operator_01";
    float fov = 90.0f, brightness = 1.0f, renderScale = 1.0f;
    bool wireframe = false, glow = true, telemetry = true, advanced = false;

    if (forge::BeginWindow("Engine Configuration & Parameters", &winX, &winY, &winW, &winH, nullptr, {}, &ctx)) {
        forge::TabBar("Tabs", tabs, 4, &activeTab, &ctx);
        forge::Label("Live 3D Viewport Controls", 14.0f, forge::ForgeColor(0.25f, 0.72f, 1.0f, 1.0f), &ctx);
        forge::TextInput("Profile Identity", profileName, sizeof(profileName), forge::ForgeDimension::Px(contentW), &ctx);
        forge::SliderFloat("Field of View (Zoom)", &fov, 60.0f, 120.0f, forge::ForgeDimension::Px(contentW), {}, &ctx);
        forge::SliderFloat("Scene Ambient Light", &brightness, 0.5f, 2.0f, forge::ForgeDimension::Px(contentW), {}, &ctx);
        forge::SliderFloat("3D Geometry Scale", &renderScale, 0.5f, 1.8f, forge::ForgeDimension::Px(contentW), {}, &ctx);
        forge::Checkbox("Wireframe Shading Mode", &wireframe, {}, &ctx);
        forge::Checkbox("Neon Specular Glow", &glow, {}, &ctx);
        forge::Checkbox("Display Performance Telemetry", &telemetry, {}, &ctx);
        forge::CollapsingHeader("Theme Accent Color", &advanced, &ctx);
        forge::Button("Capture Showcase Screenshot (F12)", forge::ForgeDimension::Px(contentW), forge::ForgeDimension::Px(32.0f), {}, &ctx);
    }
    forge::EndWindow(&ctx);

    if (forge::BeginWindow("Live 3D Viewport & Audio Equalizer", &vpX, &vpY, &vpW, &vpH, nullptr, {}, &ctx)) {
        auto& dl = ctx.GetDrawList();
        float cx = vpX + 12.0f, cy = vpY + 66.0f, cw = vpW - 24.0f, ch = 216.0f;
        dl.AddRoundedRect({cx, cy}, {cx + cw, cy + ch}, 6.0f, forge::ForgeColor::FromHex(0x0A0F17FF).ToRGBA8());
        dl.PushClipRect({cx + 1.0f, cy + 1.0f, cx + cw - 1.0f, cy + ch - 1.0f});
        for (float gx = cx + 30.0f; gx < cx + cw; gx += 30.0f) dl.AddRect({gx, cy}, {gx + 1.0f, cy + ch}, forge::ForgeColor::FromHex(0x171F2EFF).ToRGBA8());
        for (float gy = cy + 30.0f; gy < cy + ch; gy += 30.0f) dl.AddRect({cx, gy}, {cx + cw, gy + 1.0f}, forge::ForgeColor::FromHex(0x171F2EFF).ToRGBA8());
        float midX = cx + cw * 0.5f, midY = cy + ch * 0.5f;
        dl.AddQuadFilled({midX - 31, midY - 31}, {midX + 31, midY - 31}, {midX + 31, midY + 31}, {midX - 31, midY + 31}, forge::ForgeColor(0.05f, 0.25f, 0.45f, 0.72f).ToRGBA8());
        dl.AddLine({midX - 31, midY - 31}, {midX + 31, midY - 31}, 2.0f, forge::ForgeColor::FromHex(0x40D9FFFF).ToRGBA8());
        dl.AddLine({midX + 31, midY - 31}, {midX + 31, midY + 31}, 2.0f, forge::ForgeColor::FromHex(0x40D9FFFF).ToRGBA8());
        dl.AddLine({midX + 31, midY + 31}, {midX - 31, midY + 31}, 2.0f, forge::ForgeColor::FromHex(0x40D9FFFF).ToRGBA8());
        dl.AddLine({midX - 31, midY + 31}, {midX - 31, midY - 31}, 2.0f, forge::ForgeColor::FromHex(0x40D9FFFF).ToRGBA8());
        dl.AddCircle({midX - 31, midY - 31}, 3.5f, forge::ForgeColor::FromHex(0x00FFFFFF).ToRGBA8());
        dl.AddCircle({midX + 31, midY - 31}, 3.5f, forge::ForgeColor::FromHex(0x00FFFFFF).ToRGBA8());
        dl.AddCircle({midX + 31, midY + 31}, 3.5f, forge::ForgeColor::FromHex(0x00FFFFFF).ToRGBA8());
        dl.AddCircle({midX - 31, midY + 31}, 3.5f, forge::ForgeColor::FromHex(0x00FFFFFF).ToRGBA8());
        dl.PopClipRect();
        dl.AddBorder({cx, cy}, {cx + cw, cy + ch}, 6.0f, 1.0f, forge::ForgeColor::FromHex(0x2E3D52FF).ToRGBA8());
        float bandW = (cw - 17 * 4.0f) / 18.0f;
        for (int b = 0; b < 18; ++b) {
            float bx = cx + b * (bandW + 4.0f);
            float bh = 18.0f + (b % 5) * 8.0f;
            dl.AddRoundedRect({bx, cy + 316.0f}, {bx + bandW, cy + 376.0f}, 2.0f, forge::ForgeColor::FromHex(0x1A212EFF).ToRGBA8());
            dl.AddRoundedRect({bx, cy + 376.0f - bh}, {bx + bandW, cy + 376.0f}, 2.0f, forge::ForgeColor::FromHex(0x12B5F5FF).ToRGBA8());
        }
    }
    forge::EndWindow(&ctx);
    (void)backend;
}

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
    bool wireframe = false, glow = true, telemetry = true;
    ImGui::TextColored({0.25f, 0.72f, 1.0f, 1.0f}, "Live 3D Viewport Controls");
    ImGui::InputText("Profile Identity", profileName, sizeof(profileName));
    ImGui::SliderFloat("Field of View (Zoom)", &fov, 60.0f, 120.0f);
    ImGui::SliderFloat("Scene Ambient Light", &brightness, 0.5f, 2.0f);
    ImGui::SliderFloat("3D Geometry Scale", &renderScale, 0.5f, 1.8f);
    ImGui::Checkbox("Wireframe Shading Mode", &wireframe);
    ImGui::Checkbox("Neon Specular Glow", &glow);
    ImGui::Checkbox("Display Performance Telemetry", &telemetry);
    ImGui::CollapsingHeader("Theme Accent Color");
    ImGui::Button("Capture Showcase Screenshot (F12)", {-1, 32});
    ImGui::End();

    ImGui::SetNextWindowPos({w * 0.51f, h * 0.04f}, ImGuiCond_Always);
    ImGui::SetNextWindowSize({w * 0.465f, h * 0.92f}, ImGuiCond_Always);
    ImGui::Begin("Live 3D Viewport & Audio Equalizer", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float cw = ImGui::GetContentRegionAvail().x, ch = 216.0f;
    dl->AddRectFilled(p, {p.x + cw, p.y + ch}, IM_COL32(10, 15, 23, 255), 6.0f);
    dl->PushClipRect({p.x + 1, p.y + 1}, {p.x + cw - 1, p.y + ch - 1}, true);
    for (float gx = 30.0f; gx < cw; gx += 30.0f) dl->AddLine({p.x + gx, p.y}, {p.x + gx, p.y + ch}, IM_COL32(23, 31, 46, 255));
    for (float gy = 30.0f; gy < ch; gy += 30.0f) dl->AddLine({p.x, p.y + gy}, {p.x + cw, p.y + gy}, IM_COL32(23, 31, 46, 255));
    float mx = p.x + cw * 0.5f, my = p.y + ch * 0.5f;
    dl->AddQuadFilled({mx - 31, my - 31}, {mx + 31, my - 31}, {mx + 31, my + 31}, {mx - 31, my + 31}, IM_COL32(13, 64, 115, 184));
    dl->AddQuad({mx - 31, my - 31}, {mx + 31, my - 31}, {mx + 31, my + 31}, {mx - 31, my + 31}, IM_COL32(64, 217, 255, 255), 2.0f);
    dl->AddCircleFilled({mx - 31, my - 31}, 3.5f, IM_COL32(0, 255, 255, 255));
    dl->AddCircleFilled({mx + 31, my - 31}, 3.5f, IM_COL32(0, 255, 255, 255));
    dl->AddCircleFilled({mx + 31, my + 31}, 3.5f, IM_COL32(0, 255, 255, 255));
    dl->AddCircleFilled({mx - 31, my + 31}, 3.5f, IM_COL32(0, 255, 255, 255));
    dl->PopClipRect();
    dl->AddRect(p, {p.x + cw, p.y + ch}, IM_COL32(46, 61, 82, 255), 6.0f, 0, 1.0f);
    float bandW = (cw - 17 * 4.0f) / 18.0f;
    for (int b = 0; b < 18; ++b) {
        float bx = p.x + b * (bandW + 4.0f);
        float bh = 18.0f + (b % 5) * 8.0f;
        dl->AddRectFilled({bx, p.y + 316.0f}, {bx + bandW, p.y + 376.0f}, IM_COL32(26, 33, 46, 255), 2.0f);
        dl->AddRectFilled({bx, p.y + 376.0f - bh}, {bx + bandW, p.y + 376.0f}, IM_COL32(18, 181, 245, 255), 2.0f);
    }
    ImGui::End();
}

int main() {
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

    // Initialize Dear ImGui v1.91.8 + OpenGL3 backend
    IMGUI_CHECKVERSION();
    ImGuiContext* imCtx = ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, false);
    ImGui_ImplOpenGL3_Init("#version 330 core");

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
    forgeBackend.SetTextMode(forge::kDefaultFontIsMSDF ? 1 : 0, forge::kDefaultFontPxRange);

    printf("================================================================================================\n");
    printf("     ForgeUI vs Dear ImGui v1.91.8 — Hardware OpenGL 3.3 Core Benchmark (1280x720)\n");
    printf("     GPU: %s\n", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    printf("     GPU Timer Queries: %s | Working Set: %.2f MiB | Forge Initial Ctx: %.2f MiB\n",
           hasQueries ? "ENABLED" : "UNAVAILABLE",
           GetProcessWorkingSetMB(),
           static_cast<double>(forgeCtx.GetAllocatedMemoryBytes()) / (1024.0 * 1024.0));
    printf("================================================================================================\n\n");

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
        ir.allocsPerFrame = 0;
        ir.contextRamMiB = 0.0;

        PrintResultRow("ForgeUI", fr);
        PrintResultRow("ImGui",   ir);
        printf("  Speedup   | CPU %.2fx | GPU %.2fx | VBO+IBO %.2fx smaller | DC %u vs %u\n\n",
               ir.cpuMs / std::max(fr.cpuMs, 1e-6),
               hasQueries ? (ir.gpuMs / std::max(fr.gpuMs, 1e-6)) : 0.0,
               ir.vboIboKiB / std::max(fr.vboIboKiB, 1e-6),
               fr.drawCalls, ir.drawCalls);
    };

    // 1. Exact Showcase 2-Window UI (SingleDrawCall)
    runWorkload(
        "Showcase 2-Window UI (SingleDrawCall, 1280x720)",
        [&]() {
            forgeCtx.GetDrawList().SetBatchingMode(forge::ForgeBatchingMode::SingleDrawCall);
            RunForgeShowcase(forgeCtx, forgeBackend, W, H);
        },
        [&]() { RunImGuiShowcase(W, H); }
    );

    // 1b. Exact Showcase 2-Window UI (SpecializedFastPath)
    runWorkload(
        "Showcase 2-Window UI (SpecializedFastPath, 1280x720)",
        [&]() {
            forgeCtx.GetDrawList().SetBatchingMode(forge::ForgeBatchingMode::SpecializedFastPath);
            RunForgeShowcase(forgeCtx, forgeBackend, W, H);
        },
        [&]() { RunImGuiShowcase(W, H); }
    );
    forgeCtx.GetDrawList().SetBatchingMode(forge::ForgeBatchingMode::SingleDrawCall);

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

    // 5. D-GUI Persistent Scene Buffer (10,000 Rounded Cards + Borders, 1 HUD card updating/frame)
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
        // Initial upload once before benchmark loop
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
        printf("  D-GUI SB  | CPU %6.3f ms | GPU %6.3f ms | DC   1 | Prim %7u | Upload %4u B/frame | SceneBuf %6.1f KiB\n\n",
               totalCpuMs / FRAMES,
               hasQueries ? (totalGpuMs / FRAMES) : 0.0,
               sb.ActiveSpan(),
               lastUploadBytes,
               static_cast<double>(sb.ActiveSpan() * sizeof(forge::ForgeGpuPrimitive)) / 1024.0);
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
