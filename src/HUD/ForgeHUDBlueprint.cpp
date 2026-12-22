#include "ForgeUI/HUD/ForgeHUDBlueprint.h"
#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Render/ForgeDrawCache.h"
#include "ForgeUI/Render/ForgeDrawList.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <algorithm>
#include <sys/stat.h>

namespace forge {

namespace {

static void CopyStr(char* dst, size_t cap, std::string_view src) noexcept {
    if (!dst || cap == 0) return;
    const size_t n = std::min(src.size(), cap - 1);
    if (n > 0) std::memcpy(dst, src.data(), n);
    dst[n] = '\0';
}

static std::string_view Trim(std::string_view sv) noexcept {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) sv.remove_suffix(1);
    return sv;
}

static bool EqualsCI(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

static bool ParseFloatStrict(std::string_view sv, float& out) noexcept {
    sv = Trim(sv);
    if (sv.empty() || sv.size() >= 64) return false;
    char buf[64];
    CopyStr(buf, sizeof(buf), sv);
    char* end = nullptr;
    out = std::strtof(buf, &end);
    return end && *end == '\0';
}

static bool ParseBoolStrict(std::string_view sv, bool& out) noexcept {
    sv = Trim(sv);
    if (EqualsCI(sv, "true") || sv == "1" || EqualsCI(sv, "yes")) { out = true; return true; }
    if (EqualsCI(sv, "false") || sv == "0" || EqualsCI(sv, "no")) { out = false; return true; }
    return false;
}

static bool ParseColorHex(std::string_view sv, ForgeColor& out) noexcept {
    sv = Trim(sv);
    if (sv.empty() || sv[0] != '#') return false;
    sv.remove_prefix(1);
    if (sv.size() != 6 && sv.size() != 8) return false;
    uint32_t val = 0;
    for (char ch : sv) {
        val <<= 4;
        if (ch >= '0' && ch <= '9') val |= static_cast<uint32_t>(ch - '0');
        else if (ch >= 'a' && ch <= 'f') val |= static_cast<uint32_t>(ch - 'a' + 10);
        else if (ch >= 'A' && ch <= 'F') val |= static_cast<uint32_t>(ch - 'A' + 10);
        else return false;
    }
    if (sv.size() == 6) {
        val = (val << 8) | 0xFFu;
    }
    out = ForgeColor::FromHex(val);
    return true;
}

static bool ParseVec4Strict(std::string_view sv, ForgeVec4& out) noexcept {
    float parts[4]{};
    int count = 0;
    while (!sv.empty() && count < 4) {
        size_t comma = sv.find(',');
        std::string_view tok = (comma == std::string_view::npos) ? sv : sv.substr(0, comma);
        if (!ParseFloatStrict(tok, parts[count++])) return false;
        if (comma == std::string_view::npos) break;
        sv.remove_prefix(comma + 1);
    }
    if (count == 1) {
        out = ForgeVec4(parts[0], parts[0], parts[0], parts[0]);
        return true;
    }
    if (count == 4) {
        out = ForgeVec4(parts[0], parts[1], parts[2], parts[3]);
        return true;
    }
    return false;
}

static bool ParseDimension(std::string_view sv, ForgeDimension& out) noexcept {
    sv = Trim(sv);
    if (EqualsCI(sv, "fit")) { out = ForgeDimension::Fit(); return true; }
    if (EqualsCI(sv, "grow")) { out = ForgeDimension::Grow(1.0f); return true; }
    if (sv.size() > 2 && EqualsCI(sv.substr(sv.size() - 2), "px")) {
        float v = 0.0f;
        if (!ParseFloatStrict(sv.substr(0, sv.size() - 2), v)) return false;
        out = ForgeDimension::Px(v);
        return true;
    }
    if (sv.size() > 1 && sv.back() == '%') {
        float v = 0.0f;
        if (!ParseFloatStrict(sv.substr(0, sv.size() - 1), v)) return false;
        out = ForgeDimension::Pct(v);
        return true;
    }
    float v = 0.0f;
    if (!ParseFloatStrict(sv, v)) return false;
    out = ForgeDimension::Px(v);
    return true;
}

static bool ParseNodeType(std::string_view sv, ForgeHUDNodeType& out) noexcept {
    sv = Trim(sv);
    if (EqualsCI(sv, "panel"))        { out = ForgeHUDNodeType::Panel; return true; }
    if (EqualsCI(sv, "row"))          { out = ForgeHUDNodeType::Row; return true; }
    if (EqualsCI(sv, "column"))       { out = ForgeHUDNodeType::Column; return true; }
    if (EqualsCI(sv, "label"))        { out = ForgeHUDNodeType::Label; return true; }
    if (EqualsCI(sv, "progress_bar")) { out = ForgeHUDNodeType::ProgressBar; return true; }
    if (EqualsCI(sv, "radial_gauge")) { out = ForgeHUDNodeType::RadialGauge; return true; }
    if (EqualsCI(sv, "nine_slice"))   { out = ForgeHUDNodeType::NineSlice; return true; }
    if (EqualsCI(sv, "spacer"))       { out = ForgeHUDNodeType::Spacer; return true; }
    return false;
}

static uint64_t GetFileWriteStamp(const char* path) noexcept {
    if (!path || !path[0]) return 0;
    struct stat st{};
    if (stat(path, &st) != 0) return 0;
    return static_cast<uint64_t>(st.st_mtime) ^ (static_cast<uint64_t>(st.st_size) << 32);
}

static inline uint64_t Mix64(uint64_t h, uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    x = x ^ (x >> 31);
    return h ^ (x + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2));
}

} // namespace

