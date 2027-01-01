#include "ForgeUI/Backend/ForgeBackend_Null.h"
#include "ForgeUI/Backend/ForgeBackend_CPU.h"
#if !defined(FORGE_HAS_OPENGL) || FORGE_HAS_OPENGL
#include "ForgeUI/Backend/ForgeBackend_OpenGL.h"
#endif
#if defined(_WIN32) && defined(FORGE_HAS_DX11) && FORGE_HAS_DX11
#include "ForgeUI/Backend/ForgeBackend_DX11.h"
#endif
#if defined(FORGE_HAS_VULKAN) && FORGE_HAS_VULKAN
#include "ForgeUI/Backend/ForgeBackend_Vulkan.h"
#endif
#if defined(__APPLE__) && defined(FORGE_HAS_METAL) && FORGE_HAS_METAL
#include "ForgeUI/Backend/ForgeBackend_Metal.h"
#endif
#include "ForgeUI/Render/ForgeDrawList.h"
#include "ForgeUI/Render/ForgePipelines.h"
#include "ForgeUI/Core/ForgeArena.h"
#include <string>
#include <functional>
#include <cstring>

#if defined(_WIN32) && defined(FORGE_HAS_DX11) && FORGE_HAS_DX11
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#endif

extern void RegisterTest(const std::string& name, std::function<bool()> func);
#define FORGE_TEST(name) \
    bool Test_##name(); \
    struct Register_##name { \
        Register_##name() { RegisterTest(#name, Test_##name); } \
    } g_register_##name; \
    bool Test_##name()

FORGE_TEST(Backends_NullBackendLifecycle) {
    forge::ForgeDrawList drawList;
    drawList.InitializeOwned(1024, 2048, 64, 128);

    drawList.AddRect(forge::ForgeVec2(0, 0), forge::ForgeVec2(100, 100), 0xFFFFFFFF);

    forge::ForgeBackend_Null backend;
    if (!backend.Initialize()) return false;

    backend.BeginFrame(800, 600);
    backend.RenderDrawList(&drawList);
    backend.EndFrame();

    if (backend.GetLastCommandCount() != 1) return false;
    if (backend.GetLastVertexCount() != 4) return false;

    uint64_t tex = backend.CreateTexture(64, 64, nullptr);
    if (tex == 0) return false;
    backend.DestroyTexture(tex);

    backend.Shutdown();
    return true;
}

FORGE_TEST(Backends_CPUSoftwareRasterizer) {
    forge::ForgeDrawList drawList;
    drawList.InitializeOwned(1024, 2048, 64, 128);

    drawList.AddRect(forge::ForgeVec2(10, 10), forge::ForgeVec2(20, 20), 0xFF00FF00);

    forge::ForgeBackend_CPU cpuBackend;
    if (!cpuBackend.Initialize()) return false;

    cpuBackend.BeginFrame(100, 100);
    cpuBackend.RenderDrawList(&drawList);
    cpuBackend.EndFrame();

    const uint32_t* fb = cpuBackend.GetFramebuffer();
    if (!fb) return false;

    uint32_t insidePixel = fb[15 * 100 + 15];
    uint32_t outsidePixel = fb[5 * 100 + 5];

    if (insidePixel != 0xFF00FF00) return false;
    if (outsidePixel != 0) return false;

    cpuBackend.Shutdown();
    return true;
}

#if !defined(FORGE_HAS_OPENGL) || FORGE_HAS_OPENGL
FORGE_TEST(Backends_OpenGLAndESValidation) {
    forge::ForgeBackend_OpenGL glBackend;
    if (!glBackend.Initialize()) return false;

    for (size_t i = 0; i < static_cast<size_t>(forge::ForgePipelineType::Count); ++i) {
        forge::ForgeShaderSource shader = forge::ForgePipelines::GetShaderSource(static_cast<forge::ForgePipelineType>(i));
        if (!shader.vertexSource || std::strlen(shader.vertexSource) == 0) return false;
        if (!shader.fragmentSource || std::strlen(shader.fragmentSource) == 0) return false;
    }

    uint64_t tex = glBackend.CreateTexture(32, 32, nullptr, true);
    if (tex != 0) {
        glBackend.UpdateTexture(tex, 0, 0, 16, 16, nullptr);
        glBackend.DestroyTexture(tex);
    }

    glBackend.Shutdown();
    return true;
}

