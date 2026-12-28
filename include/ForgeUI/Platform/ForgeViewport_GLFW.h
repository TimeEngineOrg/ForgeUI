#pragma once

#include "../Render/IForgeViewportBackend.h"
#include "../Render/ForgeViewportManager.h"

#if defined(FORGE_HAS_OPENGL) && FORGE_HAS_OPENGL
#include "../Backend/ForgeBackend_OpenGL.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>

namespace forge {

struct ForgeViewportGLFWConfig {
    int glMajor = 3;
    int glMinor = 3;
    int minWidth = 220;
    int minHeight = 140;
    int swapInterval = 0;
    float msdfPxRange = 4.0f;
    float msdfAtlasSize = 256.0f;
    ForgeColor clearColor = ForgeColor(0.039f, 0.051f, 0.078f, 1.0f);
};

// Concrete GLFW + OpenGL 3.3 Core secondary OS window backend implementing IForgeViewportBackend.
// Header-only and intentionally NOT compiled into ForgeUI.lib so non-OpenGL builds remain leak-free.
class ForgeViewportBackend_GLFW final : public IForgeViewportBackend {
public:
    static constexpr size_t MAX_SECONDARY_VIEWPORTS = FORGE_MAX_VIEWPORTS;

    ForgeViewportBackend_GLFW() = default;
    ~ForgeViewportBackend_GLFW() override { Shutdown(); }

    void Initialize(GLFWwindow* mainWindow, const ForgeViewportGLFWConfig& config) noexcept {
        m_mainWindow = mainWindow;
        m_config = config;
    }

    void Initialize(GLFWwindow* mainWindow, float msdfPxRange = 4.0f, float msdfAtlasSize = 256.0f,
                    const ForgeColor& clearColor = ForgeColor(0.039f, 0.051f, 0.078f, 1.0f)) noexcept {
        ForgeViewportGLFWConfig cfg;
        cfg.msdfPxRange = msdfPxRange;
        cfg.msdfAtlasSize = msdfAtlasSize;
        cfg.clearColor = clearColor;
        Initialize(mainWindow, cfg);
    }

    void Shutdown() noexcept {
        for (auto& s : m_slots) {
            if (s.active) {
                DestroySlot(s);
            }
        }
        m_mainWindow = nullptr;
    }

    bool CreateViewport(const ForgeViewportDesc& desc) override {
        if (!m_mainWindow || desc.id == FORGE_MAIN_VIEWPORT_ID) return false;
        if (FindSlot(desc.id)) return true;

        Slot* slot = nullptr;
        for (auto& s : m_slots) {
            if (!s.active) { slot = &s; break; }
        }
        if (!slot) return false;

        GLFWwindow* prevCtx = glfwGetCurrentContext();

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, m_config.glMajor);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, m_config.glMinor);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
        glfwWindowHint(GLFW_DECORATED, desc.decorated ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUSED, desc.focused ? GLFW_TRUE : GLFW_FALSE);

        const int w = std::max(m_config.minWidth, static_cast<int>(std::round(desc.size.x)));
        const int h = std::max(m_config.minHeight, static_cast<int>(std::round(desc.size.y)));
        GLFWwindow* win = glfwCreateWindow(w, h, desc.title ? desc.title : "ForgeUI Viewport", nullptr, m_mainWindow);
        if (!win) {
            if (prevCtx) glfwMakeContextCurrent(prevCtx);
            return false;
        }

        glfwSetWindowPos(win, static_cast<int>(std::round(desc.pos.x)), static_cast<int>(std::round(desc.pos.y)));

        glfwMakeContextCurrent(win);
        glfwSwapInterval(m_config.swapInterval);

        slot->backend.SetCustomLoader(reinterpret_cast<ForgeGLLoaderFunc>(glfwGetProcAddress));
        if (!slot->backend.Initialize()) {
            glfwDestroyWindow(win);
            if (prevCtx) glfwMakeContextCurrent(prevCtx);
            return false;
        }
        slot->backend.SetAutoClear(true, m_config.clearColor);
        slot->backend.SetMSDFParams(m_config.msdfPxRange, m_config.msdfAtlasSize);

        float sx = 1.0f, sy = 1.0f;
        glfwGetWindowContentScale(win, &sx, &sy);
        slot->dpiScale = ForgeVec2(sx > 0.0f ? sx : 1.0f, sy > 0.0f ? sy : 1.0f);
        slot->id = desc.id;
        slot->window = win;
        slot->active = true;

