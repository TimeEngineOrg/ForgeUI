#include "ForgeUI/Render/ForgePipelines.h"

namespace forge {

// Shared GLSL 330 core vertex layout matching the 32-byte ForgeDrawVertex:
//   loc 0: vec2 a_Pos         (offset 0)
//   loc 1: vec2 a_UV          (offset 8)
//   loc 2: uint a_Color       (offset 16)
//   loc 3: uint a_HalfSizeQ   (offset 20)
//   loc 4: uint a_ShapePacked (offset 24)
//   loc 5: uint a_ClipIndex   (offset 28)

static const char* s_UnifiedVertexShader = R"(#version 330 core
layout(location = 0) in vec2 a_Pos;
layout(location = 1) in vec2 a_UV;
layout(location = 2) in uint a_Color;
layout(location = 3) in uint a_HalfSizeQ;
layout(location = 4) in uint a_ShapePacked;
layout(location = 5) in uint a_ClipIndex;

uniform mat4 u_Proj;

out vec2 v_Pos;
out vec2 v_UV;
out vec4 v_Color;
out vec4 v_BorderColor;
flat out vec2 v_HalfSize;
flat out vec2 v_Params; // x: radius px, y: border/blur px
flat out uint v_ShapeType;
flat out uint v_CornerMask;
flat out uint v_ClipIndex;

void main() {
    v_Pos = a_Pos;
    v_UV = a_UV;

    v_Color = vec4(
        float((a_Color >>  0u) & 0xFFu) / 255.0,
        float((a_Color >>  8u) & 0xFFu) / 255.0,
        float((a_Color >> 16u) & 0xFFu) / 255.0,
        float((a_Color >> 24u) & 0xFFu) / 255.0
    );

    v_BorderColor = vec4(
        float((a_ClipIndex >>  7u) & 0xFFu) / 255.0,
        float((a_ClipIndex >> 15u) & 0xFFu) / 255.0,
        float((a_ClipIndex >> 23u) & 0xFFu) / 255.0,
        float((a_ShapePacked >> 24u) & 0xFFu) / 255.0
    );

    float hw = float(a_HalfSizeQ & 0xFFFFu) * 0.25;
    float hh = float((a_HalfSizeQ >> 16u) & 0xFFFFu) * 0.25;
    v_HalfSize = vec2(hw, hh);

    float radius = float(a_ShapePacked & 0xFFu) * 0.5;
    float borderOrBlur = float((a_ShapePacked >> 8u) & 0xFFu) * 0.5;
    v_Params = vec2(radius, borderOrBlur);

    v_ShapeType = (a_ShapePacked >> 16u) & 0xFu;
    v_CornerMask = (a_ShapePacked >> 20u) & 0xFu;
    v_ClipIndex = a_ClipIndex & 0x7Fu;

    gl_Position = u_Proj * vec4(a_Pos, 0.0, 1.0);
}
)";

static const char* s_UnifiedFragmentShader = R"(#version 330 core
layout(std140) uniform ClipBlock {
    vec4 u_ClipRects[128];
};

uniform sampler2D u_Texture;
uniform int u_TextMode;   // 0 = smooth alpha atlas, 1 = RGB MSDF atlas
uniform float u_PxRange;  // MSDF screen distance range in atlas pixels
uniform vec2 u_AtlasInvSize;

in vec2 v_Pos;
in vec2 v_UV;
in vec4 v_Color;
in vec4 v_BorderColor;
flat in vec2 v_HalfSize;
flat in vec2 v_Params;
flat in uint v_ShapeType;
flat in uint v_CornerMask;
flat in uint v_ClipIndex;

out vec4 o_Color;

float SelectCornerRadius(vec2 p, float r, uint mask) {
    uint bit;
    if (p.x < 0.0) {
        bit = (p.y < 0.0) ? 1u : 8u; // TL : BL
    } else {
        bit = (p.y < 0.0) ? 2u : 4u; // TR : BR
    }
    return ((mask & bit) != 0u) ? r : 0.0;
}

float RoundedBoxSDF(vec2 p, vec2 b, float r) {
    float rc = clamp(r, 0.0, min(b.x, b.y));
    vec2 q = abs(p) - b + vec2(rc);
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rc;
}

float Median(float r, float g, float b) {
    return max(min(r, g), min(max(r, g), b));
}