// -----------------------------------------------------------------------------
// ForgeHUDBindings
// -----------------------------------------------------------------------------

void ForgeHUDBindings::Clear() noexcept {
    for (size_t i = 0; i < FORGE_MAX_HUD_BINDINGS; ++i) {
        m_entries[i] = {};
    }
    m_count = 0;
}

ForgeHUDBindings::Entry* ForgeHUDBindings::FindOrCreate(std::string_view key) noexcept {
    if (key.empty()) return nullptr;
    const ForgeID h = HashString(key);
    for (size_t i = 0; i < m_count; ++i) {
        if (m_entries[i].keyHash == h && std::string_view(m_entries[i].key) == key) {
            return &m_entries[i];
        }
    }
    if (m_count >= FORGE_MAX_HUD_BINDINGS) return nullptr;
    Entry& e = m_entries[m_count++];
    e = {};
    e.keyHash = h;
    CopyStr(e.key, sizeof(e.key), key);
    return &e;
}

const ForgeHUDBindings::Entry* ForgeHUDBindings::Find(std::string_view key) const noexcept {
    if (key.empty()) return nullptr;
    const ForgeID h = HashString(key);
    for (size_t i = 0; i < m_count; ++i) {
        if (m_entries[i].keyHash == h && std::string_view(m_entries[i].key) == key) {
            return &m_entries[i];
        }
    }
    return nullptr;
}

void ForgeHUDBindings::SetFloat(std::string_view key, float value) noexcept {
    Entry* e = FindOrCreate(key);
    if (!e) return;
    e->kind = EntryKind::Float;
    e->floatVal = value;
}

void ForgeHUDBindings::SetInt(std::string_view key, int32_t value) noexcept {
    Entry* e = FindOrCreate(key);
    if (!e) return;
    e->kind = EntryKind::Int;
    e->intVal = value;
    e->floatVal = static_cast<float>(value);
}

void ForgeHUDBindings::SetBool(std::string_view key, bool value) noexcept {
    Entry* e = FindOrCreate(key);
    if (!e) return;
    e->kind = EntryKind::Bool;
    e->boolVal = value;
    e->floatVal = value ? 1.0f : 0.0f;
}

void ForgeHUDBindings::SetText(std::string_view key, std::string_view value) noexcept {
    Entry* e = FindOrCreate(key);
    if (!e) return;
    e->kind = EntryKind::Text;
    CopyStr(e->text, sizeof(e->text), value);
}

