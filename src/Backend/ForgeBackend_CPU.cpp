#include "ForgeUI/Backend/ForgeBackend_CPU.h"
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>

namespace forge {

ForgeBackend_CPU::ForgeBackend_CPU()
    : m_Framebuffer(nullptr)
    , m_Width(0)
    , m_Height(0)
    , m_Capacity(0) {}

ForgeBackend_CPU::~ForgeBackend_CPU() {
    Shutdown();
}

bool ForgeBackend_CPU::Initialize() {
    return true;
}

void ForgeBackend_CPU::Shutdown() {
    if (m_Framebuffer) {
        std::free(m_Framebuffer);
        m_Framebuffer = nullptr;
    }
    if (m_SceneCache) {
        std::free(m_SceneCache);
        m_SceneCache = nullptr;
    }
    m_Width = 0;
    m_Height = 0;
    m_Capacity = 0;
    m_SceneCapacity = 0;
    m_SceneCount = 0;
    m_AnimSlotCount = 0;
}

void ForgeBackend_CPU::BeginFrame(uint32_t displayWidth, uint32_t displayHeight) {
    m_Width = displayWidth;
    m_Height = displayHeight;
    uint32_t reqSize = displayWidth * displayHeight;

    if (reqSize > m_Capacity) {
        if (m_Framebuffer) {
            std::free(m_Framebuffer);
        }
        m_Framebuffer = static_cast<uint32_t*>(std::malloc(sizeof(uint32_t) * reqSize));
        m_Capacity = reqSize;
    }

    if (m_Framebuffer && reqSize > 0) {
        std::memset(m_Framebuffer, 0, sizeof(uint32_t) * reqSize);
    }
}

void ForgeBackend_CPU::RenderDrawList(const ForgeDrawList* drawList) {
    if (!drawList || !m_Framebuffer) return;

    const ForgeDrawVertex* vertices = drawList->GetVertices();
    const uint16_t* indices = drawList->GetIndices();
    const ForgeDrawCmd* commands = drawList->GetCommands();
    uint32_t cmdCount = drawList->GetCommandCount();

    for (uint32_t c = 0; c < cmdCount; ++c) {
        const ForgeDrawCmd& cmd = commands[c];
        if (cmd.reserved != 0) {
            drawList->InvokeCallback(cmd);
            continue;
        }
        for (uint32_t i = 0; i < cmd.elemCount; i += 6) {
            uint32_t i0 = cmd.baseVertex + indices[cmd.elemOffset + i + 0];
            uint32_t i1 = cmd.baseVertex + indices[cmd.elemOffset + i + 1];
            uint32_t i2 = cmd.baseVertex + indices[cmd.elemOffset + i + 2];
            uint32_t i5 = cmd.baseVertex + indices[cmd.elemOffset + i + 5];

            const ForgeDrawVertex& v0 = vertices[i0];
            const ForgeDrawVertex& v1 = vertices[i1];
            const ForgeDrawVertex& v2 = vertices[i2];
            const ForgeDrawVertex& v3 = vertices[i5];

            float vxMin = std::min(std::min(v0.pos.x, v1.pos.x), std::min(v2.pos.x, v3.pos.x));
            float vyMin = std::min(std::min(v0.pos.y, v1.pos.y), std::min(v2.pos.y, v3.pos.y));
            float vxMax = std::max(std::max(v0.pos.x, v1.pos.x), std::max(v2.pos.x, v3.pos.x));
            float vyMax = std::max(std::max(v0.pos.y, v1.pos.y), std::max(v2.pos.y, v3.pos.y));

            int minX = std::max(0, static_cast<int>(vxMin));
            int minY = std::max(0, static_cast<int>(vyMin));
            int maxX = std::min(static_cast<int>(m_Width), static_cast<int>(vxMax));
            int maxY = std::min(static_cast<int>(m_Height), static_cast<int>(vyMax));

            const ForgeVec4 clip = drawList->GetClipRect(cmd.clipBase + (v0.clipIndex & 0x7Fu));
            float cx0 = clip.x;
            float cy0 = clip.y;
            float cx1 = clip.z;
            float cy1 = clip.w;

            int clipMinX = cx0 > 0.0f ? static_cast<int>(cx0) : 0;
            int clipMinY = cy0 > 0.0f ? static_cast<int>(cy0) : 0;
            int clipMaxX = cx1 < static_cast<float>(m_Width) ? static_cast<int>(cx1) : static_cast<int>(m_Width);
            int clipMaxY = cy1 < static_cast<float>(m_Height) ? static_cast<int>(cy1) : static_cast<int>(m_Height);

            minX = std::max(minX, clipMinX);
            minY = std::max(minY, clipMinY);
            maxX = std::min(maxX, clipMaxX);
            maxY = std::min(maxY, clipMaxY);

            uint32_t col = v0.color;
            const uint32_t shapeType = (v0.shapePacked >> 16u) & 0xFu;

            if (shapeType == static_cast<uint32_t>(ForgeShapeType::RadialMask)) {
                constexpr float kTwoPi = 6.28318530717958647692f;
                const float outerR = static_cast<float>(v0.halfSizeQ & 0xFFFFu) * 0.25f;
                const float progress = static_cast<float>(v0.shapePacked & 0xFFu) / 255.0f;
                const float innerFrac = static_cast<float>((v0.shapePacked >> 8u) & 0xFFu) / 255.0f;
                const float innerR = outerR * innerFrac;
                const bool cw = ((v0.shapePacked >> 20u) & 1u) != 0u;
                const bool inv = ((v0.shapePacked >> 20u) & 2u) != 0u;
                const float startAngle = (static_cast<float>((v0.shapePacked >> 24u) & 0xFFu) / 255.0f) * kTwoPi;
                const float centerX = (vxMin + vxMax) * 0.5f;
                const float centerY = (vyMin + vyMax) * 0.5f;

                for (int y = minY; y < maxY; ++y) {
                    uint32_t* row = &m_Framebuffer[y * m_Width];
                    const float dy = (static_cast<float>(y) + 0.5f) - centerY;
                    for (int x = minX; x < maxX; ++x) {
                        const float dx = (static_cast<float>(x) + 0.5f) - centerX;
                        const float d = std::sqrt(dx * dx + dy * dy);
                        if (d > outerR || d < innerR) continue;
                        if (progress < 0.999f) {
                            const float ang = std::atan2(dy, dx);
                            float rel = cw ? (ang - startAngle) : (startAngle - ang);
                            rel = rel / kTwoPi;
                            rel = rel - std::floor(rel);
                            const bool inside = inv ? (rel >= progress) : (rel <= progress);
                            if (!inside) continue;
                        }
                        row[x] = col;
                    }
                }
            } else {
                for (int y = minY; y < maxY; ++y) {
                    uint32_t* row = &m_Framebuffer[y * m_Width];
                    for (int x = minX; x < maxX; ++x) {
                        row[x] = col;
                    }
                }
            }
        }
    }
}

void ForgeBackend_CPU::EndFrame() {}

void ForgeBackend_CPU::SyncSceneBuffer(const ForgeGpuPrimitive* data, uint32_t count,
                                       const ForgeDirtyRange* dirtyRanges, uint32_t rangeCount) {
    if (!data || count == 0) {
        m_SceneCount = 0;
        return;
    }
    if (count > m_SceneCapacity) {
        uint32_t nextCap = m_SceneCapacity ? m_SceneCapacity : 256u;
        while (nextCap < count) nextCap *= 2u;
        auto* nextMem = static_cast<ForgeGpuPrimitive*>(std::malloc(static_cast<size_t>(nextCap) * sizeof(ForgeGpuPrimitive)));
        if (!nextMem) return;
        std::memset(nextMem, 0, static_cast<size_t>(nextCap) * sizeof(ForgeGpuPrimitive));
        std::memcpy(nextMem, data, static_cast<size_t>(count) * sizeof(ForgeGpuPrimitive));
        std::free(m_SceneCache);
        m_SceneCache = nextMem;
        m_SceneCapacity = nextCap;
        m_SceneCount = count;
        return;
    }
    m_SceneCount = count;
    if (dirtyRanges && rangeCount > 0) {
        for (uint32_t i = 0; i < rangeCount; ++i) {
            uint32_t first = dirtyRanges[i].first;
            uint32_t cnt = dirtyRanges[i].count;
            if (first >= count) continue;
            if (first + cnt > count) cnt = count - first;
            std::memcpy(m_SceneCache + first, data + first, static_cast<size_t>(cnt) * sizeof(ForgeGpuPrimitive));
        }
    } else {
        std::memcpy(m_SceneCache, data, static_cast<size_t>(count) * sizeof(ForgeGpuPrimitive));
    }
}

void ForgeBackend_CPU::SyncGpuAnimSlots(const void* slots, uint32_t slotCount) {
    if (!slots || slotCount == 0) {
        m_AnimSlotCount = 0;
        return;
    }
    uint32_t n = slotCount > FORGE_MAX_GPU_ANIMS ? FORGE_MAX_GPU_ANIMS : slotCount;
    std::memcpy(m_AnimSlots, slots, static_cast<size_t>(n) * sizeof(ForgeGpuAnimSlot));
    m_AnimSlotCount = n;
}

void ForgeBackend_CPU::RenderSceneBuffer(uint32_t count) {
    if (!m_Framebuffer || !m_SceneCache || count == 0) return;
    uint32_t n = count < m_SceneCount ? count : m_SceneCount;

    for (uint32_t i = 0; i < n; ++i) {
        const ForgeGpuPrimitive& p = m_SceneCache[i];
        float px = p.x, py = p.y, pw = p.w, ph = p.h;
        if (pw <= 0.0f || ph <= 0.0f) continue;

        uint32_t col = p.colorRGBA;
        uint32_t shapePacked = p.shapePacked;

        const uint16_t animSlot = p.GetAnimSlot();
        if (animSlot > 0 && animSlot <= m_AnimSlotCount) {
            const ForgeGpuAnimSlot& s = m_AnimSlots[animSlot - 1];
            if (s.curveType != 0) {
                const float f = ForgeGpuAnimTable::EvaluateFactor(s, m_GpuTime);
                float val[4];
                for (int k = 0; k < 4; ++k) {
                    val[k] = s.startValue[k] + (s.targetValue[k] - s.startValue[k]) * f;
                }
                const auto field = static_cast<ForgeGpuAnimField>(s.targetField);
                if (field == ForgeGpuAnimField::Opacity) {
                    float a = std::max(0.0f, std::min(1.0f, val[0]));
                    uint32_t a8 = static_cast<uint32_t>(a * 255.0f + 0.5f);
                    col = (col & 0x00FFFFFFu) | (a8 << 24);
                } else if (field == ForgeGpuAnimField::Color) {
                    col = ForgeColor(val[0], val[1], val[2], val[3]).ToRGBA8();
                } else if (field == ForgeGpuAnimField::WidthFrac) {
                    pw *= std::max(0.0f, std::min(1.0f, val[0]));
                } else if (field == ForgeGpuAnimField::RadialProgress) {
                    float pr = std::max(0.0f, std::min(1.0f, val[0]));
                    uint32_t prQ = static_cast<uint32_t>(pr * 255.0f + 0.5f);
                    shapePacked = (shapePacked & 0xFFFFFF00u) | (prQ & 0xFFu);
                } else if (field == ForgeGpuAnimField::OffsetXY) {
                    px += val[0];
                    py += val[1];
                }
            }
        }

        if (((col >> 24) & 0xFFu) == 0 || pw <= 0.0f || ph <= 0.0f) continue;

        int minX = std::max(0, static_cast<int>(px));
        int minY = std::max(0, static_cast<int>(py));
        int maxX = std::min(static_cast<int>(m_Width), static_cast<int>(px + pw));
        int maxY = std::min(static_cast<int>(m_Height), static_cast<int>(py + ph));

        const uint32_t shapeType = (shapePacked >> 16u) & 0xFu;
        if (shapeType == static_cast<uint32_t>(ForgeShapeType::RadialMask)) {
            constexpr float kTwoPi = 6.28318530717958647692f;
            const float outerR = pw * 0.5f;
            const float progress = static_cast<float>(shapePacked & 0xFFu) / 255.0f;
            const float innerFrac = static_cast<float>((shapePacked >> 8u) & 0xFFu) / 255.0f;
            const float innerR = outerR * innerFrac;
            const bool cw = ((shapePacked >> 20u) & 1u) != 0u;
            const bool inv = ((shapePacked >> 20u) & 2u) != 0u;
            const float startAngle = (static_cast<float>((shapePacked >> 24u) & 0xFFu) / 255.0f) * kTwoPi;
            const float centerX = px + pw * 0.5f;
            const float centerY = py + ph * 0.5f;

            for (int y = minY; y < maxY; ++y) {
                uint32_t* row = &m_Framebuffer[y * m_Width];
                const float dy = (static_cast<float>(y) + 0.5f) - centerY;
                for (int x = minX; x < maxX; ++x) {
                    const float dx = (static_cast<float>(x) + 0.5f) - centerX;
                    const float d = std::sqrt(dx * dx + dy * dy);
                    if (d > outerR || d < innerR) continue;
                    if (progress < 0.999f) {
                        const float ang = std::atan2(dy, dx);
                        float rel = cw ? (ang - startAngle) : (startAngle - ang);
                        rel = rel / kTwoPi;
                        rel = rel - std::floor(rel);
                        const bool inside = inv ? (rel >= progress) : (rel <= progress);
                        if (!inside) continue;
                    }
                    row[x] = col;
                }
            }
        } else {
            for (int y = minY; y < maxY; ++y) {
                uint32_t* row = &m_Framebuffer[y * m_Width];
                for (int x = minX; x < maxX; ++x) {
                    row[x] = col;
                }
            }
        }
    }
}

uint64_t ForgeBackend_CPU::CreateTexture(uint32_t width, uint32_t height, const uint8_t* pixels, bool isRGBA) {
    (void)width; (void)height; (void)pixels; (void)isRGBA;
    static uint64_t s_Counter = 1;
    return s_Counter++;
}

void ForgeBackend_CPU::UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const uint8_t* pixels) {
    (void)handle; (void)x; (void)y; (void)width; (void)height; (void)pixels;
}

void ForgeBackend_CPU::DestroyTexture(uint64_t handle) {
    (void)handle;
}

}