void main() {
    // Evaluate screen-space derivatives outside non-uniform branches (strict GLSL 330 + faster SIMD).
    vec2 uvDeriv = fwidth(v_UV);

    float clipMask = 1.0;
    if (v_ClipIndex != 0u) {
        vec4 clip = u_ClipRects[v_ClipIndex];
        vec2 cMin = step(clip.xy, v_Pos);
        vec2 cMax = step(v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }

    float alpha = 1.0;

    if (v_ShapeType == 0u) {
        alpha = 1.0;
    } else if (v_ShapeType == 1u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (v_ShapeType == 2u) {
        float d = length(v_UV) - v_Params.x;
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (v_ShapeType == 3u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float w = max(v_Params.y, 0.5);
        float aa = max(max(uvDeriv.x, uvDeriv.y), 0.7);
        float outer = clamp(0.5 - d / aa, 0.0, 1.0);
        float inner = clamp(0.5 - (d + w) / aa, 0.0, 1.0);
        alpha = outer * (1.0 - inner);
    } else if (v_ShapeType == 4u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float blur = max(v_Params.y, 1.0);
        alpha = 1.0 - smoothstep(-blur * 0.25, blur, d);
        alpha *= alpha;
    } else if (v_ShapeType == 5u) {
        vec4 s = texture(u_Texture, v_UV);
        if (u_TextMode == 1) {
            float sd = Median(s.r, s.g, s.b);
            vec2 unitRange = vec2(u_PxRange) * u_AtlasInvSize;
            vec2 screenTexSize = vec2(1.0) / max(uvDeriv, vec2(1e-6));
            float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);
            float t = clamp(screenPxRange * (sd - 0.49) + 0.5, 0.0, 1.0);
            alpha = t * (1.14 - 0.14 * t);
        } else {
            alpha = s.a;
        }
    } else if (v_ShapeType == 7u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
        float w = max(v_Params.y, 0.5);
        float innerAlpha = clamp(0.5 - (d + w) / (aa * 2.0), 0.0, 1.0);
        float bA = v_BorderColor.a * (1.0 - innerAlpha);
        float fA = v_Color.a * innerAlpha;
        float outA = bA + fA * (1.0 - bA);
        vec3 outRGB = (outA > 1e-5) ? (v_BorderColor.rgb * bA + v_Color.rgb * fA * (1.0 - bA)) / outA : v_Color.rgb;
        o_Color = vec4(outRGB, outA * outerAlpha * clipMask);
        return;
    } else if (v_ShapeType == 8u) {
        float progress = clamp(v_Params.x / 127.5, 0.0, 1.0);
        float innerFrac = clamp(v_Params.y / 127.5, 0.0, 1.0);
        float outerR = v_HalfSize.x;
        float innerR = outerR * innerFrac;
        float dist = length(v_UV);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - (dist - outerR) / (aa * 2.0), 0.0, 1.0);
        float innerAlpha = (innerR > 0.5) ? clamp(0.5 - (innerR - dist) / (aa * 2.0), 0.0, 1.0) : 1.0;
        float startAngle = v_BorderColor.a * 6.2831853;
        float ang = atan(v_UV.y, v_UV.x);
        bool cw = (v_CornerMask & 1u) != 0u;
        bool inv = (v_CornerMask & 2u) != 0u;
        float rel = cw ? (ang - startAngle) : (startAngle - ang);
        rel = fract(rel / 6.2831853);
        float sectorDist = inv ? (rel - progress) : (progress - rel);
        float angAA = max(aa / max(dist, 1.0) / 6.2831853, 0.002);
        float angAlpha = (progress >= 0.999) ? 1.0 : clamp(0.5 + sectorDist / (angAA * 2.0), 0.0, 1.0);
        alpha = outerAlpha * innerAlpha * angAlpha;
    } else {
        vec4 tex = texture(u_Texture, v_UV);
        o_Color = vec4(tex.rgb * v_Color.rgb, tex.a * v_Color.a * clipMask);
        return;
    }

    o_Color = vec4(v_Color.rgb, v_Color.a * alpha * clipMask);
}
)";

// ------------------------------------------------------------------------------
// GLSL ES 3.00 Unified Uber-Shader (Android / iOS / WebGL2 / Embedded Linux)
// ------------------------------------------------------------------------------
static const char* s_UnifiedVertexShader_ES300 = R"(#version 300 es
precision highp float;
precision highp int;