void ForgeHUDBindings::SetColor(std::string_view key, const ForgeColor& color) noexcept {
    Entry* e = FindOrCreate(key);
    if (!e) return;
    e->kind = EntryKind::Color;
    e->colorVal = color;
}

void ForgeHUDBindings::SetTexture(std::string_view key, uint64_t handle) noexcept {
    Entry* e = FindOrCreate(key);
    if (!e) return;
    e->kind = EntryKind::Texture;
    e->texHandle = handle;
}

bool ForgeHUDBindings::TryGetFloat(std::string_view key, float& outValue) const noexcept {
    const Entry* e = Find(key);
    if (!e) return false;
    if (e->kind == EntryKind::Float || e->kind == EntryKind::Int || e->kind == EntryKind::Bool) {
        outValue = e->floatVal;
        return true;
    }
    return false;
}

bool ForgeHUDBindings::TryGetText(std::string_view key, char* outBuf, size_t outCap) const noexcept {
    if (!outBuf || outCap == 0) return false;
    const Entry* e = Find(key);
    if (!e) return false;
    switch (e->kind) {
        case EntryKind::Text:  CopyStr(outBuf, outCap, e->text); return true;
        case EntryKind::Int:   std::snprintf(outBuf, outCap, "%d", e->intVal); return true;
        case EntryKind::Float: std::snprintf(outBuf, outCap, "%.1f", e->floatVal); return true;
        case EntryKind::Bool:  CopyStr(outBuf, outCap, e->boolVal ? "true" : "false"); return true;
        default: return false;
    }
}

bool ForgeHUDBindings::TryGetColor(std::string_view key, ForgeColor& outColor) const noexcept {
    const Entry* e = Find(key);
    if (!e || e->kind != EntryKind::Color) return false;
    outColor = e->colorVal;
    return true;
}

bool ForgeHUDBindings::TryGetTexture(std::string_view key, uint64_t& outHandle) const noexcept {
    const Entry* e = Find(key);
    if (!e || e->kind != EntryKind::Texture) return false;
    outHandle = e->texHandle;
    return true;
}

uint64_t ForgeHUDBindings::ComputeSubtreeHash(const char* key) const noexcept {
    if (!key || !key[0]) return 0;
    const Entry* e = Find(key);
    if (!e) return 0;
    uint64_t h = e->keyHash;
    h = Mix64(h, static_cast<uint64_t>(e->kind));
    uint32_t bits = 0;
    std::memcpy(&bits, &e->floatVal, sizeof(bits));
    h = Mix64(h, bits);
    h = Mix64(h, static_cast<uint64_t>(e->intVal));
    h = Mix64(h, e->texHandle);
    h = Mix64(h, e->colorVal.ToRGBA8());
    if (e->kind == EntryKind::Text) {
        h = Mix64(h, HashString(e->text));
    }
    return h;
}

// -----------------------------------------------------------------------------
// ForgeHUDBlueprint
// -----------------------------------------------------------------------------

void ForgeHUDBlueprint::Clear() noexcept {
    m_nodeCount = 0;
    m_error[0] = '\0';
    m_errorLine = 0;
}

void ForgeHUDBlueprint::SetError(int32_t line, const char* msg) noexcept {
    m_errorLine = line;
    std::snprintf(m_error, sizeof(m_error), "line %d: %s", line, msg ? msg : "parse error");
}