FORGE_TEST(Backends_OpenGL_StateBackupAndCustomLoader) {
    forge::ForgeBackend_OpenGL glBackend;

    // Custom loader registration
    auto testLoader = [](const char* name) -> void* {
        (void)name;
        return nullptr;
    };
    glBackend.SetCustomLoader(testLoader);
    if (glBackend.GetCustomLoader() != testLoader) return false;

    // Framebuffer auto-clear toggle
    if (glBackend.GetAutoClear() != false) return false;
    glBackend.SetAutoClear(true, forge::ForgeColor(0.2f, 0.4f, 0.6f, 1.0f));
    if (glBackend.GetAutoClear() != true) return false;
    if (glBackend.GetClearColor().r != 0.2f || glBackend.GetClearColor().g != 0.4f || glBackend.GetClearColor().b != 0.6f) return false;
    glBackend.SetAutoClear(false);
    if (glBackend.GetAutoClear() != false) return false;

    // Display DPI scaling
    glBackend.SetDisplayScale(1.75f, 1.75f);
    float sx = 0.0f, sy = 0.0f;
    glBackend.GetDisplayScale(sx, sy);
    if (sx != 1.75f || sy != 1.75f) return false;

    // Telemetry stats
    const auto& stats = glBackend.GetBackendStats();
    if (stats.drawCallCount != 0 || stats.vertexCount != 0 || stats.indexCount != 0) return false;

    // State isolation lifecycle
    glBackend.BackupGLState();
    glBackend.RestoreGLState();

    return true;
}

namespace {
struct FakeES3GLState {
    int drawElementsCalls = 0;
    int baseVertexCalls = 0;
    int pointerCalls = 0;
    int legacyExtensionsQueries = 0;
    int indexedExtensionsQueries = 0;
    size_t pointerOffsets[32]{};
};
static FakeES3GLState g_fakeGL;
static const char* g_fakeVersion = "OpenGL ES 3.0.0 (ANGLE 2.1.0)";
static const char* g_fakeExtensions[] = {
    "GL_EXT_color_buffer_float",
    "GL_OES_draw_elements_base_vertex",
};
static int g_fakeExtensionCount = 1;

void FakeGLVoid() {}
unsigned int FakeGLZeroUInt() { return 0; }
const unsigned char* FakeGLGetString(unsigned int name) {
    if (name == 0x1F02) return reinterpret_cast<const unsigned char*>(g_fakeVersion);
    if (name == 0x1F03) {
        // GL_EXTENSIONS as a string is only valid on pre-3.0 contexts.
        ++g_fakeGL.legacyExtensionsQueries;
        return reinterpret_cast<const unsigned char*>(g_fakeExtensions[0]);
    }
    return nullptr;
}
const unsigned char* FakeGLGetStringi(unsigned int name, unsigned int index) {
    if (name == 0x1F03) {
        ++g_fakeGL.indexedExtensionsQueries;
        if (static_cast<int>(index) < g_fakeExtensionCount) {
            return reinterpret_cast<const unsigned char*>(g_fakeExtensions[index]);
        }
    }
    return nullptr;
}
void FakeGLGetIntegerv(unsigned int pname, int* data) {
    if (!data) return;
    if (pname == 0x821D) {  // GL_NUM_EXTENSIONS
        *data = g_fakeExtensionCount;
    } else {
        // Version queries return 0: the version must come from GL_VERSION.
        data[0] = 0;
    }
}
void FakeGLDrawElements(unsigned int, int, unsigned int, const void*) { ++g_fakeGL.drawElementsCalls; }
void FakeGLDrawElementsBaseVertex(unsigned int, int, unsigned int, const void*, int) { ++g_fakeGL.baseVertexCalls; }
void FakeGLVertexAttribPointer(unsigned int, int, unsigned int, unsigned char, int, const void* ptr) {
    if (g_fakeGL.pointerCalls < 32) {
        g_fakeGL.pointerOffsets[g_fakeGL.pointerCalls] = reinterpret_cast<size_t>(ptr);
    }
    ++g_fakeGL.pointerCalls;
}
void* FakeES3Loader(const char* name) {
    if (std::strcmp(name, "glGetString") == 0) return reinterpret_cast<void*>(&FakeGLGetString);
    if (std::strcmp(name, "glGetStringi") == 0) return reinterpret_cast<void*>(&FakeGLGetStringi);
    if (std::strcmp(name, "glGetIntegerv") == 0) return reinterpret_cast<void*>(&FakeGLGetIntegerv);
    if (std::strcmp(name, "glDrawElements") == 0) return reinterpret_cast<void*>(&FakeGLDrawElements);
    if (std::strcmp(name, "glDrawElementsBaseVertex") == 0) return reinterpret_cast<void*>(&FakeGLDrawElementsBaseVertex);
    if (std::strcmp(name, "glVertexAttribPointer") == 0 ||
        std::strcmp(name, "glVertexAttribIPointer") == 0) return reinterpret_cast<void*>(&FakeGLVertexAttribPointer);
    if (std::strcmp(name, "glCreateShader") == 0 ||
        std::strcmp(name, "glCreateProgram") == 0) return reinterpret_cast<void*>(&FakeGLZeroUInt);
    return reinterpret_cast<void*>(&FakeGLVoid);
}
} // namespace