layout(location = 0) in vec2 a_Pos;
layout(location = 1) in vec2 a_UV;
layout(location = 2) in uint a_Color;
layout(location = 3) in uint a_HalfSizeQ;
layout(location = 4) in uint a_ShapePacked;
layout(location = 5) in uint a_ClipIndex;

uniform mat4 u_Proj;

out vec2 v_Pos;
out vec2 v_UV;
out vec4 v_Color;
out vec4 v_BorderColor;
flat out vec2 v_HalfSize;
flat out vec2 v_Params;
flat out uint v_ShapeType;
flat out uint v_CornerMask;
flat out uint v_ClipIndex;

void main() {
    v_Pos = a_Pos;
    v_UV = a_UV;

    v_Color = vec4(
        float((a_Color >>  0u) & 0xFFu) / 255.0,
        float((a_Color >>  8u) & 0xFFu) / 255.0,
        float((a_Color >> 16u) & 0xFFu) / 255.0,
        float((a_Color >> 24u) & 0xFFu) / 255.0
    );

    v_BorderColor = vec4(
        float((a_ClipIndex >>  7u) & 0xFFu) / 255.0,
        float((a_ClipIndex >> 15u) & 0xFFu) / 255.0,
        float((a_ClipIndex >> 23u) & 0xFFu) / 255.0,
        float((a_ShapePacked >> 24u) & 0xFFu) / 255.0
    );

    float hw = float(a_HalfSizeQ & 0xFFFFu) * 0.25;
    float hh = float((a_HalfSizeQ >> 16u) & 0xFFFFu) * 0.25;
    v_HalfSize = vec2(hw, hh);

    float radius = float(a_ShapePacked & 0xFFu) * 0.5;
    float borderOrBlur = float((a_ShapePacked >> 8u) & 0xFFu) * 0.5;
    v_Params = vec2(radius, borderOrBlur);

    v_ShapeType = (a_ShapePacked >> 16u) & 0xFu;
    v_CornerMask = (a_ShapePacked >> 20u) & 0xFu;
    v_ClipIndex = a_ClipIndex & 0x7Fu;

    gl_Position = u_Proj * vec4(a_Pos, 0.0, 1.0);
}
)";

static const char* s_UnifiedFragmentShader_ES300 = R"(#version 300 es
precision highp float;
precision highp int;

layout(std140) uniform ClipBlock {
    vec4 u_ClipRects[128];
};

uniform sampler2D u_Texture;
uniform int u_TextMode;
uniform float u_PxRange;
uniform vec2 u_AtlasInvSize;

in vec2 v_Pos;
in vec2 v_UV;
in vec4 v_Color;
in vec4 v_BorderColor;
flat in vec2 v_HalfSize;
flat in vec2 v_Params;
flat in uint v_ShapeType;
flat in uint v_CornerMask;
flat in uint v_ClipIndex;

out vec4 o_Color;

float SelectCornerRadius(vec2 p, float r, uint mask) {
    uint bit;
    if (p.x < 0.0) {
        bit = (p.y < 0.0) ? 1u : 8u;
    } else {
        bit = (p.y < 0.0) ? 2u : 4u;
    }
    return ((mask & bit) != 0u) ? r : 0.0;
}

float RoundedBoxSDF(vec2 p, vec2 b, float r) {
    float rc = clamp(r, 0.0, min(b.x, b.y));
    vec2 q = abs(p) - b + vec2(rc);
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rc;
}

float Median(float r, float g, float b) {
    return max(min(r, g), min(max(r, g), b));
}