bool ForgeHUDBlueprint::LoadFromMemory(std::string_view iniText) noexcept {
    Clear();
    int32_t currentIdx = -1;
    int32_t lineNo = 0;

    size_t pos = 0;
    while (pos <= iniText.size()) {
        size_t end = iniText.find('\n', pos);
        std::string_view line = (end == std::string_view::npos) ? iniText.substr(pos) : iniText.substr(pos, end - pos);
        pos = (end == std::string_view::npos) ? (iniText.size() + 1) : (end + 1);
        ++lineNo;

        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        line = Trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        if (line[0] == '[') {
            if (line.back() != ']' || line.size() <= 2) {
                SetError(lineNo, "malformed section header");
                m_nodeCount = 0;
                return false;
            }
            std::string_view name = Trim(line.substr(1, line.size() - 2));
            if (name.empty()) {
                SetError(lineNo, "empty section name");
                m_nodeCount = 0;
                return false;
            }
            if (FindNode(name) != nullptr) {
                SetError(lineNo, "duplicate section name");
                m_nodeCount = 0;
                return false;
            }
            if (m_nodeCount >= FORGE_MAX_HUD_NODES) {
                SetError(lineNo, "exceeded FORGE_MAX_HUD_NODES");
                m_nodeCount = 0;
                return false;
            }
            currentIdx = static_cast<int32_t>(m_nodeCount++);
            ForgeHUDNodeDesc& n = m_nodes[currentIdx];
            n = {};
            n.id = HashString(name);
            CopyStr(n.name, sizeof(n.name), name);
            continue;
        }

        if (currentIdx < 0) {
            SetError(lineNo, "key-value pair outside any [section]");
            m_nodeCount = 0;
            return false;
        }

        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) {
            SetError(lineNo, "missing '=' in key-value pair");
            m_nodeCount = 0;
            return false;
        }

        const std::string_view key = Trim(line.substr(0, eq));
        const std::string_view val = Trim(line.substr(eq + 1));
        if (key.empty()) {
            SetError(lineNo, "empty key name");
            m_nodeCount = 0;
            return false;
        }

        ForgeHUDNodeDesc& n = m_nodes[currentIdx];
        bool ok = true;

        if (EqualsCI(key, "type")) {
            ok = ParseNodeType(val, n.type);
            if (!ok) { SetError(lineNo, "unknown node type"); m_nodeCount = 0; return false; }
            if (n.type == ForgeHUDNodeType::Row) n.layout.direction = ForgeFlexDirection::Row;
            if (n.type == ForgeHUDNodeType::Column) n.layout.direction = ForgeFlexDirection::Column;
        } else if (EqualsCI(key, "parent")) {
            CopyStr(n.parentName, sizeof(n.parentName), val);
        } else if (EqualsCI(key, "width")) {
            ok = ParseDimension(val, n.layout.width);
        } else if (EqualsCI(key, "height")) {
            ok = ParseDimension(val, n.layout.height);
        } else if (EqualsCI(key, "x")) {
            ok = ParseFloatStrict(val, n.posX);
            n.hasPos = ok;
        } else if (EqualsCI(key, "y")) {
            ok = ParseFloatStrict(val, n.posY);
            n.hasPos = ok;
        } else if (EqualsCI(key, "padding")) {
            ok = ParseVec4Strict(val, n.layout.padding);
        } else if (EqualsCI(key, "margin")) {
            ok = ParseVec4Strict(val, n.layout.margin);
        } else if (EqualsCI(key, "gap")) {
            ok = ParseFloatStrict(val, n.layout.gap);
        } else if (EqualsCI(key, "direction")) {
            if (EqualsCI(val, "row")) n.layout.direction = ForgeFlexDirection::Row;
            else if (EqualsCI(val, "column")) n.layout.direction = ForgeFlexDirection::Column;
            else ok = false;
        } else if (EqualsCI(key, "align")) {
            if (EqualsCI(val, "start")) n.layout.alignment = ForgeAlignment::Start;
            else if (EqualsCI(val, "center")) n.layout.alignment = ForgeAlignment::Center;
            else if (EqualsCI(val, "end")) n.layout.alignment = ForgeAlignment::End;
            else if (EqualsCI(val, "stretch")) n.layout.alignment = ForgeAlignment::Stretch;
            else ok = false;
        } else if (EqualsCI(key, "justify")) {
            if (EqualsCI(val, "start")) n.layout.justify = ForgeJustify::Start;
            else if (EqualsCI(val, "center")) n.layout.justify = ForgeJustify::Center;
            else if (EqualsCI(val, "end")) n.layout.justify = ForgeJustify::End;
            else if (EqualsCI(val, "spacebetween")) n.layout.justify = ForgeJustify::SpaceBetween;
            else if (EqualsCI(val, "spacearound")) n.layout.justify = ForgeJustify::SpaceAround;
            else ok = false;
        } else if (EqualsCI(key, "bg")) {
            ok = ParseColorHex(val, n.style.backgroundColor);
            n.hasBg = ok;
        } else if (EqualsCI(key, "border")) {
            ok = ParseColorHex(val, n.style.borderColor);
            n.hasBorder = ok;
        } else if (EqualsCI(key, "borderWidth")) {
            ok = ParseFloatStrict(val, n.style.borderWidth);
        } else if (EqualsCI(key, "radius")) {
            float r = 0.0f;
            ok = ParseFloatStrict(val, r);
            if (ok) n.style.cornerRadius = ForgeVec4(r, r, r, r);
        } else if (EqualsCI(key, "color")) {
            ok = ParseColorHex(val, n.color);
            n.hasColor = ok;
        } else if (EqualsCI(key, "fontSize")) {
            ok = ParseFloatStrict(val, n.fontSize);
        } else if (EqualsCI(key, "min")) {
            ok = ParseFloatStrict(val, n.progressMin);
        } else if (EqualsCI(key, "max")) {
            ok = ParseFloatStrict(val, n.progressMax);
        } else if (EqualsCI(key, "innerRadius")) {
            ok = ParseFloatStrict(val, n.innerRadius);
        } else if (EqualsCI(key, "text")) {
            CopyStr(n.text, sizeof(n.text), val);
        } else if (EqualsCI(key, "bind")) {
            CopyStr(n.bindKey, sizeof(n.bindKey), val);
        } else if (EqualsCI(key, "bindMax")) {
            CopyStr(n.bindMaxKey, sizeof(n.bindMaxKey), val);
        } else if (EqualsCI(key, "cache")) {
            ok = ParseBoolStrict(val, n.staticCache);
        } else if (EqualsCI(key, "sliceBorder")) {
            ok = ParseVec4Strict(val, n.sliceBorderPx);
        } else if (EqualsCI(key, "sliceUV")) {
            ok = ParseVec4Strict(val, n.sliceBorderUV);
        } else {
            SetError(lineNo, "unknown property key");
            m_nodeCount = 0;
            return false;
        }

        if (!ok) {
            SetError(lineNo, "invalid property value");
            m_nodeCount = 0;
            return false;
        }
    }

    if (!ResolveHierarchy()) {
        m_nodeCount = 0;
        return false;
    }
    return true;
}