FORGE_TEST(Backends_OpenGL_ES3BaseVertexFallback) {
    g_fakeGL = {};
    g_fakeVersion = "OpenGL ES 3.0.0 (ANGLE 2.1.0)";
    g_fakeExtensionCount = 1;
    forge::ForgeBackend_OpenGL glBackend;
    glBackend.SetShaderProfile(forge::ForgeShaderProfile::GLSL_ES_300);
    glBackend.SetCustomLoader(&FakeES3Loader);
    glBackend.Initialize();

    forge::ForgeDrawList drawList;
    drawList.InitializeOwned(64, 128, 8, 16);
    drawList.AddRect(forge::ForgeVec2(0, 0), forge::ForgeVec2(10, 10), 0xFFFFFFFFu);
    const_cast<forge::ForgeDrawCmd*>(drawList.GetCommands())[0].baseVertex = 12;

    glBackend.BeginFrame(64, 64);
    glBackend.RenderDrawList(&drawList);
    glBackend.EndFrame();

    const size_t expectedOffset = 12u * sizeof(forge::ForgeDrawVertex);
    const bool ok = g_fakeGL.baseVertexCalls == 0 &&
                    g_fakeGL.drawElementsCalls == 1 &&
                    g_fakeGL.pointerCalls >= 12 &&
                    g_fakeGL.pointerOffsets[0] == expectedOffset &&
                    g_fakeGL.pointerOffsets[12] == 0 &&
                    g_fakeGL.legacyExtensionsQueries == 0 &&
                    g_fakeGL.indexedExtensionsQueries > 0;
    if (!ok) {
        glBackend.SetCustomLoader(nullptr);
        glBackend.Shutdown();
        return false;
    }

    // ES 3.0 with the OES extension uses the native base-vertex path.
    g_fakeGL = {};
    g_fakeExtensionCount = 2;
    glBackend.SetShaderProfile(forge::ForgeShaderProfile::GLSL_ES_300);
    glBackend.SetCustomLoader(&FakeES3Loader);
    glBackend.Initialize();
    glBackend.BeginFrame(64, 64);
    glBackend.RenderDrawList(&drawList);
    glBackend.EndFrame();

    const bool esExtensionOk = g_fakeGL.baseVertexCalls == 1 &&
                               g_fakeGL.drawElementsCalls == 0 &&
                               g_fakeGL.pointerCalls == 0 &&
                               g_fakeGL.legacyExtensionsQueries == 0 &&
                               g_fakeGL.indexedExtensionsQueries > 0;
    if (!esExtensionOk) {
        glBackend.SetCustomLoader(nullptr);
        glBackend.Shutdown();
        return false;
    }

    // Desktop GL 3.3 reports GL_VERSION as "3.3.0" (no "OpenGL " prefix)
    // and keeps the native base-vertex path.
    g_fakeGL = {};
    g_fakeVersion = "3.3.0";
    g_fakeExtensionCount = 1;
    glBackend.SetShaderProfile(forge::ForgeShaderProfile::GLSL_330_Core);
    glBackend.SetCustomLoader(&FakeES3Loader);
    glBackend.Initialize();
    glBackend.BeginFrame(64, 64);
    glBackend.RenderDrawList(&drawList);
    glBackend.EndFrame();

    const bool desktopOk = g_fakeGL.baseVertexCalls == 1 &&
                           g_fakeGL.drawElementsCalls == 0 &&
                           g_fakeGL.pointerCalls == 0 &&
                           g_fakeGL.legacyExtensionsQueries == 0 &&
                           g_fakeGL.indexedExtensionsQueries > 0;
    glBackend.SetCustomLoader(nullptr);
    glBackend.Shutdown();
    return desktopOk;
}
#endif

