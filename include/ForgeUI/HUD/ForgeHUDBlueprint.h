#pragma once

#include "../Core/ForgeTypes.h"
#include "../Core/ForgeID.h"
#include <cstdint>
#include <cstddef>
#include <string_view>

namespace forge {

class ForgeContext;

inline constexpr size_t FORGE_MAX_HUD_NODES = 128;
inline constexpr size_t FORGE_MAX_HUD_BINDINGS = 64;

enum class ForgeHUDNodeType : uint8_t {
    Panel = 0,
    Row,
    Column,
    Label,
    ProgressBar,
    RadialGauge,
    NineSlice,
    Spacer
};

struct ForgeHUDNodeDesc {
    ForgeID id = FORGE_INVALID_ID;
    int32_t parentIndex = -1;
    int32_t firstChild = -1;
    int32_t nextSibling = -1;
    ForgeHUDNodeType type = ForgeHUDNodeType::Panel;
    bool staticCache = false;
    bool hasBg = false;
    bool hasBorder = false;
    bool hasColor = false;
    bool hasPos = false;
    float posX = 0.0f;
    float posY = 0.0f;
    float fontSize = 14.0f;
    float progressMin = 0.0f;
    float progressMax = 1.0f;
    float innerRadius = 0.0f;
    ForgeLayoutConfig layout{};
    ForgeStyleConfig style{};
    ForgeColor color{1.0f, 1.0f, 1.0f, 1.0f};
    ForgeVec4 sliceBorderPx{8.0f, 8.0f, 8.0f, 8.0f};
    ForgeVec4 sliceBorderUV{0.25f, 0.25f, 0.25f, 0.25f};
    char name[64]{};
    char parentName[64]{};
    char text[128]{};
    char bindKey[64]{};
    char bindMaxKey[64]{};
};

class ForgeHUDBindings {
public:
    ForgeHUDBindings() noexcept = default;

    void Clear() noexcept;
    void SetFloat(std::string_view key, float value) noexcept;
    void SetInt(std::string_view key, int32_t value) noexcept;
    void SetBool(std::string_view key, bool value) noexcept;
    void SetText(std::string_view key, std::string_view value) noexcept;
    void SetColor(std::string_view key, const ForgeColor& color) noexcept;
    void SetTexture(std::string_view key, uint64_t handle) noexcept;

    bool TryGetFloat(std::string_view key, float& outValue) const noexcept;
    bool TryGetText(std::string_view key, char* outBuf, size_t outCap) const noexcept;
    bool TryGetColor(std::string_view key, ForgeColor& outColor) const noexcept;
    bool TryGetTexture(std::string_view key, uint64_t& outHandle) const noexcept;

    uint64_t ComputeSubtreeHash(const char* key) const noexcept;

private:
    enum class EntryKind : uint8_t { Empty = 0, Float, Int, Bool, Text, Color, Texture };

    struct Entry {
        ForgeID keyHash = FORGE_INVALID_ID;
        EntryKind kind = EntryKind::Empty;
        float floatVal = 0.0f;
        int32_t intVal = 0;
        bool boolVal = false;
        uint64_t texHandle = 0;
        ForgeColor colorVal{1.0f, 1.0f, 1.0f, 1.0f};
        char key[64]{};
        char text[64]{};
    };

    Entry* FindOrCreate(std::string_view key) noexcept;
    const Entry* Find(std::string_view key) const noexcept;

    Entry m_entries[FORGE_MAX_HUD_BINDINGS]{};
    size_t m_count = 0;
};

class ForgeHUDBlueprint {
public:
    ForgeHUDBlueprint() noexcept = default;

    bool LoadFromMemory(std::string_view iniText) noexcept;
    bool LoadFromFile(const char* path) noexcept;
    bool ReloadIfChanged() noexcept;
    void Clear() noexcept;

    void Render(ForgeContext* ctx, const ForgeHUDBindings& bindings) const noexcept;

    size_t GetNodeCount() const noexcept { return m_nodeCount; }
    const ForgeHUDNodeDesc* GetNode(size_t index) const noexcept {
        return (index < m_nodeCount) ? &m_nodes[index] : nullptr;
    }
    const ForgeHUDNodeDesc* FindNode(std::string_view name) const noexcept;

    const char* GetLastError() const noexcept { return m_error; }
    int32_t GetErrorLine() const noexcept { return m_errorLine; }
    const char* GetSourcePath() const noexcept { return m_filePath; }

private:
    void SetError(int32_t line, const char* msg) noexcept;
    bool ResolveHierarchy() noexcept;
    void RenderNode(size_t idx, float x, float y, float availW, float availH,
                    ForgeContext* ctx, const ForgeHUDBindings& bindings) const noexcept;
    void FormatText(std::string_view tmpl, const ForgeHUDBindings& bindings, char* outBuf, size_t outCap) const noexcept;
    uint64_t HashNodeSubtree(size_t idx, const ForgeHUDBindings& bindings) const noexcept;

    ForgeHUDNodeDesc m_nodes[FORGE_MAX_HUD_NODES]{};
    size_t m_nodeCount = 0;
    char m_filePath[260]{};
    uint64_t m_lastWriteStamp = 0;
    char m_error[160]{};
    int32_t m_errorLine = 0;
};

} // namespace forge