bool ForgeHUDBlueprint::ResolveHierarchy() noexcept {
    for (size_t i = 0; i < m_nodeCount; ++i) {
        m_nodes[i].parentIndex = -1;
        m_nodes[i].firstChild = -1;
        m_nodes[i].nextSibling = -1;
    }

    for (size_t i = 0; i < m_nodeCount; ++i) {
        ForgeHUDNodeDesc& n = m_nodes[i];
        if (!n.parentName[0]) continue;

        int32_t pIdx = -1;
        for (size_t j = 0; j < m_nodeCount; ++j) {
            if (j != i && std::strcmp(m_nodes[j].name, n.parentName) == 0) {
                pIdx = static_cast<int32_t>(j);
                break;
            }
        }
        if (pIdx < 0) {
            SetError(0, "parent section not found");
            return false;
        }
        n.parentIndex = pIdx;

        // Append preserving declaration order.
        if (m_nodes[pIdx].firstChild < 0) {
            m_nodes[pIdx].firstChild = static_cast<int32_t>(i);
        } else {
            int32_t tail = m_nodes[pIdx].firstChild;
            while (m_nodes[tail].nextSibling >= 0) {
                tail = m_nodes[tail].nextSibling;
            }
            m_nodes[tail].nextSibling = static_cast<int32_t>(i);
        }
    }
    return true;
}