#if defined(_WIN32) && defined(FORGE_HAS_DX11) && FORGE_HAS_DX11
FORGE_TEST(Backends_DX11_HardwareRenderAndReadback) {
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
        nullptr, 0, D3D11_SDK_VERSION,
        &device, &featureLevel, &context);
    if (FAILED(hr) || !device || !context) return false;

    D3D11_TEXTURE2D_DESC rtDesc{};
    rtDesc.Width = 64;
    rtDesc.Height = 64;
    rtDesc.MipLevels = 1;
    rtDesc.ArraySize = 1;
    rtDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rtDesc.SampleDesc.Count = 1;
    rtDesc.Usage = D3D11_USAGE_DEFAULT;
    rtDesc.BindFlags = D3D11_BIND_RENDER_TARGET;

    ID3D11Texture2D* rtTex = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    if (FAILED(device->CreateTexture2D(&rtDesc, nullptr, &rtTex)) || !rtTex) {
        context->Release();
        device->Release();
        return false;
    }
    if (FAILED(device->CreateRenderTargetView(rtTex, nullptr, &rtv)) || !rtv) {
        rtTex->Release();
        context->Release();
        device->Release();
        return false;
    }

    context->OMSetRenderTargets(1, &rtv, nullptr);

    forge::ForgeBackend_DX11 dxBackend;
    dxBackend.SetDevice(device, context);
    dxBackend.SetAutoClear(true, forge::ForgeColor(0.0f, 0.0f, 0.0f, 1.0f));
    dxBackend.SetDisplayScale(1.0f, 1.0f);
    dxBackend.SetMSDFParams(4.0f, 512.0f);
    if (!dxBackend.Initialize()) {
        rtv->Release();
        rtTex->Release();
        context->Release();
        device->Release();
        return false;
    }

    // Create RGBA and RGB textures (RGB tests 24->32 expansion path)
    uint8_t rgbaPixel[4] = { 255, 128, 64, 255 };
    uint8_t rgbPixel[3] = { 200, 100, 50 };
    uint64_t tRgba = dxBackend.CreateTexture(1, 1, rgbaPixel, true);
    uint64_t tRgb = dxBackend.CreateTexture(1, 1, rgbPixel, false);
    if (!tRgba || !tRgb) {
        if (tRgba) dxBackend.DestroyTexture(tRgba);
        if (tRgb) dxBackend.DestroyTexture(tRgb);
        dxBackend.Shutdown();
        rtv->Release();
        rtTex->Release();
        context->Release();
        device->Release();
        return false;
    }
    dxBackend.UpdateTexture(tRgba, 0, 0, 1, 1, rgbaPixel);

    forge::ForgeDrawList drawList;
    drawList.InitializeOwned(256, 512, 32, 64);
    // Solid opaque green rect covering center of 64x64 target (0xAABBGGRR -> R=0, G=255, B=0, A=255)
    drawList.AddRect(forge::ForgeVec2(16, 16), forge::ForgeVec2(48, 48), 0xFF00FF00u);

    dxBackend.BeginFrame(64, 64);
    dxBackend.RenderDrawList(&drawList);
    dxBackend.EndFrame();

    const auto& stats = dxBackend.GetBackendStats();
    bool ok = (stats.drawCallCount == 1 && stats.vertexCount == 4 && stats.indexCount == 6);

    // Read back via staging texture to verify actual HLSL shader output
    D3D11_TEXTURE2D_DESC stDesc = rtDesc;
    stDesc.Usage = D3D11_USAGE_STAGING;
    stDesc.BindFlags = 0;
    stDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* staging = nullptr;
    if (ok && SUCCEEDED(device->CreateTexture2D(&stDesc, nullptr, &staging)) && staging) {
        context->CopyResource(staging, rtTex);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
            const uint8_t* row = static_cast<const uint8_t*>(mapped.pData);
            const uint8_t* inside = row + 32 * mapped.RowPitch + 32 * 4;
            const uint8_t* outside = row + 4 * mapped.RowPitch + 4 * 4;
            if (!(inside[0] == 0 && inside[1] == 255 && inside[2] == 0 && inside[3] == 255)) ok = false;
            if (!(outside[0] == 0 && outside[1] == 0 && outside[2] == 0 && outside[3] == 255)) ok = false;
            context->Unmap(staging, 0);
        } else {
            ok = false;
        }
        staging->Release();
    } else {
        ok = false;
    }

    dxBackend.DestroyTexture(tRgba);
    dxBackend.DestroyTexture(tRgb);
    dxBackend.Shutdown();
    rtv->Release();
    rtTex->Release();
    context->Release();
    device->Release();
    return ok;
}
#endif