void main() {
    vec2 uvDeriv = fwidth(v_UV);

    float clipMask = 1.0;
    if (v_ClipIndex != 0u) {
        vec4 clip = u_ClipRects[v_ClipIndex];
        vec2 cMin = step(clip.xy, v_Pos);
        vec2 cMax = step(v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }

    float alpha = 1.0;

    if (v_ShapeType == 0u) {
        alpha = 1.0;
    } else if (v_ShapeType == 1u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (v_ShapeType == 2u) {
        float d = length(v_UV) - v_Params.x;
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (v_ShapeType == 3u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float w = max(v_Params.y, 0.5);
        float aa = max(max(uvDeriv.x, uvDeriv.y), 0.7);
        float outer = clamp(0.5 - d / aa, 0.0, 1.0);
        float inner = clamp(0.5 - (d + w) / aa, 0.0, 1.0);
        alpha = outer * (1.0 - inner);
    } else if (v_ShapeType == 4u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float blur = max(v_Params.y, 1.0);
        alpha = 1.0 - smoothstep(-blur * 0.25, blur, d);
        alpha *= alpha;
    } else if (v_ShapeType == 5u) {
        vec4 s = texture(u_Texture, v_UV);
        if (u_TextMode == 1) {
            float sd = Median(s.r, s.g, s.b);
            vec2 unitRange = vec2(u_PxRange) * u_AtlasInvSize;
            vec2 screenTexSize = vec2(1.0) / max(uvDeriv, vec2(1e-6));
            float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);
            float t = clamp(screenPxRange * (sd - 0.49) + 0.5, 0.0, 1.0);
            alpha = t * (1.14 - 0.14 * t);
        } else {
            alpha = s.a;
        }
    } else if (v_ShapeType == 7u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
        float w = max(v_Params.y, 0.5);
        float innerAlpha = clamp(0.5 - (d + w) / (aa * 2.0), 0.0, 1.0);
        float bA = v_BorderColor.a * (1.0 - innerAlpha);
        float fA = v_Color.a * innerAlpha;
        float outA = bA + fA * (1.0 - bA);
        vec3 outRGB = (outA > 1e-5) ? (v_BorderColor.rgb * bA + v_Color.rgb * fA * (1.0 - bA)) / outA : v_Color.rgb;
        o_Color = vec4(outRGB, outA * outerAlpha * clipMask);
        return;
    } else if (v_ShapeType == 8u) {
        float progress = clamp(v_Params.x / 127.5, 0.0, 1.0);
        float innerFrac = clamp(v_Params.y / 127.5, 0.0, 1.0);
        float outerR = v_HalfSize.x;
        float innerR = outerR * innerFrac;
        float dist = length(v_UV);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - (dist - outerR) / (aa * 2.0), 0.0, 1.0);
        float innerAlpha = (innerR > 0.5) ? clamp(0.5 - (innerR - dist) / (aa * 2.0), 0.0, 1.0) : 1.0;
        float startAngle = v_BorderColor.a * 6.2831853;
        float ang = atan(v_UV.y, v_UV.x);
        bool cw = (v_CornerMask & 1u) != 0u;
        bool inv = (v_CornerMask & 2u) != 0u;
        float rel = cw ? (ang - startAngle) : (startAngle - ang);
        rel = fract(rel / 6.2831853);
        float sectorDist = inv ? (rel - progress) : (progress - rel);
        float angAA = max(aa / max(dist, 1.0) / 6.2831853, 0.002);
        float angAlpha = (progress >= 0.999) ? 1.0 : clamp(0.5 + sectorDist / (angAA * 2.0), 0.0, 1.0);
        alpha = outerAlpha * innerAlpha * angAlpha;
    } else {
        vec4 tex = texture(u_Texture, v_UV);
        o_Color = vec4(tex.rgb * v_Color.rgb, tex.a * v_Color.a * clipMask);
        return;
    }

    o_Color = vec4(v_Color.rgb, v_Color.a * alpha * clipMask);
}
)";

// ------------------------------------------------------------------------------
// Vulkan GLSL 450 Unified Uber-Shader (compile to SPIR-V via glslang/shaderc)
// ------------------------------------------------------------------------------
static const char* s_UnifiedVertexShader_Vulkan450 = R"(#version 450
layout(location = 0) in vec2 a_Pos;
layout(location = 1) in vec2 a_UV;
layout(location = 2) in uint a_Color;
layout(location = 3) in uint a_HalfSizeQ;
layout(location = 4) in uint a_ShapePacked;
layout(location = 5) in uint a_ClipIndex;

layout(push_constant) uniform FrameConstants {
    mat4 u_Proj;
    int u_TextMode;
    float u_PxRange;
    vec2 u_AtlasInvSize;
    int u_IsSRGB;
} pc;

layout(location = 0) out vec2 v_Pos;
layout(location = 1) out vec2 v_UV;
layout(location = 2) out vec4 v_Color;
layout(location = 3) flat out vec2 v_HalfSize;
layout(location = 4) flat out vec2 v_Params;
layout(location = 5) flat out uint v_ShapeType;
layout(location = 6) flat out uint v_CornerMask;
layout(location = 7) flat out uint v_ClipIndex;
layout(location = 8) out vec4 v_BorderColor;