bool ForgeHUDBlueprint::LoadFromFile(const char* path) noexcept {
    if (!path || !path[0]) {
        SetError(0, "empty file path");
        return false;
    }
    FILE* f = nullptr;
#if defined(_MSC_VER)
    fopen_s(&f, path, "rb");
#else
    f = std::fopen(path, "rb");
#endif
    if (!f) {
        SetError(0, "failed to open blueprint file");
        return false;
    }
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz < 0 || sz > 256 * 1024) {
        std::fclose(f);
        SetError(0, "invalid blueprint file size");
        return false;
    }
    char* buf = static_cast<char*>(std::malloc(static_cast<size_t>(sz) + 1));
    if (!buf) {
        std::fclose(f);
        SetError(0, "out of memory reading blueprint");
        return false;
    }
    const size_t readN = std::fread(buf, 1, static_cast<size_t>(sz), f);
    std::fclose(f);
    buf[readN] = '\0';

    const bool ok = LoadFromMemory(std::string_view(buf, readN));
    std::free(buf);
    if (ok) {
        CopyStr(m_filePath, sizeof(m_filePath), path);
        m_lastWriteStamp = GetFileWriteStamp(path);
    }
    return ok;
}

bool ForgeHUDBlueprint::ReloadIfChanged() noexcept {
    if (!m_filePath[0]) return false;
    const uint64_t stamp = GetFileWriteStamp(m_filePath);
    if (stamp == 0 || stamp == m_lastWriteStamp) return false;
    char pathCopy[260];
    CopyStr(pathCopy, sizeof(pathCopy), m_filePath);
    return LoadFromFile(pathCopy);
}

const ForgeHUDNodeDesc* ForgeHUDBlueprint::FindNode(std::string_view name) const noexcept {
    for (size_t i = 0; i < m_nodeCount; ++i) {
        if (std::string_view(m_nodes[i].name) == name) {
            return &m_nodes[i];
        }
    }
    return nullptr;
}

void ForgeHUDBlueprint::FormatText(std::string_view tmpl, const ForgeHUDBindings& bindings, char* outBuf, size_t outCap) const noexcept {
    if (!outBuf || outCap == 0) return;
    size_t w = 0;
    for (size_t i = 0; i < tmpl.size() && w + 1 < outCap; ) {
        if (tmpl[i] == '{') {
            size_t close = tmpl.find('}', i + 1);
            if (close != std::string_view::npos && close > i + 1) {
                std::string_view key = tmpl.substr(i + 1, close - i - 1);
                char valBuf[64]{};
                if (bindings.TryGetText(key, valBuf, sizeof(valBuf))) {
                    size_t vn = std::strlen(valBuf);
                    for (size_t k = 0; k < vn && w + 1 < outCap; ++k) {
                        outBuf[w++] = valBuf[k];
                    }
                    i = close + 1;
                    continue;
                }
            }
        }
        outBuf[w++] = tmpl[i++];
    }
    outBuf[w] = '\0';
}

uint64_t ForgeHUDBlueprint::HashNodeSubtree(size_t idx, const ForgeHUDBindings& bindings) const noexcept {
    const ForgeHUDNodeDesc& n = m_nodes[idx];
    uint64_t h = n.id;
    h = Mix64(h, bindings.ComputeSubtreeHash(n.bindKey));
    h = Mix64(h, bindings.ComputeSubtreeHash(n.bindMaxKey));
    if (n.text[0]) {
        std::string_view tv(n.text);
        size_t pos = 0;
        while ((pos = tv.find('{', pos)) != std::string_view::npos) {
            size_t close = tv.find('}', pos + 1);
            if (close == std::string_view::npos) break;
            char keyBuf[64]{};
            CopyStr(keyBuf, sizeof(keyBuf), tv.substr(pos + 1, close - pos - 1));
            h = Mix64(h, bindings.ComputeSubtreeHash(keyBuf));
            pos = close + 1;
        }
    }
    int32_t c = n.firstChild;
    while (c >= 0) {
        h = Mix64(h, HashNodeSubtree(static_cast<size_t>(c), bindings));
        c = m_nodes[c].nextSibling;
    }
    return h;
}

