#include "ForgeUI/Backend/ForgeBackend_Metal.h"
#include "ForgeUI/Core/ForgeGpuAnim.h"

#if defined(__APPLE__) && defined(FORGE_HAS_METAL) && FORGE_HAS_METAL

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <cstdio>
#include <cstring>
#include <vector>

namespace forge {

namespace {

struct alignas(16) MetalFrameConstants {
    float proj[16];
    int32_t textMode;
    float pxRange;
    float atlasInvSize[2];
    float gpuTime;
    float _pad[3];
};

static_assert(sizeof(MetalFrameConstants) == 96, "MetalFrameConstants must be 16-byte aligned");

// MSL unified uber-shader matching ForgeDrawVertex (32 bytes) and OpenGL/DX11 SDF/MSDF parity.
static const char* s_MetalUnifiedMSL = R"(
#include <metal_stdlib>
using namespace metal;

struct FrameConstants {
    float4x4 u_Proj;
    int u_TextMode;
    float u_PxRange;
    float2 u_AtlasInvSize;
    float u_Time;
    float3 u_Pad;
};

struct GpuAnimSlot {
    float4 startVal;
    float4 targetVal;
    float4 meta;
};

struct GpuPrimitive {
    float4 rect;
    uint colorRGBA;
    uint borderRGBAndClip;
    uint shapePacked;
    uint animAndAux;
};

struct VSInput {
    float2 pos       [[attribute(0)]];
    float2 uv        [[attribute(1)]];
    uint color       [[attribute(2)]];
    uint halfSizeQ   [[attribute(3)]];
    uint shapePacked [[attribute(4)]];
    uint clipIndex   [[attribute(5)]];
};

struct PSInput {
    float4 position [[position]];
    float2 v_Pos;
    float2 v_UV;
    float4 v_Color;
    float4 v_BorderColor;
    float2 v_Half [[flat]];
    float2 v_Param [[flat]];
    uint v_Shape [[flat]];
    uint v_Mask [[flat]];
    uint v_Clip [[flat]];
};

vertex PSInput VSMain(VSInput in [[stage_in]],
                      constant FrameConstants& frame [[buffer(1)]]) {
    PSInput o;
    o.v_Pos = in.pos;
    o.v_UV = in.uv;

    o.v_Color = float4(
        float((in.color >>  0u) & 0xFFu) / 255.0,
        float((in.color >>  8u) & 0xFFu) / 255.0,
        float((in.color >> 16u) & 0xFFu) / 255.0,
        float((in.color >> 24u) & 0xFFu) / 255.0
    );

    o.v_BorderColor = float4(
        float((in.clipIndex >>  7u) & 0xFFu) / 255.0,
        float((in.clipIndex >> 15u) & 0xFFu) / 255.0,
        float((in.clipIndex >> 23u) & 0xFFu) / 255.0,
        float((in.shapePacked >> 24u) & 0xFFu) / 255.0
    );

    float hw = float(in.halfSizeQ & 0xFFFFu) * 0.25;
    float hh = float((in.halfSizeQ >> 16u) & 0xFFFFu) * 0.25;
    o.v_Half = float2(hw, hh);

    float radius = float(in.shapePacked & 0xFFu) * 0.5;
    float borderOrBlur = float((in.shapePacked >> 8u) & 0xFFu) * 0.5;
    o.v_Param = float2(radius, borderOrBlur);

    o.v_Shape = (in.shapePacked >> 16u) & 0xFu;
    o.v_Mask  = (in.shapePacked >> 20u) & 0xFu;
    o.v_Clip  = in.clipIndex & 0x7Fu;

    o.position = frame.u_Proj * float4(in.pos, 0.0, 1.0);
    return o;
}

static float SelectCornerRadius(float2 p, float r, uint mask) {
    uint bit;
    if (p.x < 0.0) {
        bit = (p.y < 0.0) ? 1u : 8u;
    } else {
        bit = (p.y < 0.0) ? 2u : 4u;
    }
    return ((mask & bit) != 0u) ? r : 0.0;
}

static float RoundedBoxSDF(float2 p, float2 b, float r) {
    float rc = clamp(r, 0.0, min(b.x, b.y));
    float2 q = abs(p) - b + float2(rc, rc);
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rc;
}

static float Median(float r, float g, float b) {
    return max(min(r, g), min(max(r, g), b));
}

fragment float4 PSMain(PSInput in [[stage_in]],
                       constant FrameConstants& frame [[buffer(0)]],
                       constant float4* clipRects [[buffer(1)]],
                       texture2d<float> u_Texture [[texture(0)]],
                       sampler u_Sampler [[sampler(0)]]) {
    float2 uvDeriv = fwidth(in.v_UV);

    float clipMask = 1.0;
    if (in.v_Clip != 0u) {
        float4 clip = clipRects[in.v_Clip];
        float2 cMin = step(clip.xy, in.v_Pos);
        float2 cMax = step(in.v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }

    float alpha = 1.0;

    if (in.v_Shape == 0u) {
        alpha = 1.0;
    } else if (in.v_Shape == 1u) {
        float r = SelectCornerRadius(in.v_UV, in.v_Param.x, in.v_Mask);
        float d = RoundedBoxSDF(in.v_UV, in.v_Half, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (in.v_Shape == 2u) {
        float d = length(in.v_UV) - in.v_Param.x;
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (in.v_Shape == 3u) {
        float r = SelectCornerRadius(in.v_UV, in.v_Param.x, in.v_Mask);
        float d = RoundedBoxSDF(in.v_UV, in.v_Half, r);
        float w = max(in.v_Param.y, 0.5);
        float aa = max(max(uvDeriv.x, uvDeriv.y), 0.7);
        float outer = clamp(0.5 - d / aa, 0.0, 1.0);
        float inner = clamp(0.5 - (d + w) / aa, 0.0, 1.0);
        alpha = outer * (1.0 - inner);
    } else if (in.v_Shape == 4u) {
        float r = SelectCornerRadius(in.v_UV, in.v_Param.x, in.v_Mask);
        float d = RoundedBoxSDF(in.v_UV, in.v_Half, r);
        float blur = max(in.v_Param.y, 1.0);
        alpha = 1.0 - smoothstep(-blur * 0.25, blur, d);
        alpha *= alpha;
    } else if (in.v_Shape == 5u) {
        float4 s = u_Texture.sample(u_Sampler, in.v_UV);
        if (frame.u_TextMode == 1) {
            float sd = Median(s.r, s.g, s.b);
            float2 unitRange = float2(frame.u_PxRange) * frame.u_AtlasInvSize;
            float2 screenTexSize = float2(1.0) / max(uvDeriv, float2(1e-6));
            float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);
            float t = clamp(screenPxRange * (sd - 0.49) + 0.5, 0.0, 1.0);
            alpha = t * (1.14 - 0.14 * t);
        } else {
            alpha = s.a;
        }
    } else if (in.v_Shape == 7u) {
        float r = SelectCornerRadius(in.v_UV, in.v_Param.x, in.v_Mask);
        float d = RoundedBoxSDF(in.v_UV, in.v_Half, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
        float w = max(in.v_Param.y, 0.5);
        float innerAlpha = clamp(0.5 - (d + w) / (aa * 2.0), 0.0, 1.0);
        float bA = in.v_BorderColor.a * (1.0 - innerAlpha);
        float fA = in.v_Color.a * innerAlpha;
        float outA = bA + fA * (1.0 - bA);
        float3 outRGB = (outA > 1e-5) ? (in.v_BorderColor.rgb * bA + in.v_Color.rgb * fA * (1.0 - bA)) / outA : in.v_Color.rgb;
        return float4(outRGB, outA * outerAlpha * clipMask);
    } else if (in.v_Shape == 8u) {
        float progress = clamp(in.v_Param.x / 127.5, 0.0, 1.0);
        float innerFrac = clamp(in.v_Param.y / 127.5, 0.0, 1.0);
        float outerR = in.v_Half.x;
        float innerR = outerR * innerFrac;
        float dist = length(in.v_UV);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - (dist - outerR) / (aa * 2.0), 0.0, 1.0);
        float innerAlpha = (innerR > 0.5) ? clamp(0.5 - (innerR - dist) / (aa * 2.0), 0.0, 1.0) : 1.0;
        float startAngle = in.v_BorderColor.a * 6.2831853;
        float ang = atan2(in.v_UV.y, in.v_UV.x);
        bool cw = (in.v_Mask & 1u) != 0u;
        bool inv = (in.v_Mask & 2u) != 0u;
        float rel = cw ? (ang - startAngle) : (startAngle - ang);
        rel = fract(rel / 6.2831853);
        float sectorDist = inv ? (rel - progress) : (progress - rel);
        float angAA = max(aa / max(dist, 1.0) / 6.2831853, 0.002);
        float angAlpha = (progress >= 0.999) ? 1.0 : clamp(0.5 + sectorDist / (angAA * 2.0), 0.0, 1.0);
        alpha = outerAlpha * innerAlpha * angAlpha;
    } else {
        float4 tex = u_Texture.sample(u_Sampler, in.v_UV);
        return float4(tex.rgb * in.v_Color.rgb, tex.a * in.v_Color.a * clipMask);
    }

    return float4(in.v_Color.rgb, in.v_Color.a * alpha * clipMask);
}

fragment float4 PS_SDF(PSInput in [[stage_in]],
                       constant FrameConstants& frame [[buffer(0)]],
                       constant float4* clipRects [[buffer(1)]]) {
    (void)frame;
    float clipMask = 1.0;
    if (in.v_Clip != 0u) {
        float4 clip = clipRects[in.v_Clip];
        float2 cMin = step(clip.xy, in.v_Pos);
        float2 cMax = step(in.v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }

    if (in.v_Shape == 0u) {
        return float4(in.v_Color.rgb, in.v_Color.a * clipMask);
    }

    float2 uvDeriv = fwidth(in.v_UV);
    float alpha = 1.0;

    if (in.v_Shape == 1u) {
        float r = SelectCornerRadius(in.v_UV, in.v_Param.x, in.v_Mask);
        float d = RoundedBoxSDF(in.v_UV, in.v_Half, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (in.v_Shape == 2u) {
        float d = length(in.v_UV) - in.v_Param.x;
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (in.v_Shape == 3u) {
        float r = SelectCornerRadius(in.v_UV, in.v_Param.x, in.v_Mask);
        float d = RoundedBoxSDF(in.v_UV, in.v_Half, r);
        float w = max(in.v_Param.y, 0.5);
        float aa = max(max(uvDeriv.x, uvDeriv.y), 0.7);
        float outer = clamp(0.5 - d / aa, 0.0, 1.0);
        float inner = clamp(0.5 - (d + w) / aa, 0.0, 1.0);
        alpha = outer * (1.0 - inner);
    } else if (in.v_Shape == 4u) {
        float r = SelectCornerRadius(in.v_UV, in.v_Param.x, in.v_Mask);
        float d = RoundedBoxSDF(in.v_UV, in.v_Half, r);
        float blur = max(in.v_Param.y, 1.0);
        alpha = 1.0 - smoothstep(-blur * 0.25, blur, d);
        alpha *= alpha;
    } else if (in.v_Shape == 7u) {
        float r = SelectCornerRadius(in.v_UV, in.v_Param.x, in.v_Mask);
        float d = RoundedBoxSDF(in.v_UV, in.v_Half, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
        float w = max(in.v_Param.y, 0.5);
        float innerAlpha = clamp(0.5 - (d + w) / (aa * 2.0), 0.0, 1.0);
        float bA = in.v_BorderColor.a * (1.0 - innerAlpha);
        float fA = in.v_Color.a * innerAlpha;
        float outA = bA + fA * (1.0 - bA);
        float3 outRGB = (outA > 1e-5) ? (in.v_BorderColor.rgb * bA + in.v_Color.rgb * fA * (1.0 - bA)) / outA : in.v_Color.rgb;
        return float4(outRGB, outA * outerAlpha * clipMask);
    }

    return float4(in.v_Color.rgb, in.v_Color.a * alpha * clipMask);
}

fragment float4 PS_Text(PSInput in [[stage_in]],
                        constant FrameConstants& frame [[buffer(0)]],
                        constant float4* clipRects [[buffer(1)]],
                        texture2d<float> u_Texture [[texture(0)]],
                        sampler u_Sampler [[sampler(0)]]) {
    float clipMask = 1.0;
    if (in.v_Clip != 0u) {
        float4 clip = clipRects[in.v_Clip];
        float2 cMin = step(clip.xy, in.v_Pos);
        float2 cMax = step(in.v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }

    float4 s = u_Texture.sample(u_Sampler, in.v_UV);
    float alpha;
    if (frame.u_TextMode == 1) {
        float2 uvDeriv = fwidth(in.v_UV);
        float sd = Median(s.r, s.g, s.b);
        float2 unitRange = float2(frame.u_PxRange) * frame.u_AtlasInvSize;
        float2 screenTexSize = float2(1.0) / max(uvDeriv, float2(1e-6));
        float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);
        float t = clamp(screenPxRange * (sd - 0.49) + 0.5, 0.0, 1.0);
        alpha = t * (1.14 - 0.14 * t);
    } else {
        alpha = s.a;
    }
    return float4(in.v_Color.rgb, in.v_Color.a * alpha * clipMask);
}

fragment float4 PS_Textured(PSInput in [[stage_in]],
                            constant float4* clipRects [[buffer(1)]],
                            texture2d<float> u_Texture [[texture(0)]],
                            sampler u_Sampler [[sampler(0)]]) {
    float clipMask = 1.0;
    if (in.v_Clip != 0u) {
        float4 clip = clipRects[in.v_Clip];
        float2 cMin = step(clip.xy, in.v_Pos);
        float2 cMax = step(in.v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }
    float4 tex = u_Texture.sample(u_Sampler, in.v_UV);
    return float4(tex.rgb * in.v_Color.rgb, tex.a * in.v_Color.a * clipMask);
}

static float EvalAnimFactor(float4 meta, float now) {
    float elapsed = now - meta.x;
    if (elapsed <= 0.0) return 0.0;
    uint curve = as_type<uint>(meta.z);
    float dur = max(meta.y, 1e-5);
    if (curve == 1u) {
        return clamp(elapsed / dur, 0.0, 1.0);
    } else if (curve == 2u) {
        float u = clamp(elapsed / dur, 0.0, 1.0);
        float inv = 1.0 - u;
        return 1.0 - inv * inv * inv;
    } else if (curve == 3u) {
        float f = 1.0 - exp(-dur * elapsed);
        return (f >= 0.9995) ? 1.0 : f;
    } else if (curve == 4u) {
        float wt = dur * elapsed;
        float f = 1.0 - (1.0 + wt) * exp(-wt);
        return (f >= 0.9995) ? 1.0 : f;
    }
    return 1.0;
}

vertex PSInput VSSceneMain(uint vid [[vertex_id]],
                           uint iid [[instance_id]],
                           device const GpuPrimitive* prims [[buffer(0)]],
                           constant FrameConstants& frame [[buffer(1)]],
                           constant GpuAnimSlot* anims [[buffer(2)]]) {
    GpuPrimitive p = prims[iid];
    float4 rect = p.rect;
    float4 col = float4(
        float((p.colorRGBA >>  0u) & 0xFFu) / 255.0,
        float((p.colorRGBA >>  8u) & 0xFFu) / 255.0,
        float((p.colorRGBA >> 16u) & 0xFFu) / 255.0,
        float((p.colorRGBA >> 24u) & 0xFFu) / 255.0
    );
    uint shapePacked = p.shapePacked;

    uint animSlot = p.animAndAux & 0xFFFFu;
    if (animSlot > 0u && animSlot <= 256u) {
        GpuAnimSlot slot = anims[animSlot - 1u];
        uint curve = as_type<uint>(slot.meta.z);
        if (curve != 0u) {
            float f = EvalAnimFactor(slot.meta, frame.u_Time);
            float4 val = mix(slot.startVal, slot.targetVal, f);
            uint field = as_type<uint>(slot.meta.w);
            if (field == 0u) col.a = clamp(val.x, 0.0, 1.0);
            else if (field == 1u) col = clamp(val, 0.0, 1.0);
            else if (field == 2u) rect.z *= clamp(val.x, 0.0, 1.0);
            else if (field == 3u) {
                uint prQ = (uint)(clamp(val.x, 0.0, 1.0) * 255.0 + 0.5);
                shapePacked = (shapePacked & 0xFFFFFF00u) | (prQ & 0xFFu);
            } else if (field == 4u) rect.xy += val.xy;
        }
    }

    float2 corner = float2(float(vid & 1u), float((vid >> 1u) & 1u));
    float2 pos = rect.xy + corner * rect.zw;

    PSInput o;
    o.v_Pos = pos;
    o.v_UV = (corner - float2(0.5)) * rect.zw;
    o.v_Color = col;
    o.v_BorderColor = float4(
        float((p.borderRGBAndClip >>  7u) & 0xFFu) / 255.0,
        float((p.borderRGBAndClip >> 15u) & 0xFFu) / 255.0,
        float((p.borderRGBAndClip >> 23u) & 0xFFu) / 255.0,
        float((shapePacked >> 24u) & 0xFFu) / 255.0
    );
    o.v_Half = rect.zw * 0.5;
    o.v_Param = float2(
        float(shapePacked & 0xFFu) * 0.5,
        float((shapePacked >> 8u) & 0xFFu) * 0.5
    );
    o.v_Shape = (shapePacked >> 16u) & 0xFu;
    o.v_Mask  = (shapePacked >> 20u) & 0xFu;
    o.v_Clip  = p.borderRGBAndClip & 0x7Fu;
    o.position = frame.u_Proj * float4(pos, 0.0, 1.0);
    return o;
}
)";

static void ExpandRGBToRGBA(uint32_t width, uint32_t height, const uint8_t* rgb, std::vector<uint8_t>& outRgba) {
    const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
    outRgba.resize(pixelCount * 4);
    for (size_t i = 0; i < pixelCount; ++i) {
        outRgba[i * 4 + 0] = rgb[i * 3 + 0];
        outRgba[i * 4 + 1] = rgb[i * 3 + 1];
        outRgba[i * 4 + 2] = rgb[i * 3 + 2];
        outRgba[i * 4 + 3] = 255;
    }
}

} // namespace

ForgeBackend_Metal::ForgeBackend_Metal()
    : m_Device(nullptr)
    , m_Encoder(nullptr)
    , m_PipelineStates{}
    , m_SamplerState(nullptr)
    , m_VertexBuffer(nullptr)
    , m_IndexBuffer(nullptr)
    , m_ClipBuffer(nullptr)
    , m_ColorPixelFormat(static_cast<uint32_t>(MTLPixelFormatBGRA8Unorm))
    , m_VertexBufferCapacity(0)
    , m_IndexBufferCapacity(0)
    , m_DisplayWidth(1920)
    , m_DisplayHeight(1080)
    , m_ScaleX(1.0f)
    , m_ScaleY(1.0f)
    , m_TextMode(0)
    , m_PxRange(4.0f)
    , m_AtlasInvSize(1.0f / 256.0f)
    , m_Stats{} {
}

ForgeBackend_Metal::~ForgeBackend_Metal() {
    Shutdown();
}

void ForgeBackend_Metal::SetDevice(void* mtlDevice) {
    if (m_Device != mtlDevice) {
        InvalidatePipelineObjects();
        m_Device = mtlDevice;
    }
}

void ForgeBackend_Metal::SetRenderEncoder(void* mtlRenderCommandEncoder) {
    m_Encoder = mtlRenderCommandEncoder;
}

void ForgeBackend_Metal::SetColorPixelFormat(uint32_t mtlPixelFormat) {
    if (m_ColorPixelFormat != mtlPixelFormat) {
        InvalidatePipelineObjects();
        m_ColorPixelFormat = mtlPixelFormat;
    }
}

void ForgeBackend_Metal::SetDisplayScale(float scaleX, float scaleY) {
    m_ScaleX = (scaleX > 0.0f) ? scaleX : 1.0f;
    m_ScaleY = (scaleY > 0.0f) ? scaleY : 1.0f;
}

void ForgeBackend_Metal::SetTextMode(int32_t mode, float pxRange, float atlasSize) {
    m_TextMode = mode;
    m_PxRange = (pxRange > 0.0f) ? pxRange : 4.0f;
    m_AtlasInvSize = (atlasSize > 0.0f) ? (1.0f / atlasSize) : (1.0f / 256.0f);
}

bool ForgeBackend_Metal::CreatePipelineObjects() {
    if (!m_Device) return true; // Headless mode
    if (m_PipelineStates[static_cast<size_t>(ForgePipelineType::Unified)]) return true;

    id<MTLDevice> device = (__bridge id<MTLDevice>)m_Device;
    NSError* error = nil;
    NSString* src = [NSString stringWithUTF8String:s_MetalUnifiedMSL];
    id<MTLLibrary> library = [device newLibraryWithSource:src options:nil error:&error];
    if (!library) {
        printf("[ForgeUI Metal Error] MSL compilation failed: %s\n",
               error ? [[error localizedDescription] UTF8String] : "unknown");
        return false;
    }

    id<MTLFunction> vsFunc = [library newFunctionWithName:@"VSMain"];
    if (!vsFunc) {
        printf("[ForgeUI Metal Error] Failed to find VSMain in MSL library.\n");
        return false;
    }

    MTLVertexDescriptor* vd = [[MTLVertexDescriptor alloc] init];
    vd.attributes[0].format = MTLVertexFormatFloat2;
    vd.attributes[0].offset = offsetof(ForgeDrawVertex, pos);
    vd.attributes[0].bufferIndex = 0;

    vd.attributes[1].format = MTLVertexFormatFloat2;
    vd.attributes[1].offset = offsetof(ForgeDrawVertex, uv);
    vd.attributes[1].bufferIndex = 0;

    vd.attributes[2].format = MTLVertexFormatUInt;
    vd.attributes[2].offset = offsetof(ForgeDrawVertex, color);
    vd.attributes[2].bufferIndex = 0;

    vd.attributes[3].format = MTLVertexFormatUInt;
    vd.attributes[3].offset = offsetof(ForgeDrawVertex, halfSizeQ);
    vd.attributes[3].bufferIndex = 0;

    vd.attributes[4].format = MTLVertexFormatUInt;
    vd.attributes[4].offset = offsetof(ForgeDrawVertex, shapePacked);
    vd.attributes[4].bufferIndex = 0;

    vd.attributes[5].format = MTLVertexFormatUInt;
    vd.attributes[5].offset = offsetof(ForgeDrawVertex, clipIndex);
    vd.attributes[5].bufferIndex = 0;

    vd.layouts[0].stride = sizeof(ForgeDrawVertex);
    vd.layouts[0].stepFunction = MTLVertexStepFunctionPerVertex;

    static NSString* const kPSEntries[static_cast<size_t>(ForgePipelineType::Count)] = {
        @"PS_SDF",
        @"PS_Text",
        @"PS_Textured",
        @"PSMain"
    };

    for (size_t i = 0; i < static_cast<size_t>(ForgePipelineType::Count); ++i) {
        id<MTLFunction> psFunc = [library newFunctionWithName:kPSEntries[i]];
        if (!psFunc) {
            printf("[ForgeUI Metal Error] Failed to find %s in MSL library.\n", [kPSEntries[i] UTF8String]);
            InvalidatePipelineObjects();
            return false;
        }

        MTLRenderPipelineDescriptor* pDesc = [[MTLRenderPipelineDescriptor alloc] init];
        pDesc.vertexFunction = vsFunc;
        pDesc.fragmentFunction = psFunc;
        pDesc.vertexDescriptor = vd;
        pDesc.colorAttachments[0].pixelFormat = static_cast<MTLPixelFormat>(m_ColorPixelFormat);
        pDesc.colorAttachments[0].blendingEnabled = YES;
        pDesc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
        pDesc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
        pDesc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
        pDesc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
        pDesc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
        pDesc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;

        id<MTLRenderPipelineState> pso = [device newRenderPipelineStateWithDescriptor:pDesc error:&error];
        if (!pso) {
            printf("[ForgeUI Metal Error] Pipeline creation (%s) failed: %s\n",
                   [kPSEntries[i] UTF8String],
                   error ? [[error localizedDescription] UTF8String] : "unknown");
            InvalidatePipelineObjects();
            return false;
        }
        m_PipelineStates[i] = (void*)CFBridgingRetain(pso);
    }

    MTLSamplerDescriptor* sDesc = [[MTLSamplerDescriptor alloc] init];
    sDesc.minFilter = MTLSamplerMinMagFilterLinear;
    sDesc.magFilter = MTLSamplerMinMagFilterLinear;
    sDesc.sAddressMode = MTLSamplerAddressModeClampToEdge;
    sDesc.tAddressMode = MTLSamplerAddressModeClampToEdge;
    id<MTLSamplerState> sampler = [device newSamplerStateWithDescriptor:sDesc];

    id<MTLBuffer> clipBuf = [device newBufferWithLength:(FORGE_MAX_CLIP_RECTS_PER_BATCH * sizeof(ForgeVec4))
                                                options:MTLResourceStorageModeShared];
    id<MTLBuffer> animBuf = [device newBufferWithLength:(FORGE_MAX_GPU_ANIMS * sizeof(ForgeGpuAnimSlot))
                                                options:MTLResourceStorageModeShared];

    id<MTLFunction> sceneVsFunc = [library newFunctionWithName:@"VSSceneMain"];
    id<MTLFunction> unifiedPsFunc = [library newFunctionWithName:@"PSMain"];
    if (sceneVsFunc && unifiedPsFunc) {
        MTLRenderPipelineDescriptor* spDesc = [[MTLRenderPipelineDescriptor alloc] init];
        spDesc.vertexFunction = sceneVsFunc;
        spDesc.fragmentFunction = unifiedPsFunc;
        spDesc.colorAttachments[0].pixelFormat = static_cast<MTLPixelFormat>(m_ColorPixelFormat);
        spDesc.colorAttachments[0].blendingEnabled = YES;
        spDesc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
        spDesc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
        spDesc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
        spDesc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
        spDesc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
        spDesc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
        id<MTLRenderPipelineState> spso = [device newRenderPipelineStateWithDescriptor:spDesc error:&error];
        if (spso) {
            m_ScenePipelineState = (void*)CFBridgingRetain(spso);
        }
    }

    m_SamplerState = (void*)CFBridgingRetain(sampler);
    m_ClipBuffer = (void*)CFBridgingRetain(clipBuf);
    m_AnimBuffer = (void*)CFBridgingRetain(animBuf);
    return true;
}

void ForgeBackend_Metal::InvalidatePipelineObjects() {
    for (size_t i = 0; i < static_cast<size_t>(ForgePipelineType::Count); ++i) {
        if (m_PipelineStates[i]) { CFBridgingRelease(m_PipelineStates[i]); m_PipelineStates[i] = nullptr; }
    }
    if (m_ScenePipelineState) { CFBridgingRelease(m_ScenePipelineState); m_ScenePipelineState = nullptr; }
    if (m_SceneBuffer)        { CFBridgingRelease(m_SceneBuffer);        m_SceneBuffer = nullptr; }
    if (m_AnimBuffer)         { CFBridgingRelease(m_AnimBuffer);         m_AnimBuffer = nullptr; }
    m_SceneCapacity = 0;
    if (m_SamplerState)  { CFBridgingRelease(m_SamplerState);  m_SamplerState = nullptr; }
    if (m_VertexBuffer)  { CFBridgingRelease(m_VertexBuffer);  m_VertexBuffer = nullptr; }
    if (m_IndexBuffer)   { CFBridgingRelease(m_IndexBuffer);   m_IndexBuffer = nullptr; }
    if (m_ClipBuffer)    { CFBridgingRelease(m_ClipBuffer);    m_ClipBuffer = nullptr; }
    m_VertexBufferCapacity = 0;
    m_IndexBufferCapacity = 0;
}

bool ForgeBackend_Metal::Initialize() {
    return CreatePipelineObjects();
}

void ForgeBackend_Metal::Shutdown() {
    InvalidatePipelineObjects();
}

void ForgeBackend_Metal::BeginFrame(uint32_t displayWidth, uint32_t displayHeight) {
    m_DisplayWidth = displayWidth;
    m_DisplayHeight = displayHeight;
}

void ForgeBackend_Metal::RenderDrawList(const ForgeDrawList* drawList) {
    if (!drawList || drawList->GetCommandCount() == 0 || !m_Device || !m_Encoder) {
        return;
    }
    if (!m_PipelineStates[static_cast<size_t>(ForgePipelineType::Unified)] && !CreatePipelineObjects()) {
        return;
    }

    const uint32_t vertexCount = drawList->GetVertexCount();
    const uint32_t indexCount = drawList->GetIndexCount();
    if (vertexCount == 0 || indexCount == 0) return;

    id<MTLDevice> device = (__bridge id<MTLDevice>)m_Device;
    id<MTLRenderCommandEncoder> encoder = (__bridge id<MTLRenderCommandEncoder>)m_Encoder;
    id<MTLSamplerState> sampler = (__bridge id<MTLSamplerState>)m_SamplerState;
    id<MTLBuffer> clipBuf = (__bridge id<MTLBuffer>)m_ClipBuffer;

    const size_t vboBytes = static_cast<size_t>(vertexCount) * sizeof(ForgeDrawVertex);
    const size_t iboBytes = static_cast<size_t>(indexCount) * sizeof(uint16_t);

    if (!m_VertexBuffer || m_VertexBufferCapacity < vertexCount) {
        if (m_VertexBuffer) CFBridgingRelease(m_VertexBuffer);
        m_VertexBufferCapacity = vertexCount + 2048;
        id<MTLBuffer> vb = [device newBufferWithLength:(m_VertexBufferCapacity * sizeof(ForgeDrawVertex))
                                               options:MTLResourceStorageModeShared];
        m_VertexBuffer = (void*)CFBridgingRetain(vb);
    }
    if (!m_IndexBuffer || m_IndexBufferCapacity < indexCount) {
        if (m_IndexBuffer) CFBridgingRelease(m_IndexBuffer);
        m_IndexBufferCapacity = indexCount + 4096;
        id<MTLBuffer> ib = [device newBufferWithLength:(m_IndexBufferCapacity * sizeof(uint16_t))
                                               options:MTLResourceStorageModeShared];
        m_IndexBuffer = (void*)CFBridgingRetain(ib);
    }

    id<MTLBuffer> vb = (__bridge id<MTLBuffer>)m_VertexBuffer;
    id<MTLBuffer> ib = (__bridge id<MTLBuffer>)m_IndexBuffer;
    std::memcpy([vb contents], drawList->GetVertices(), vboBytes);
    std::memcpy([ib contents], drawList->GetIndices(), iboBytes);

    m_Stats.drawCallCount = 0;
    m_Stats.vertexCount = vertexCount;
    m_Stats.indexCount = indexCount;
    m_Stats.vboBytes = static_cast<uint32_t>(vboBytes);
    m_Stats.iboBytes = static_cast<uint32_t>(iboBytes);
    m_Stats.vboCapacity = m_VertexBufferCapacity * static_cast<uint32_t>(sizeof(ForgeDrawVertex));
    m_Stats.iboCapacity = m_IndexBufferCapacity * static_cast<uint32_t>(sizeof(uint16_t));

    const float scaleX = (m_ScaleX > 0.0f) ? m_ScaleX : 1.0f;
    const float scaleY = (m_ScaleY > 0.0f) ? m_ScaleY : 1.0f;
    const float L = 0.0f;
    const float R = static_cast<float>(m_DisplayWidth) / scaleX;
    const float T = 0.0f;
    const float B = static_cast<float>(m_DisplayHeight) / scaleY;

    MetalFrameConstants fc{};
    // Column-major for MSL float4x4 * float4
    fc.proj[0]  = 2.0f / (R - L);     fc.proj[1]  = 0.0f;              fc.proj[2]  = 0.0f; fc.proj[3]  = 0.0f;
    fc.proj[4]  = 0.0f;               fc.proj[5]  = 2.0f / (T - B);    fc.proj[6]  = 0.0f; fc.proj[7]  = 0.0f;
    fc.proj[8]  = 0.0f;               fc.proj[9]  = 0.0f;              fc.proj[10] = 0.5f; fc.proj[11] = 0.0f;
    fc.proj[12] = (R + L) / (L - R);  fc.proj[13] = (T + B) / (B - T); fc.proj[14] = 0.5f; fc.proj[15] = 1.0f;
    fc.textMode = m_TextMode;
    fc.pxRange = m_PxRange;
    fc.atlasInvSize[0] = m_AtlasInvSize;
    fc.atlasInvSize[1] = m_AtlasInvSize;

    MTLViewport vp = { 0.0, 0.0, static_cast<double>(m_DisplayWidth), static_cast<double>(m_DisplayHeight), 0.0, 1.0 };
    [encoder setViewport:vp];
    [encoder setCullMode:MTLCullModeNone];
    [encoder setVertexBuffer:vb offset:0 atIndex:0];
    [encoder setVertexBytes:&fc length:sizeof(fc) atIndex:1];
    [encoder setFragmentBytes:&fc length:sizeof(fc) atIndex:0];
    [encoder setFragmentBuffer:clipBuf offset:0 atIndex:1];
    [encoder setFragmentSamplerState:sampler atIndex:0];

    const ForgeVec4* clipRects = drawList->GetClipRects();
    const uint32_t totalClips = drawList->GetClipRectCount();
    uint32_t uploadedClipBase = 0xFFFFFFFFu;
    uint32_t uploadedClipCount = 0;
    uint64_t currentTexture = static_cast<uint64_t>(-1);
    uint32_t currentPipe = 0xFFFFFFFFu;

    const uint32_t cmdCount = drawList->GetCommandCount();
    const ForgeDrawCmd* cmds = drawList->GetCommands();

    for (uint32_t i = 0; i < cmdCount; ++i) {
        const ForgeDrawCmd& cmd = cmds[i];
        if (cmd.reserved != 0) {
            drawList->InvokeCallback(cmd);
            currentTexture = static_cast<uint64_t>(-1);
            currentPipe = 0xFFFFFFFFu;
            continue;
        }
        if (cmd.elemCount == 0) continue;

        uint32_t pipeIdx = static_cast<uint32_t>(cmd.pipeline);
        if (pipeIdx >= static_cast<uint32_t>(ForgePipelineType::Count)) {
            pipeIdx = static_cast<uint32_t>(ForgePipelineType::Unified);
        }
        if (pipeIdx != currentPipe) {
            id<MTLRenderPipelineState> pso = (__bridge id<MTLRenderPipelineState>)m_PipelineStates[pipeIdx];
            [encoder setRenderPipelineState:pso];
            currentPipe = pipeIdx;
        }

        if (clipRects && cmd.clipCount > 0 &&
            (cmd.clipBase != uploadedClipBase || cmd.clipCount != uploadedClipCount)) {
            uint32_t count = cmd.clipCount;
            if (count > FORGE_MAX_CLIP_RECTS_PER_BATCH) count = FORGE_MAX_CLIP_RECTS_PER_BATCH;
            if (cmd.clipBase + count <= totalClips) {
                std::memcpy([clipBuf contents], clipRects + cmd.clipBase, count * sizeof(ForgeVec4));
                uploadedClipBase = cmd.clipBase;
                uploadedClipCount = count;
            }
        }

        if (cmd.textureHandle != 0 && cmd.textureHandle != currentTexture) {
            id<MTLTexture> tex = (__bridge id<MTLTexture>)reinterpret_cast<void*>(static_cast<uintptr_t>(cmd.textureHandle));
            [encoder setFragmentTexture:tex atIndex:0];
            currentTexture = cmd.textureHandle;
        }

        [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                            indexCount:cmd.elemCount
                             indexType:MTLIndexTypeUInt16
                           indexBuffer:ib
                     indexBufferOffset:static_cast<NSUInteger>(cmd.elemOffset) * sizeof(uint16_t)
                         instanceCount:1
                            baseVertex:static_cast<NSInteger>(cmd.baseVertex)
                          baseInstance:0];
        m_Stats.drawCallCount++;
    }
}

void ForgeBackend_Metal::EndFrame() {}

void ForgeBackend_Metal::SyncSceneBuffer(const ForgeGpuPrimitive* data, uint32_t count,
                                         const ForgeDirtyRange* dirtyRanges, uint32_t rangeCount) {
    m_Stats.sceneUploadBytes = 0;
    if (!m_Device || !data || count == 0) return;
    id<MTLDevice> device = (__bridge id<MTLDevice>)m_Device;
    if (!m_SceneBuffer || count > m_SceneCapacity) {
        if (m_SceneBuffer) CFBridgingRelease(m_SceneBuffer);
        m_SceneCapacity = count + 256u;
        id<MTLBuffer> buf = [device newBufferWithLength:(m_SceneCapacity * sizeof(ForgeGpuPrimitive))
                                                options:MTLResourceStorageModeShared];
        m_SceneBuffer = (void*)CFBridgingRetain(buf);
        const size_t fullBytes = static_cast<size_t>(count) * sizeof(ForgeGpuPrimitive);
        std::memcpy([buf contents], data, fullBytes);
        m_Stats.sceneUploadBytes = static_cast<uint32_t>(fullBytes);
    } else if (dirtyRanges && rangeCount > 0) {
        id<MTLBuffer> buf = (__bridge id<MTLBuffer>)m_SceneBuffer;
        auto* dst = static_cast<ForgeGpuPrimitive*>([buf contents]);
        for (uint32_t i = 0; i < rangeCount; ++i) {
            uint32_t first = dirtyRanges[i].first;
            uint32_t cnt = dirtyRanges[i].count;
            if (first >= count) continue;
            if (first + cnt > count) cnt = count - first;
            const size_t sz = static_cast<size_t>(cnt) * sizeof(ForgeGpuPrimitive);
            std::memcpy(dst + first, data + first, sz);
            m_Stats.sceneUploadBytes += static_cast<uint32_t>(sz);
        }
    }
}

void ForgeBackend_Metal::SyncGpuAnimSlots(const void* slots, uint32_t slotCount) {
    if (!m_AnimBuffer || !slots || slotCount == 0) return;
    uint32_t n = slotCount > FORGE_MAX_GPU_ANIMS ? FORGE_MAX_GPU_ANIMS : slotCount;
    id<MTLBuffer> animBuf = (__bridge id<MTLBuffer>)m_AnimBuffer;
    std::memcpy([animBuf contents], slots, static_cast<size_t>(n) * sizeof(ForgeGpuAnimSlot));
}

void ForgeBackend_Metal::RenderSceneBuffer(uint32_t count) {
    if (!m_Device || !m_Encoder || !m_ScenePipelineState || !m_SceneBuffer || count == 0) return;
    id<MTLRenderCommandEncoder> encoder = (__bridge id<MTLRenderCommandEncoder>)m_Encoder;
    id<MTLRenderPipelineState> spso = (__bridge id<MTLRenderPipelineState>)m_ScenePipelineState;
    id<MTLBuffer> sceneBuf = (__bridge id<MTLBuffer>)m_SceneBuffer;
    id<MTLBuffer> clipBuf = (__bridge id<MTLBuffer>)m_ClipBuffer;
    id<MTLBuffer> animBuf = (__bridge id<MTLBuffer>)m_AnimBuffer;

    const float scaleX = (m_ScaleX > 0.0f) ? m_ScaleX : 1.0f;
    const float scaleY = (m_ScaleY > 0.0f) ? m_ScaleY : 1.0f;
    const float L = 0.0f;
    const float R = static_cast<float>(m_DisplayWidth) / scaleX;
    const float T = 0.0f;
    const float B = static_cast<float>(m_DisplayHeight) / scaleY;

    MetalFrameConstants fc{};
    fc.proj[0]  = 2.0f / (R - L);     fc.proj[1]  = 0.0f;              fc.proj[2]  = 0.0f; fc.proj[3]  = 0.0f;
    fc.proj[4]  = 0.0f;               fc.proj[5]  = 2.0f / (T - B);    fc.proj[6]  = 0.0f; fc.proj[7]  = 0.0f;
    fc.proj[8]  = 0.0f;               fc.proj[9]  = 0.0f;              fc.proj[10] = 0.5f; fc.proj[11] = 0.0f;
    fc.proj[12] = (R + L) / (L - R);  fc.proj[13] = (T + B) / (B - T); fc.proj[14] = 0.5f; fc.proj[15] = 1.0f;
    fc.textMode = m_TextMode;
    fc.pxRange = m_PxRange;
    fc.atlasInvSize[0] = m_AtlasInvSize;
    fc.atlasInvSize[1] = m_AtlasInvSize;
    fc.gpuTime = m_GpuTime;

    MTLViewport vp = { 0.0, 0.0, static_cast<double>(m_DisplayWidth), static_cast<double>(m_DisplayHeight), 0.0, 1.0 };
    [encoder setViewport:vp];
    [encoder setCullMode:MTLCullModeNone];
    [encoder setRenderPipelineState:spso];
    [encoder setVertexBuffer:sceneBuf offset:0 atIndex:0];
    [encoder setVertexBytes:&fc length:sizeof(fc) atIndex:1];
    [encoder setVertexBuffer:animBuf offset:0 atIndex:2];
    [encoder setFragmentBytes:&fc length:sizeof(fc) atIndex:0];
    [encoder setFragmentBuffer:clipBuf offset:0 atIndex:1];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4 instanceCount:count];

    m_Stats.drawCallCount = 1;
    m_Stats.vertexCount = count * 4;
    m_Stats.indexCount = 0;
}

uint64_t ForgeBackend_Metal::CreateTexture(uint32_t width, uint32_t height, const uint8_t* pixels, bool isRGBA) {
    if (!m_Device || width == 0 || height == 0) return 0;

    id<MTLDevice> device = (__bridge id<MTLDevice>)m_Device;
    MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                                    width:width
                                                                                   height:height
                                                                                mipmapped:NO];
    desc.usage = MTLTextureUsageShaderRead;
    id<MTLTexture> tex = [device newTextureWithDescriptor:desc];
    if (!tex) return 0;

    if (pixels) {
        std::vector<uint8_t> expanded;
        const uint8_t* uploadData = pixels;
        if (!isRGBA) {
            ExpandRGBToRGBA(width, height, pixels, expanded);
            uploadData = expanded.data();
        }
        MTLRegion region = MTLRegionMake2D(0, 0, width, height);
        [tex replaceRegion:region mipmapLevel:0 withBytes:uploadData bytesPerRow:(width * 4)];
    }

    return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(CFBridgingRetain(tex)));
}

void ForgeBackend_Metal::UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const uint8_t* pixels) {
    if (!handle || !pixels || width == 0 || height == 0) return;
    id<MTLTexture> tex = (__bridge id<MTLTexture>)reinterpret_cast<void*>(static_cast<uintptr_t>(handle));
    MTLRegion region = MTLRegionMake2D(x, y, width, height);
    [tex replaceRegion:region mipmapLevel:0 withBytes:pixels bytesPerRow:(width * 4)];
}

void ForgeBackend_Metal::DestroyTexture(uint64_t handle) {
    if (!handle) return;
    CFBridgingRelease(reinterpret_cast<void*>(static_cast<uintptr_t>(handle)));
}

} // namespace forge

#endif