void main() {
    v_Pos = a_Pos;
    v_UV = a_UV;

    v_Color = vec4(
        float((a_Color >>  0u) & 0xFFu) / 255.0,
        float((a_Color >>  8u) & 0xFFu) / 255.0,
        float((a_Color >> 16u) & 0xFFu) / 255.0,
        float((a_Color >> 24u) & 0xFFu) / 255.0
    );

    v_BorderColor = vec4(
        float((a_ClipIndex >>  7u) & 0xFFu) / 255.0,
        float((a_ClipIndex >> 15u) & 0xFFu) / 255.0,
        float((a_ClipIndex >> 23u) & 0xFFu) / 255.0,
        float((a_ShapePacked >> 24u) & 0xFFu) / 255.0
    );

    float hw = float(a_HalfSizeQ & 0xFFFFu) * 0.25;
    float hh = float((a_HalfSizeQ >> 16u) & 0xFFFFu) * 0.25;
    v_HalfSize = vec2(hw, hh);

    float radius = float(a_ShapePacked & 0xFFu) * 0.5;
    float borderOrBlur = float((a_ShapePacked >> 8u) & 0xFFu) * 0.5;
    v_Params = vec2(radius, borderOrBlur);

    v_ShapeType = (a_ShapePacked >> 16u) & 0xFu;
    v_CornerMask = (a_ShapePacked >> 20u) & 0xFu;
    v_ClipIndex = a_ClipIndex & 0x7Fu;

    gl_Position = pc.u_Proj * vec4(a_Pos, 0.0, 1.0);
}
)";

static const char* s_UnifiedFragmentShader_Vulkan450 = R"(#version 450
layout(push_constant) uniform FrameConstants {
    mat4 u_Proj;
    int u_TextMode;
    float u_PxRange;
    vec2 u_AtlasInvSize;
    int u_IsSRGB;
} pc;

layout(set = 0, binding = 0, std140) uniform ClipBlock {
    vec4 u_ClipRects[128];
};
layout(set = 1, binding = 0) uniform sampler2D u_Texture;

layout(location = 0) in vec2 v_Pos;
layout(location = 1) in vec2 v_UV;
layout(location = 2) in vec4 v_Color;
layout(location = 3) flat in vec2 v_HalfSize;
layout(location = 4) flat in vec2 v_Params;
layout(location = 5) flat in uint v_ShapeType;
layout(location = 6) flat in uint v_CornerMask;
layout(location = 7) flat in uint v_ClipIndex;
layout(location = 8) in vec4 v_BorderColor;

layout(location = 0) out vec4 o_Color;

float SelectCornerRadius(vec2 p, float r, uint mask) {
    uint bit;
    if (p.x < 0.0) {
        bit = (p.y < 0.0) ? 1u : 8u;
    } else {
        bit = (p.y < 0.0) ? 2u : 4u;
    }
    return ((mask & bit) != 0u) ? r : 0.0;
}

float RoundedBoxSDF(vec2 p, vec2 b, float r) {
    float rc = clamp(r, 0.0, min(b.x, b.y));
    vec2 q = abs(p) - b + vec2(rc);
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rc;
}

float Median(float r, float g, float b) {
    return max(min(r, g), min(max(r, g), b));
}

vec3 SRGBToLinear(vec3 c) {
    vec3 lo = c / 12.92;
    vec3 hi = pow((c + vec3(0.055)) / 1.055, vec3(2.4));
    return mix(lo, hi, step(vec3(0.04045), c));
}