void ForgeHUDBlueprint::RenderNode(size_t idx, float x, float y, float availW, float availH,
                                   ForgeContext* ctx, const ForgeHUDBindings& bindings) const noexcept {
    const ForgeHUDNodeDesc& n = m_nodes[idx];
    ForgeDrawList& dl = ctx->GetDrawList();
    ForgeFont_MSDF& font = ctx->GetActiveFont();

    const float px = n.hasPos ? n.posX : x;
    const float py = n.hasPos ? n.posY : y;
    const float w = (n.layout.width.mode == ForgeSizingMode::Fixed) ? n.layout.width.value
                  : (n.layout.width.mode == ForgeSizingMode::Percent) ? (availW * n.layout.width.value * 0.01f)
                  : availW;
    const float h = (n.layout.height.mode == ForgeSizingMode::Fixed) ? n.layout.height.value
                  : (n.layout.height.mode == ForgeSizingMode::Percent) ? (availH * n.layout.height.value * 0.01f)
                  : availH;

    const bool useCache = n.staticCache;
    if (useCache) {
        const uint64_t hash = HashNodeSubtree(idx, bindings);
        if (!BeginCachedRegion(n.id, hash, ctx)) {
            return;
        }
    }

    const ForgeVec2 pMin(px, py);
    const ForgeVec2 pMax(px + w, py + h);

    ForgeColor fgColor = n.color;
    if (n.bindKey[0]) {
        ForgeColor boundCol{};
        if (bindings.TryGetColor(n.bindKey, boundCol)) {
            fgColor = boundCol;
        }
    }

    switch (n.type) {
        case ForgeHUDNodeType::Panel:
        case ForgeHUDNodeType::Row:
        case ForgeHUDNodeType::Column: {
            if (n.hasBg || n.hasBorder) {
                const float r = n.style.cornerRadius.x;
                if (n.hasBg && n.hasBorder && n.style.borderWidth > 0.0f) {
                    dl.AddRoundedRectWithBorder(pMin, pMax, r, n.style.backgroundColor.ToRGBA8(),
                                                n.style.borderWidth, n.style.borderColor.ToRGBA8());
                } else if (n.hasBg) {
                    if (r > 0.0f) dl.AddRoundedRect(pMin, pMax, r, n.style.backgroundColor.ToRGBA8());
                    else dl.AddRect(pMin, pMax, n.style.backgroundColor.ToRGBA8());
                } else if (n.hasBorder && n.style.borderWidth > 0.0f) {
                    dl.AddBorder(pMin, pMax, r, n.style.borderWidth, n.style.borderColor.ToRGBA8());
                }
            }
            const bool isRow = (n.layout.direction == ForgeFlexDirection::Row);
            float cx = px + n.layout.padding.x;
            float cy = py + n.layout.padding.y;
            const float innerW = std::max(0.0f, w - (n.layout.padding.x + n.layout.padding.z));
            const float innerH = std::max(0.0f, h - (n.layout.padding.y + n.layout.padding.w));
            int32_t child = n.firstChild;
            while (child >= 0) {
                const ForgeHUDNodeDesc& ch = m_nodes[child];
                float cw = (ch.layout.width.mode == ForgeSizingMode::Fixed) ? ch.layout.width.value
                         : (ch.layout.width.mode == ForgeSizingMode::Percent) ? (innerW * ch.layout.width.value * 0.01f)
                         : innerW;
                float chH = (ch.layout.height.mode == ForgeSizingMode::Fixed) ? ch.layout.height.value
                          : (ch.layout.height.mode == ForgeSizingMode::Percent) ? (innerH * ch.layout.height.value * 0.01f)
                          : (ch.type == ForgeHUDNodeType::Label ? (ch.fontSize + 4.0f) : 24.0f);
                RenderNode(static_cast<size_t>(child), cx + ch.layout.margin.x, cy + ch.layout.margin.y,
                           cw, chH, ctx, bindings);
                if (isRow) cx += cw + ch.layout.margin.x + ch.layout.margin.z + n.layout.gap;
                else cy += chH + ch.layout.margin.y + ch.layout.margin.w + n.layout.gap;
                child = ch.nextSibling;
            }
            break;
        }
        case ForgeHUDNodeType::Label: {
            char formatted[192]{};
            FormatText(n.text, bindings, formatted, sizeof(formatted));
            if (formatted[0]) {
                font.AppendTextToDrawList(&dl, formatted, pMin, n.fontSize, fgColor.ToRGBA8());
            }
            break;
        }
        case ForgeHUDNodeType::ProgressBar: {
            float val = n.progressMin;
            float maxV = n.progressMax;
            if (n.bindKey[0]) bindings.TryGetFloat(n.bindKey, val);
            if (n.bindMaxKey[0]) bindings.TryGetFloat(n.bindMaxKey, maxV);
            const float denom = (maxV - n.progressMin);
            const float frac = (denom > 0.0f) ? std::clamp((val - n.progressMin) / denom, 0.0f, 1.0f) : 0.0f;
            const float r = n.style.cornerRadius.x;
            const ForgeColor bg = n.hasBg ? n.style.backgroundColor : ForgeColor(0.08f, 0.08f, 0.10f, 0.8f);
            dl.AddRoundedRect(pMin, pMax, r, bg.ToRGBA8());
            if (frac > 0.0f) {
                dl.AddRoundedRect(pMin, ForgeVec2(px + w * frac, py + h), r, fgColor.ToRGBA8());
            }
            if (n.hasBorder && n.style.borderWidth > 0.0f) {
                dl.AddBorder(pMin, pMax, r, n.style.borderWidth, n.style.borderColor.ToRGBA8());
            }
            break;
        }
        case ForgeHUDNodeType::RadialGauge: {
            float val = n.progressMin;
            float maxV = n.progressMax;
            if (n.bindKey[0]) bindings.TryGetFloat(n.bindKey, val);
            if (n.bindMaxKey[0]) bindings.TryGetFloat(n.bindMaxKey, maxV);
            const float denom = (maxV - n.progressMin);
            const float frac = (denom > 0.0f) ? std::clamp((val - n.progressMin) / denom, 0.0f, 1.0f) : 0.0f;
            const float outerR = std::min(w, h) * 0.5f;
            const ForgeVec2 center(px + w * 0.5f, py + h * 0.5f);
            dl.AddRadialGauge(center, outerR, n.innerRadius, frac, fgColor.ToRGBA8());
            break;
        }
        case ForgeHUDNodeType::NineSlice: {
            uint64_t tex = 0;
            if (n.bindKey[0]) bindings.TryGetTexture(n.bindKey, tex);
            if (tex != 0) {
                dl.AddNineSlice(pMin, pMax, n.sliceBorderPx,
                                ForgeVec2(0.0f, 0.0f), ForgeVec2(1.0f, 1.0f),
                                n.sliceBorderUV, tex, fgColor.ToRGBA8());
            } else if (n.hasBg) {
                dl.AddRoundedRect(pMin, pMax, n.style.cornerRadius.x, n.style.backgroundColor.ToRGBA8());
            }
            break;
        }
        case ForgeHUDNodeType::Spacer:
            break;
    }

    if (useCache) {
        EndCachedRegion(ctx);
    }
}

void ForgeHUDBlueprint::Render(ForgeContext* ctx, const ForgeHUDBindings& bindings) const noexcept {
    if (!ctx || m_nodeCount == 0) return;
    const float rw = ctx->RootWidth();
    const float rh = ctx->RootHeight();
    for (size_t i = 0; i < m_nodeCount; ++i) {
        if (m_nodes[i].parentIndex < 0) {
            RenderNode(i, 0.0f, 0.0f, rw, rh, ctx, bindings);
        }
    }
}

} // namespace forge