        if (prevCtx) glfwMakeContextCurrent(prevCtx);
        return true;
    }

    void DestroyViewport(ForgeViewportID id) override {
        if (auto* slot = FindSlot(id)) {
            DestroySlot(*slot);
        }
    }

    void SetViewportPos(ForgeViewportID id, const ForgeVec2& pos) override {
        if (auto* slot = FindSlot(id); slot && slot->window) {
            glfwSetWindowPos(slot->window, static_cast<int>(std::round(pos.x)), static_cast<int>(std::round(pos.y)));
        }
    }

    void SetViewportSize(ForgeViewportID id, const ForgeVec2& size) override {
        if (auto* slot = FindSlot(id); slot && slot->window) {
            const int w = std::max(m_config.minWidth, static_cast<int>(std::round(size.x)));
            const int h = std::max(m_config.minHeight, static_cast<int>(std::round(size.y)));
            glfwSetWindowSize(slot->window, w, h);
        }
    }

    void FocusViewport(ForgeViewportID id) override {
        if (auto* slot = FindSlot(id); slot && slot->window) {
            glfwFocusWindow(slot->window);
        }
    }

    void RenderViewport(ForgeViewportID id, const ForgeDrawList* drawList) override {
        auto* slot = FindSlot(id);
        if (!slot || !slot->window || !drawList) return;

        GLFWwindow* prevCtx = glfwGetCurrentContext();
        glfwMakeContextCurrent(slot->window);

        int winW = 0, winH = 0, fbW = 0, fbH = 0;
        glfwGetWindowSize(slot->window, &winW, &winH);
        glfwGetFramebufferSize(slot->window, &fbW, &fbH);
        if (fbW > 0 && fbH > 0) {
            const float dpiX = (winW > 0) ? (static_cast<float>(fbW) / static_cast<float>(winW)) : 1.0f;
            const float dpiY = (winH > 0) ? (static_cast<float>(fbH) / static_cast<float>(winH)) : 1.0f;
            slot->dpiScale = ForgeVec2(dpiX, dpiY);
            glViewport(0, 0, fbW, fbH);
            glClearColor(m_config.clearColor.r, m_config.clearColor.g, m_config.clearColor.b, m_config.clearColor.a);
            glClear(GL_COLOR_BUFFER_BIT);
            slot->backend.SetDisplayScale(dpiX, dpiY);
            slot->backend.BeginFrame(static_cast<uint32_t>(fbW), static_cast<uint32_t>(fbH));
            slot->backend.RenderDrawList(drawList);
            slot->backend.EndFrame();
        }

        if (prevCtx) glfwMakeContextCurrent(prevCtx);
    }

    void SwapViewportBuffers(ForgeViewportID id) override {
        if (auto* slot = FindSlot(id); slot && slot->window) {
            glfwSwapBuffers(slot->window);
        }
    }

    GLFWwindow* GetGLFWWindow(ForgeViewportID id) const noexcept {
        if (auto* slot = FindSlotConst(id)) return slot->window;
        return nullptr;
    }

    ForgeVec2 GetWindowScreenPos(ForgeViewportID id) const noexcept {
        if (auto* slot = FindSlotConst(id); slot && slot->window) {
            int x = 0, y = 0;
            glfwGetWindowPos(slot->window, &x, &y);
            return ForgeVec2(static_cast<float>(x), static_cast<float>(y));
        }
        return ForgeVec2(0.0f, 0.0f);
    }

    ForgeVec2 GetWindowLogicalSize(ForgeViewportID id) const noexcept {
        if (auto* slot = FindSlotConst(id); slot && slot->window) {
            int w = 0, h = 0;
            glfwGetWindowSize(slot->window, &w, &h);
            return ForgeVec2(static_cast<float>(w), static_cast<float>(h));
        }
        return ForgeVec2(0.0f, 0.0f);
    }

    ForgeVec2 GetMonitorContentScale(ForgeViewportID id) const noexcept {
        if (auto* slot = FindSlotConst(id); slot && slot->window) {
            float sx = 1.0f, sy = 1.0f;
            glfwGetWindowContentScale(slot->window, &sx, &sy);
            return ForgeVec2(sx > 0.0f ? sx : 1.0f, sy > 0.0f ? sy : 1.0f);
        }
        return ForgeVec2(1.0f, 1.0f);
    }

    bool ShouldClose(ForgeViewportID id) const noexcept {
        if (auto* slot = FindSlotConst(id); slot && slot->window) {
            return glfwWindowShouldClose(slot->window) != 0;
        }
        return false;
    }

private:
    struct Slot {
        ForgeViewportID id = FORGE_MAIN_VIEWPORT_ID;
        GLFWwindow* window = nullptr;
        ForgeBackend_OpenGL backend;
        ForgeVec2 dpiScale = {1.0f, 1.0f};
        bool active = false;
    };

    Slot* FindSlot(ForgeViewportID id) noexcept {
        for (auto& s : m_slots) {
            if (s.active && s.id == id) return &s;
        }
        return nullptr;
    }

    const Slot* FindSlotConst(ForgeViewportID id) const noexcept {
        for (const auto& s : m_slots) {
            if (s.active && s.id == id) return &s;
        }
        return nullptr;
    }

    void DestroySlot(Slot& s) noexcept {
        if (s.window) {
            GLFWwindow* prevCtx = glfwGetCurrentContext();
            glfwMakeContextCurrent(s.window);
            s.backend.Shutdown();
            if (prevCtx && prevCtx != s.window) {
                glfwMakeContextCurrent(prevCtx);
            } else if (m_mainWindow && m_mainWindow != s.window) {
                glfwMakeContextCurrent(m_mainWindow);
            }
            glfwDestroyWindow(s.window);
            s.window = nullptr;
        }
        s.id = FORGE_MAIN_VIEWPORT_ID;
        s.active = false;
    }

    GLFWwindow* m_mainWindow = nullptr;
    ForgeViewportGLFWConfig m_config{};
    Slot m_slots[MAX_SECONDARY_VIEWPORTS]{};
};

} // namespace forge
#endif // FORGE_HAS_OPENGL