void main() {
    vec2 uvDeriv = fwidth(v_UV);

    float clipMask = 1.0;
    if (v_ClipIndex != 0u) {
        vec4 clip = u_ClipRects[v_ClipIndex];
        vec2 cMin = step(clip.xy, v_Pos);
        vec2 cMax = step(v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }

    float alpha = 1.0;

    if (v_ShapeType == 0u) {
        alpha = 1.0;
    } else if (v_ShapeType == 1u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (v_ShapeType == 2u) {
        float d = length(v_UV) - v_Params.x;
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (v_ShapeType == 3u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float w = max(v_Params.y, 0.5);
        float aa = max(max(uvDeriv.x, uvDeriv.y), 0.7);
        float outer = clamp(0.5 - d / aa, 0.0, 1.0);
        float inner = clamp(0.5 - (d + w) / aa, 0.0, 1.0);
        alpha = outer * (1.0 - inner);
    } else if (v_ShapeType == 4u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float blur = max(v_Params.y, 1.0);
        alpha = 1.0 - smoothstep(-blur * 0.25, blur, d);
        alpha *= alpha;
    } else if (v_ShapeType == 5u) {
        vec4 s = texture(u_Texture, v_UV);
        if (pc.u_TextMode == 1) {
            float sd = Median(s.r, s.g, s.b);
            vec2 unitRange = vec2(pc.u_PxRange) * pc.u_AtlasInvSize;
            vec2 screenTexSize = vec2(1.0) / max(uvDeriv, vec2(1e-6));
            float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);
            float t = clamp(screenPxRange * (sd - 0.49) + 0.5, 0.0, 1.0);
            alpha = t * (1.14 - 0.14 * t);
        } else {
            alpha = s.a;
        }
    } else if (v_ShapeType == 7u) {
        float r = SelectCornerRadius(v_UV, v_Params.x, v_CornerMask);
        float d = RoundedBoxSDF(v_UV, v_HalfSize, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
        float w = max(v_Params.y, 0.5);
        float innerAlpha = clamp(0.5 - (d + w) / (aa * 2.0), 0.0, 1.0);
        float bA = v_BorderColor.a * (1.0 - innerAlpha);
        float fA = v_Color.a * innerAlpha;
        float outA = bA + fA * (1.0 - bA);
        vec3 rgb = (outA > 1e-5) ? (v_BorderColor.rgb * bA + v_Color.rgb * fA * (1.0 - bA)) / outA : v_Color.rgb;
        if (pc.u_IsSRGB != 0) rgb = SRGBToLinear(rgb);
        o_Color = vec4(rgb, outA * outerAlpha * clipMask);
        return;
    } else if (v_ShapeType == 8u) {
        float progress = clamp(v_Params.x / 127.5, 0.0, 1.0);
        float innerFrac = clamp(v_Params.y / 127.5, 0.0, 1.0);
        float outerR = v_HalfSize.x;
        float innerR = outerR * innerFrac;
        float dist = length(v_UV);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - (dist - outerR) / (aa * 2.0), 0.0, 1.0);
        float innerAlpha = (innerR > 0.5) ? clamp(0.5 - (innerR - dist) / (aa * 2.0), 0.0, 1.0) : 1.0;
        float startAngle = v_BorderColor.a * 6.2831853;
        float ang = atan(v_UV.y, v_UV.x);
        bool cw = (v_CornerMask & 1u) != 0u;
        bool inv = (v_CornerMask & 2u) != 0u;
        float rel = cw ? (ang - startAngle) : (startAngle - ang);
        rel = fract(rel / 6.2831853);
        float sectorDist = inv ? (rel - progress) : (progress - rel);
        float angAA = max(aa / max(dist, 1.0) / 6.2831853, 0.002);
        float angAlpha = (progress >= 0.999) ? 1.0 : clamp(0.5 + sectorDist / (angAA * 2.0), 0.0, 1.0);
        alpha = outerAlpha * innerAlpha * angAlpha;
    } else {
        vec4 tex = texture(u_Texture, v_UV);
        vec3 rgb = tex.rgb * v_Color.rgb;
        if (pc.u_IsSRGB != 0) rgb = SRGBToLinear(rgb);
        o_Color = vec4(rgb, tex.a * v_Color.a * clipMask);
        return;
    }

    vec3 outRgb = v_Color.rgb;
    if (pc.u_IsSRGB != 0) outRgb = SRGBToLinear(outRgb);
    o_Color = vec4(outRgb, v_Color.a * alpha * clipMask);
}
)";

ForgeShaderSource ForgePipelines::GetShaderSource(ForgePipelineType pipeline, ForgeShaderProfile profile) {
    (void)pipeline;
    ForgeShaderSource src{};
    if (profile == ForgeShaderProfile::GLSL_ES_300) {
        src.vertexSource = s_UnifiedVertexShader_ES300;
        src.fragmentSource = s_UnifiedFragmentShader_ES300;
        return src;
    }
    if (profile == ForgeShaderProfile::Vulkan_GLSL_450) {
        src.vertexSource = s_UnifiedVertexShader_Vulkan450;
        src.fragmentSource = s_UnifiedFragmentShader_Vulkan450;
        return src;
    }

    src.vertexSource = s_UnifiedVertexShader;
    src.fragmentSource = s_UnifiedFragmentShader;
    return src;
}

}