FORGE_TEST(Backends_VulkanPipelineLayoutValidation) {
    // Verify GLSL ES 3.00 and Vulkan GLSL 450 shader profiles are complete across all 4 specialized pipelines.
    for (size_t i = 0; i < static_cast<size_t>(forge::ForgePipelineType::Count); ++i) {
        auto pipe = static_cast<forge::ForgePipelineType>(i);
        forge::ForgeShaderSource esSrc = forge::ForgePipelines::GetShaderSource(pipe, forge::ForgeShaderProfile::GLSL_ES_300);
        if (!esSrc.vertexSource || !esSrc.fragmentSource) return false;
        if (std::strstr(esSrc.vertexSource, "#version 300 es") == nullptr) return false;
        if (std::strstr(esSrc.fragmentSource, "#version 300 es") == nullptr) return false;

        forge::ForgeShaderSource vkSrc = forge::ForgePipelines::GetShaderSource(pipe, forge::ForgeShaderProfile::Vulkan_GLSL_450);
        if (!vkSrc.vertexSource || !vkSrc.fragmentSource) return false;
        if (std::strstr(vkSrc.vertexSource, "#version 450") == nullptr) return false;
        if (std::strstr(vkSrc.fragmentSource, "#version 450") == nullptr) return false;
    }

#if defined(FORGE_HAS_VULKAN) && FORGE_HAS_VULKAN
    forge::ForgeBackend_Vulkan vkBackend;
    if (!vkBackend.Initialize()) return false;

    vkBackend.BeginFrame(1920, 1080);
    vkBackend.RenderDrawList(nullptr);
    vkBackend.EndFrame();

    uint64_t tex = vkBackend.CreateTexture(64, 64, nullptr);
    if (tex != 0) {
        vkBackend.UpdateTexture(tex, 0, 0, 32, 32, nullptr);
        vkBackend.DestroyTexture(tex);
    }

    vkBackend.Shutdown();
#endif
    return true;
}

FORGE_TEST(Backends_MetalAndDX11Validation) {
#if defined(__APPLE__) && defined(FORGE_HAS_METAL) && FORGE_HAS_METAL
    forge::ForgeBackend_Metal metalBackend;
    if (!metalBackend.Initialize()) return false;

    metalBackend.BeginFrame(1920, 1080);
    metalBackend.RenderDrawList(nullptr);
    metalBackend.EndFrame();

    uint64_t mTex = metalBackend.CreateTexture(128, 128, nullptr);
    if (mTex != 0) metalBackend.DestroyTexture(mTex);
    metalBackend.Shutdown();
#endif

#if defined(_WIN32) && defined(FORGE_HAS_DX11) && FORGE_HAS_DX11
    forge::ForgeBackend_DX11 dxBackend;
    if (!dxBackend.Initialize()) return false;

    dxBackend.BeginFrame(1920, 1080);
    dxBackend.RenderDrawList(nullptr);
    dxBackend.EndFrame();

    uint64_t dxTex = dxBackend.CreateTexture(128, 128, nullptr);
    if (dxTex != 0) dxBackend.DestroyTexture(dxTex);
    dxBackend.Shutdown();
#endif

    return true;
}

void RegisterBackendTests() {
    RegisterTest("Backends_NullBackendLifecycle", Test_Backends_NullBackendLifecycle);
    RegisterTest("Backends_CPUSoftwareRasterizer", Test_Backends_CPUSoftwareRasterizer);
#if !defined(FORGE_HAS_OPENGL) || FORGE_HAS_OPENGL
    RegisterTest("Backends_OpenGLAndESValidation", Test_Backends_OpenGLAndESValidation);
    RegisterTest("Backends_OpenGL_StateBackupAndCustomLoader", Test_Backends_OpenGL_StateBackupAndCustomLoader);
    RegisterTest("Backends_OpenGL_ES3BaseVertexFallback", Test_Backends_OpenGL_ES3BaseVertexFallback);
#endif
#if defined(_WIN32) && defined(FORGE_HAS_DX11) && FORGE_HAS_DX11
    RegisterTest("Backends_DX11_HardwareRenderAndReadback", Test_Backends_DX11_HardwareRenderAndReadback);
#endif
    RegisterTest("Backends_VulkanPipelineLayoutValidation", Test_Backends_VulkanPipelineLayoutValidation);
    RegisterTest("Backends_MetalAndDX11Validation", Test_Backends_MetalAndDX11Validation);
}
