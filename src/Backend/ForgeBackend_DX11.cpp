#include "ForgeUI/Backend/ForgeBackend_DX11.h"
#include "ForgeUI/Core/ForgeGpuAnim.h"

#if defined(_WIN32) && defined(FORGE_HAS_DX11) && FORGE_HAS_DX11

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstring>
#include <vector>

namespace forge {

namespace {

template <typename T>
inline void SafeRelease(T*& ptr) noexcept {
    if (ptr) {
        ptr->Release();
        ptr = nullptr;
    }
}

struct alignas(16) DX11FrameConstants {
    float proj[4][4];
    int32_t textMode;
    float pxRange;
    float atlasInvSize[2];
    float gpuTime;
    float _pad[3];
};

static_assert(sizeof(DX11FrameConstants) == 96, "DX11FrameConstants must be 16-byte aligned");

struct DX11StateBackup {
    UINT scissorRectsCount = 0;
    UINT viewportsCount = 0;
    D3D11_RECT scissorRects[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE] = {};
    D3D11_VIEWPORT viewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE] = {};
    ID3D11RasterizerState* rs = nullptr;
    ID3D11BlendState* blendState = nullptr;
    FLOAT blendFactor[4] = {};
    UINT sampleMask = 0;
    UINT stencilRef = 0;
    ID3D11DepthStencilState* depthStencilState = nullptr;
    ID3D11ShaderResourceView* psShaderResource = nullptr;
    ID3D11SamplerState* psSampler = nullptr;
    ID3D11PixelShader* ps = nullptr;
    ID3D11VertexShader* vs = nullptr;
    UINT psInstancesCount = 0;
    UINT vsInstancesCount = 0;
    ID3D11ClassInstance* psInstances[256] = {};
    ID3D11ClassInstance* vsInstances[256] = {};
    D3D11_PRIMITIVE_TOPOLOGY primitiveTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    ID3D11Buffer* indexBuffer = nullptr;
    ID3D11Buffer* vertexBuffer = nullptr;
    ID3D11Buffer* vsConstantBuffer = nullptr;
    ID3D11Buffer* psConstantBuffers[2] = {};
    UINT indexBufferOffset = 0;
    UINT vertexBufferStride = 0;
    UINT vertexBufferOffset = 0;
    DXGI_FORMAT indexBufferFormat = DXGI_FORMAT_UNKNOWN;
    ID3D11InputLayout* inputLayout = nullptr;

    void Capture(ID3D11DeviceContext* ctx) {
        scissorRectsCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        viewportsCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        ctx->RSGetScissorRects(&scissorRectsCount, scissorRects);
        ctx->RSGetViewports(&viewportsCount, viewports);
        ctx->RSGetState(&rs);
        ctx->OMGetBlendState(&blendState, blendFactor, &sampleMask);
        ctx->OMGetDepthStencilState(&depthStencilState, &stencilRef);
        ctx->PSGetShaderResources(0, 1, &psShaderResource);
        ctx->PSGetSamplers(0, 1, &psSampler);
        psInstancesCount = 256;
        vsInstancesCount = 256;
        ctx->PSGetShader(&ps, psInstances, &psInstancesCount);
        ctx->VSGetShader(&vs, vsInstances, &vsInstancesCount);
        ctx->VSGetConstantBuffers(0, 1, &vsConstantBuffer);
        ctx->PSGetConstantBuffers(0, 2, psConstantBuffers);
        ctx->IAGetPrimitiveTopology(&primitiveTopology);
        ctx->IAGetIndexBuffer(&indexBuffer, &indexBufferFormat, &indexBufferOffset);
        ctx->IAGetVertexBuffers(0, 1, &vertexBuffer, &vertexBufferStride, &vertexBufferOffset);
        ctx->IAGetInputLayout(&inputLayout);
    }

    void Restore(ID3D11DeviceContext* ctx) {
        ctx->RSSetScissorRects(scissorRectsCount, scissorRects);
        ctx->RSSetViewports(viewportsCount, viewports);
        ctx->RSSetState(rs); SafeRelease(rs);
        ctx->OMSetBlendState(blendState, blendFactor, sampleMask); SafeRelease(blendState);
        ctx->OMSetDepthStencilState(depthStencilState, stencilRef); SafeRelease(depthStencilState);
        ctx->PSSetShaderResources(0, 1, &psShaderResource); SafeRelease(psShaderResource);
        ctx->PSSetSamplers(0, 1, &psSampler); SafeRelease(psSampler);
        ctx->PSSetShader(ps, psInstances, psInstancesCount); SafeRelease(ps);
        for (UINT i = 0; i < psInstancesCount; ++i) SafeRelease(psInstances[i]);
        ctx->VSSetShader(vs, vsInstances, vsInstancesCount); SafeRelease(vs);
        for (UINT i = 0; i < vsInstancesCount; ++i) SafeRelease(vsInstances[i]);
        ctx->VSSetConstantBuffers(0, 1, &vsConstantBuffer); SafeRelease(vsConstantBuffer);
        ctx->PSSetConstantBuffers(0, 2, psConstantBuffers);
        SafeRelease(psConstantBuffers[0]);
        SafeRelease(psConstantBuffers[1]);
        ctx->IASetPrimitiveTopology(primitiveTopology);
        ctx->IASetIndexBuffer(indexBuffer, indexBufferFormat, indexBufferOffset); SafeRelease(indexBuffer);
        ctx->IASetVertexBuffers(0, 1, &vertexBuffer, &vertexBufferStride, &vertexBufferOffset); SafeRelease(vertexBuffer);
        ctx->IASetInputLayout(inputLayout); SafeRelease(inputLayout);
    }
};

// HLSL SM 5.0 unified uber-shader matching ForgeDrawVertex (32 bytes) and OpenGL GLSL 330 parity.
static const char* s_DX11UnifiedHLSL = R"(
cbuffer FrameConstants : register(b0) {
    row_major float4x4 u_Proj;
    int u_TextMode;
    float u_PxRange;
    float2 u_AtlasInvSize;
    float u_Time;
    float3 u_Pad;
};

cbuffer ClipBlock : register(b1) {
    float4 u_ClipRects[128];
};

struct GpuAnimSlot {
    float4 startVal;
    float4 targetVal;
    float4 meta;
};

cbuffer AnimBlock : register(b2) {
    GpuAnimSlot u_Anims[256];
};

Texture2D u_Texture : register(t0);
SamplerState u_Sampler : register(s0);

struct VSInput {
    float2 pos         : POSITION;
    float2 uv          : TEXCOORD0;
    uint color         : COLOR0;
    uint halfSizeQ     : HALFSIZE0;
    uint shapePacked   : SHAPEPACKED0;
    uint clipIndex     : CLIPINDEX0;
};

struct PSInput {
    float4 position                : SV_POSITION;
    float2 v_Pos                   : TEXCOORD0;
    float2 v_UV                    : TEXCOORD1;
    float4 v_Color                 : COLOR0;
    float4 v_BorderColor           : COLOR1;
    nointerpolation float2 v_Half  : TEXCOORD2;
    nointerpolation float2 v_Param : TEXCOORD3;
    nointerpolation uint v_Shape   : TEXCOORD4;
    nointerpolation uint v_Mask    : TEXCOORD5;
    nointerpolation uint v_Clip    : TEXCOORD6;
};

PSInput VSMain(VSInput input) {
    PSInput o;
    o.v_Pos = input.pos;
    o.v_UV = input.uv;

    o.v_Color = float4(
        float((input.color >>  0u) & 0xFFu) / 255.0,
        float((input.color >>  8u) & 0xFFu) / 255.0,
        float((input.color >> 16u) & 0xFFu) / 255.0,
        float((input.color >> 24u) & 0xFFu) / 255.0
    );

    o.v_BorderColor = float4(
        float((input.clipIndex >>  7u) & 0xFFu) / 255.0,
        float((input.clipIndex >> 15u) & 0xFFu) / 255.0,
        float((input.clipIndex >> 23u) & 0xFFu) / 255.0,
        float((input.shapePacked >> 24u) & 0xFFu) / 255.0
    );

    float hw = float(input.halfSizeQ & 0xFFFFu) * 0.25;
    float hh = float((input.halfSizeQ >> 16u) & 0xFFFFu) * 0.25;
    o.v_Half = float2(hw, hh);

    float radius = float(input.shapePacked & 0xFFu) * 0.5;
    float borderOrBlur = float((input.shapePacked >> 8u) & 0xFFu) * 0.5;
    o.v_Param = float2(radius, borderOrBlur);

    o.v_Shape = (input.shapePacked >> 16u) & 0xFu;
    o.v_Mask  = (input.shapePacked >> 20u) & 0xFu;
    o.v_Clip  = input.clipIndex & 0x7Fu;

    o.position = mul(u_Proj, float4(input.pos, 0.0, 1.0));
    return o;
}

float SelectCornerRadius(float2 p, float r, uint mask) {
    uint bit;
    if (p.x < 0.0) {
        bit = (p.y < 0.0) ? 1u : 8u;
    } else {
        bit = (p.y < 0.0) ? 2u : 4u;
    }
    return ((mask & bit) != 0u) ? r : 0.0;
}

float RoundedBoxSDF(float2 p, float2 b, float r) {
    float rc = clamp(r, 0.0, min(b.x, b.y));
    float2 q = abs(p) - b + float2(rc, rc);
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rc;
}

float Median(float r, float g, float b) {
    return max(min(r, g), min(max(r, g), b));
}

float4 PSMain(PSInput input) : SV_TARGET {
    float2 uvDeriv = fwidth(input.v_UV);

    float clipMask = 1.0;
    if (input.v_Clip != 0u) {
        float4 clip = u_ClipRects[input.v_Clip];
        float2 cMin = step(clip.xy, input.v_Pos);
        float2 cMax = step(input.v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }

    float alpha = 1.0;

    if (input.v_Shape == 0u) {
        alpha = 1.0;
    } else if (input.v_Shape == 1u) {
        float r = SelectCornerRadius(input.v_UV, input.v_Param.x, input.v_Mask);
        float d = RoundedBoxSDF(input.v_UV, input.v_Half, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (input.v_Shape == 2u) {
        float d = length(input.v_UV) - input.v_Param.x;
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (input.v_Shape == 3u) {
        float r = SelectCornerRadius(input.v_UV, input.v_Param.x, input.v_Mask);
        float d = RoundedBoxSDF(input.v_UV, input.v_Half, r);
        float w = max(input.v_Param.y, 0.5);
        float aa = max(max(uvDeriv.x, uvDeriv.y), 0.7);
        float outer = clamp(0.5 - d / aa, 0.0, 1.0);
        float inner = clamp(0.5 - (d + w) / aa, 0.0, 1.0);
        alpha = outer * (1.0 - inner);
    } else if (input.v_Shape == 4u) {
        float r = SelectCornerRadius(input.v_UV, input.v_Param.x, input.v_Mask);
        float d = RoundedBoxSDF(input.v_UV, input.v_Half, r);
        float blur = max(input.v_Param.y, 1.0);
        alpha = 1.0 - smoothstep(-blur * 0.25, blur, d);
        alpha *= alpha;
    } else if (input.v_Shape == 5u) {
        float4 s = u_Texture.Sample(u_Sampler, input.v_UV);
        if (u_TextMode == 1) {
            float sd = Median(s.r, s.g, s.b);
            float2 unitRange = float2(u_PxRange, u_PxRange) * u_AtlasInvSize;
            float2 screenTexSize = float2(1.0, 1.0) / max(uvDeriv, float2(1e-6, 1e-6));
            float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);
            float t = clamp(screenPxRange * (sd - 0.49) + 0.5, 0.0, 1.0);
            alpha = t * (1.14 - 0.14 * t);
        } else {
            alpha = s.a;
        }
    } else if (input.v_Shape == 7u) {
        float r = SelectCornerRadius(input.v_UV, input.v_Param.x, input.v_Mask);
        float d = RoundedBoxSDF(input.v_UV, input.v_Half, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
        float w = max(input.v_Param.y, 0.5);
        float innerAlpha = clamp(0.5 - (d + w) / (aa * 2.0), 0.0, 1.0);
        float bA = input.v_BorderColor.a * (1.0 - innerAlpha);
        float fA = input.v_Color.a * innerAlpha;
        float outA = bA + fA * (1.0 - bA);
        float3 outRGB = (outA > 1e-5) ? (input.v_BorderColor.rgb * bA + input.v_Color.rgb * fA * (1.0 - bA)) / outA : input.v_Color.rgb;
        return float4(outRGB, outA * outerAlpha * clipMask);
    } else if (input.v_Shape == 8u) {
        float progress = clamp(input.v_Param.x / 127.5, 0.0, 1.0);
        float innerFrac = clamp(input.v_Param.y / 127.5, 0.0, 1.0);
        float outerR = input.v_Half.x;
        float innerR = outerR * innerFrac;
        float dist = length(input.v_UV);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - (dist - outerR) / (aa * 2.0), 0.0, 1.0);
        float innerAlpha = (innerR > 0.5) ? clamp(0.5 - (innerR - dist) / (aa * 2.0), 0.0, 1.0) : 1.0;
        float startAngle = input.v_BorderColor.a * 6.2831853;
        float ang = atan2(input.v_UV.y, input.v_UV.x);
        bool cw = (input.v_Mask & 1u) != 0u;
        bool inv = (input.v_Mask & 2u) != 0u;
        float rel = cw ? (ang - startAngle) : (startAngle - ang);
        rel = frac(rel / 6.2831853);
        float sectorDist = inv ? (rel - progress) : (progress - rel);
        float angAA = max(aa / max(dist, 1.0) / 6.2831853, 0.002);
        float angAlpha = (progress >= 0.999) ? 1.0 : clamp(0.5 + sectorDist / (angAA * 2.0), 0.0, 1.0);
        alpha = outerAlpha * innerAlpha * angAlpha;
    } else {
        float4 tex = u_Texture.Sample(u_Sampler, input.v_UV);
        return float4(tex.rgb * input.v_Color.rgb, tex.a * input.v_Color.a * clipMask);
    }

    return float4(input.v_Color.rgb, input.v_Color.a * alpha * clipMask);
}

float4 PS_SDF(PSInput input) : SV_TARGET {
    float clipMask = 1.0;
    if (input.v_Clip != 0u) {
        float4 clip = u_ClipRects[input.v_Clip];
        float2 cMin = step(clip.xy, input.v_Pos);
        float2 cMax = step(input.v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }

    if (input.v_Shape == 0u) {
        return float4(input.v_Color.rgb, input.v_Color.a * clipMask);
    }

    float2 uvDeriv = fwidth(input.v_UV);
    float alpha = 1.0;

    if (input.v_Shape == 1u) {
        float r = SelectCornerRadius(input.v_UV, input.v_Param.x, input.v_Mask);
        float d = RoundedBoxSDF(input.v_UV, input.v_Half, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (input.v_Shape == 2u) {
        float d = length(input.v_UV) - input.v_Param.x;
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        alpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
    } else if (input.v_Shape == 3u) {
        float r = SelectCornerRadius(input.v_UV, input.v_Param.x, input.v_Mask);
        float d = RoundedBoxSDF(input.v_UV, input.v_Half, r);
        float w = max(input.v_Param.y, 0.5);
        float aa = max(max(uvDeriv.x, uvDeriv.y), 0.7);
        float outer = clamp(0.5 - d / aa, 0.0, 1.0);
        float inner = clamp(0.5 - (d + w) / aa, 0.0, 1.0);
        alpha = outer * (1.0 - inner);
    } else if (input.v_Shape == 4u) {
        float r = SelectCornerRadius(input.v_UV, input.v_Param.x, input.v_Mask);
        float d = RoundedBoxSDF(input.v_UV, input.v_Half, r);
        float blur = max(input.v_Param.y, 1.0);
        alpha = 1.0 - smoothstep(-blur * 0.25, blur, d);
        alpha *= alpha;
    } else if (input.v_Shape == 7u) {
        float r = SelectCornerRadius(input.v_UV, input.v_Param.x, input.v_Mask);
        float d = RoundedBoxSDF(input.v_UV, input.v_Half, r);
        float aa = max(0.5 * max(uvDeriv.x, uvDeriv.y), 0.35);
        float outerAlpha = clamp(0.5 - d / (aa * 2.0), 0.0, 1.0);
        float w = max(input.v_Param.y, 0.5);
        float innerAlpha = clamp(0.5 - (d + w) / (aa * 2.0), 0.0, 1.0);
        float bA = input.v_BorderColor.a * (1.0 - innerAlpha);
        float fA = input.v_Color.a * innerAlpha;
        float outA = bA + fA * (1.0 - bA);
        float3 outRGB = (outA > 1e-5) ? (input.v_BorderColor.rgb * bA + input.v_Color.rgb * fA * (1.0 - bA)) / outA : input.v_Color.rgb;
        return float4(outRGB, outA * outerAlpha * clipMask);
    }

    return float4(input.v_Color.rgb, input.v_Color.a * alpha * clipMask);
}

float4 PS_Text(PSInput input) : SV_TARGET {
    float clipMask = 1.0;
    if (input.v_Clip != 0u) {
        float4 clip = u_ClipRects[input.v_Clip];
        float2 cMin = step(clip.xy, input.v_Pos);
        float2 cMax = step(input.v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }

    float4 s = u_Texture.Sample(u_Sampler, input.v_UV);
    float alpha;
    if (u_TextMode == 1) {
        float2 uvDeriv = fwidth(input.v_UV);
        float sd = Median(s.r, s.g, s.b);
        float2 unitRange = float2(u_PxRange, u_PxRange) * u_AtlasInvSize;
        float2 screenTexSize = float2(1.0, 1.0) / max(uvDeriv, float2(1e-6, 1e-6));
        float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);
        float t = clamp(screenPxRange * (sd - 0.49) + 0.5, 0.0, 1.0);
        alpha = t * (1.14 - 0.14 * t);
    } else {
        alpha = s.a;
    }
    return float4(input.v_Color.rgb, input.v_Color.a * alpha * clipMask);
}

float4 PS_Textured(PSInput input) : SV_TARGET {
    float clipMask = 1.0;
    if (input.v_Clip != 0u) {
        float4 clip = u_ClipRects[input.v_Clip];
        float2 cMin = step(clip.xy, input.v_Pos);
        float2 cMax = step(input.v_Pos, clip.zw);
        clipMask = cMin.x * cMin.y * cMax.x * cMax.y;
    }
    float4 tex = u_Texture.Sample(u_Sampler, input.v_UV);
    return float4(tex.rgb * input.v_Color.rgb, tex.a * input.v_Color.a * clipMask);
}

struct SceneVSInput {
    float4 rect             : RECT0;
    uint colorRGBA          : COLOR0;
    uint borderRGBAndClip   : BORDERCLIP0;
    uint shapePacked        : SHAPEPACKED0;
    uint animAndAux         : ANIMAUX0;
    uint vertexId           : SV_VertexID;
};

float EvalAnimFactor(float4 meta, float now) {
    float elapsed = now - meta.x;
    if (elapsed <= 0.0) return 0.0;
    uint curve = asuint(meta.z);
    float dur = max(meta.y, 1e-5);
    if (curve == 1u) {
        return saturate(elapsed / dur);
    } else if (curve == 2u) {
        float u = saturate(elapsed / dur);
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

PSInput VSSceneMain(SceneVSInput input) {
    float4 rect = input.rect;
    float4 col = float4(
        float((input.colorRGBA >>  0u) & 0xFFu) / 255.0,
        float((input.colorRGBA >>  8u) & 0xFFu) / 255.0,
        float((input.colorRGBA >> 16u) & 0xFFu) / 255.0,
        float((input.colorRGBA >> 24u) & 0xFFu) / 255.0
    );
    uint shapePacked = input.shapePacked;

    uint animSlot = input.animAndAux & 0xFFFFu;
    if (animSlot > 0u && animSlot <= 256u) {
        GpuAnimSlot slot = u_Anims[animSlot - 1u];
        uint curve = asuint(slot.meta.z);
        if (curve != 0u) {
            float f = EvalAnimFactor(slot.meta, u_Time);
            float4 val = lerp(slot.startVal, slot.targetVal, f);
            uint field = asuint(slot.meta.w);
            if (field == 0u) {
                col.a = saturate(val.x);
            } else if (field == 1u) {
                col = saturate(val);
            } else if (field == 2u) {
                rect.z *= saturate(val.x);
            } else if (field == 3u) {
                uint prQ = (uint)(saturate(val.x) * 255.0 + 0.5);
                shapePacked = (shapePacked & 0xFFFFFF00u) | (prQ & 0xFFu);
            } else if (field == 4u) {
                rect.xy += val.xy;
            }
        }
    }

    float2 corner = float2(float(input.vertexId & 1u), float((input.vertexId >> 1u) & 1u));
    float2 pos = rect.xy + corner * rect.zw;

    PSInput o;
    o.v_Pos = pos;
    o.v_UV = (corner - float2(0.5, 0.5)) * rect.zw;
    o.v_Color = col;
    o.v_BorderColor = float4(
        float((input.borderRGBAndClip >>  7u) & 0xFFu) / 255.0,
        float((input.borderRGBAndClip >> 15u) & 0xFFu) / 255.0,
        float((input.borderRGBAndClip >> 23u) & 0xFFu) / 255.0,
        float((shapePacked >> 24u) & 0xFFu) / 255.0
    );
    o.v_Half = rect.zw * 0.5;
    o.v_Param = float2(
        float(shapePacked & 0xFFu) * 0.5,
        float((shapePacked >> 8u) & 0xFFu) * 0.5
    );
    o.v_Shape = (shapePacked >> 16u) & 0xFu;
    o.v_Mask  = (shapePacked >> 20u) & 0xFu;
    o.v_Clip  = input.borderRGBAndClip & 0x7Fu;
    o.position = mul(u_Proj, float4(pos, 0.0, 1.0));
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

ForgeBackend_DX11::ForgeBackend_DX11()
    : m_Device(nullptr)
    , m_Context(nullptr)
    , m_VertexShader(nullptr)
    , m_PixelShaders{}
    , m_InputLayout(nullptr)
    , m_SceneVS(nullptr)
    , m_SceneInputLayout(nullptr)
    , m_SceneBuffer(nullptr)
    , m_AnimCB(nullptr)
    , m_SceneCapacity(0)
    , m_GpuTime(0.0f)
    , m_FrameCB(nullptr)
    , m_ClipCB(nullptr)
    , m_VertexBuffer(nullptr)
    , m_IndexBuffer(nullptr)
    , m_BlendState(nullptr)
    , m_RasterizerState(nullptr)
    , m_DepthStencilState(nullptr)
    , m_SamplerState(nullptr)
    , m_VertexBufferCapacity(0)
    , m_IndexBufferCapacity(0)
    , m_DisplayWidth(1920)
    , m_DisplayHeight(1080)
    , m_ScaleX(1.0f)
    , m_ScaleY(1.0f)
    , m_TextMode(0)
    , m_PxRange(4.0f)
    , m_AtlasInvSize(1.0f / 256.0f)
    , m_AutoClear(false)
    , m_ClearColor(0.05f, 0.05f, 0.07f, 1.0f)
    , m_Stats{} {
}

ForgeBackend_DX11::~ForgeBackend_DX11() {
    Shutdown();
}

void ForgeBackend_DX11::SetDevice(ID3D11Device* device, ID3D11DeviceContext* context) {
    if (m_Device != device || m_Context != context) {
        InvalidateDeviceObjects();
        m_Device = device;
        m_Context = context;
    }
}

void ForgeBackend_DX11::SetAutoClear(bool enable, const ForgeColor& clearColor) {
    m_AutoClear = enable;
    m_ClearColor = clearColor;
}

void ForgeBackend_DX11::SetDisplayScale(float scaleX, float scaleY) {
    m_ScaleX = (scaleX > 0.0f) ? scaleX : 1.0f;
    m_ScaleY = (scaleY > 0.0f) ? scaleY : 1.0f;
}

void ForgeBackend_DX11::SetTextMode(int32_t mode, float pxRange, float atlasSize) {
    m_TextMode = mode;
    m_PxRange = (pxRange > 0.0f) ? pxRange : 4.0f;
    m_AtlasInvSize = (atlasSize > 0.0f) ? (1.0f / atlasSize) : (1.0f / 256.0f);
}

bool ForgeBackend_DX11::CreateDeviceObjects() {
    if (!m_Device) return true; // Headless mode (no GPU device attached)
    if (m_VertexShader) return true;

    const size_t hlslLen = std::strlen(s_DX11UnifiedHLSL);
    ID3DBlob* vsBlob = nullptr;
    ID3DBlob* psBlob = nullptr;
    ID3DBlob* errBlob = nullptr;

    HRESULT hr = D3DCompile(s_DX11UnifiedHLSL, hlslLen, "ForgeUI_DX11", nullptr, nullptr,
                            "VSMain", "vs_5_0", 0, 0, &vsBlob, &errBlob);
    if (FAILED(hr)) {
        if (errBlob) {
            printf("[ForgeUI DX11 Error] VS compilation failed:\n%s\n",
                   static_cast<const char*>(errBlob->GetBufferPointer()));
            SafeRelease(errBlob);
        }
        return false;
    }

    hr = m_Device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_VertexShader);
    if (FAILED(hr)) {
        SafeRelease(vsBlob);
        return false;
    }

    D3D11_INPUT_ELEMENT_DESC layoutDesc[] = {
        { "POSITION",    0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(ForgeDrawVertex, pos),         D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD",    0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(ForgeDrawVertex, uv),          D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",       0, DXGI_FORMAT_R32_UINT,     0, offsetof(ForgeDrawVertex, color),       D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "HALFSIZE",    0, DXGI_FORMAT_R32_UINT,     0, offsetof(ForgeDrawVertex, halfSizeQ),   D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "SHAPEPACKED", 0, DXGI_FORMAT_R32_UINT,     0, offsetof(ForgeDrawVertex, shapePacked), D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "CLIPINDEX",   0, DXGI_FORMAT_R32_UINT,     0, offsetof(ForgeDrawVertex, clipIndex),   D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };

    hr = m_Device->CreateInputLayout(layoutDesc, ARRAYSIZE(layoutDesc),
                                     vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_InputLayout);
    SafeRelease(vsBlob);
    if (FAILED(hr)) {
        InvalidateDeviceObjects();
        return false;
    }

    static const char* kPSEntries[static_cast<size_t>(ForgePipelineType::Count)] = {
        "PS_SDF",
        "PS_Text",
        "PS_Textured",
        "PSMain"
    };
    for (size_t i = 0; i < static_cast<size_t>(ForgePipelineType::Count); ++i) {
        psBlob = nullptr;
        errBlob = nullptr;
        hr = D3DCompile(s_DX11UnifiedHLSL, hlslLen, "ForgeUI_DX11", nullptr, nullptr,
                        kPSEntries[i], "ps_5_0", 0, 0, &psBlob, &errBlob);
        if (FAILED(hr)) {
            if (errBlob) {
                printf("[ForgeUI DX11 Error] PS (%s) compilation failed:\n%s\n",
                       kPSEntries[i], static_cast<const char*>(errBlob->GetBufferPointer()));
                SafeRelease(errBlob);
            }
            InvalidateDeviceObjects();
            return false;
        }
        hr = m_Device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_PixelShaders[i]);
        SafeRelease(psBlob);
        if (FAILED(hr)) {
            InvalidateDeviceObjects();
            return false;
        }
    }

    // Constant buffer: frame uniforms
    D3D11_BUFFER_DESC cbDesc{};
    cbDesc.ByteWidth = sizeof(DX11FrameConstants);
    cbDesc.Usage = D3D11_USAGE_DYNAMIC;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_Device->CreateBuffer(&cbDesc, nullptr, &m_FrameCB))) {
        InvalidateDeviceObjects();
        return false;
    }

    // Constant buffer: clip rects
    cbDesc.ByteWidth = FORGE_MAX_CLIP_RECTS_PER_BATCH * sizeof(ForgeVec4);
    if (FAILED(m_Device->CreateBuffer(&cbDesc, nullptr, &m_ClipCB))) {
        InvalidateDeviceObjects();
        return false;
    }

    // Constant buffer: GPU closed-form animation slots (12 KiB)
    cbDesc.ByteWidth = FORGE_MAX_GPU_ANIMS * sizeof(ForgeGpuAnimSlot);
    if (FAILED(m_Device->CreateBuffer(&cbDesc, nullptr, &m_AnimCB))) {
        InvalidateDeviceObjects();
        return false;
    }

    // Instanced scene-buffer vertex shader & per-instance input layout
    ID3DBlob* sceneVsBlob = nullptr;
    errBlob = nullptr;
    hr = D3DCompile(s_DX11UnifiedHLSL, hlslLen, "ForgeUI_DX11_Scene", nullptr, nullptr,
                    "VSSceneMain", "vs_5_0", 0, 0, &sceneVsBlob, &errBlob);
    if (SUCCEEDED(hr) && sceneVsBlob) {
        if (SUCCEEDED(m_Device->CreateVertexShader(sceneVsBlob->GetBufferPointer(), sceneVsBlob->GetBufferSize(), nullptr, &m_SceneVS))) {
            D3D11_INPUT_ELEMENT_DESC sceneDesc[] = {
                { "RECT",        0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(ForgeGpuPrimitive, x),                D3D11_INPUT_PER_INSTANCE_DATA, 1 },
                { "COLOR",       0, DXGI_FORMAT_R32_UINT,           0, offsetof(ForgeGpuPrimitive, colorRGBA),        D3D11_INPUT_PER_INSTANCE_DATA, 1 },
                { "BORDERCLIP",  0, DXGI_FORMAT_R32_UINT,           0, offsetof(ForgeGpuPrimitive, borderRGBAndClip), D3D11_INPUT_PER_INSTANCE_DATA, 1 },
                { "SHAPEPACKED", 0, DXGI_FORMAT_R32_UINT,           0, offsetof(ForgeGpuPrimitive, shapePacked),      D3D11_INPUT_PER_INSTANCE_DATA, 1 },
                { "ANIMAUX",     0, DXGI_FORMAT_R32_UINT,           0, offsetof(ForgeGpuPrimitive, animAndAux),       D3D11_INPUT_PER_INSTANCE_DATA, 1 },
            };
            m_Device->CreateInputLayout(sceneDesc, ARRAYSIZE(sceneDesc),
                                        sceneVsBlob->GetBufferPointer(), sceneVsBlob->GetBufferSize(), &m_SceneInputLayout);
        }
        SafeRelease(sceneVsBlob);
    } else if (errBlob) {
        printf("[ForgeUI DX11 Error] Scene VS compilation failed:\n%s\n",
               static_cast<const char*>(errBlob->GetBufferPointer()));
        SafeRelease(errBlob);
    }

    // Blend state (standard straight alpha blending matching OpenGL GL_SRC_ALPHA / GL_ONE_MINUS_SRC_ALPHA)
    D3D11_BLEND_DESC blendDesc{};
    blendDesc.AlphaToCoverageEnable = FALSE;
    blendDesc.RenderTarget[0].BlendEnable = TRUE;
    blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_SRC_ALPHA;
    blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_Device->CreateBlendState(&blendDesc, &m_BlendState))) {
        InvalidateDeviceObjects();
        return false;
    }

    // Rasterizer state
    D3D11_RASTERIZER_DESC rsDesc{};
    rsDesc.FillMode = D3D11_FILL_SOLID;
    rsDesc.CullMode = D3D11_CULL_NONE;
    rsDesc.ScissorEnable = FALSE;
    rsDesc.DepthClipEnable = TRUE;
    if (FAILED(m_Device->CreateRasterizerState(&rsDesc, &m_RasterizerState))) {
        InvalidateDeviceObjects();
        return false;
    }

    // Depth-stencil state (disabled for 2D UI)
    D3D11_DEPTH_STENCIL_DESC dsDesc{};
    dsDesc.DepthEnable = FALSE;
    dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsDesc.DepthFunc = D3D11_COMPARISON_ALWAYS;
    dsDesc.StencilEnable = FALSE;
    if (FAILED(m_Device->CreateDepthStencilState(&dsDesc, &m_DepthStencilState))) {
        InvalidateDeviceObjects();
        return false;
    }

    // Linear clamp sampler
    D3D11_SAMPLER_DESC sampDesc{};
    sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
    sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_Device->CreateSamplerState(&sampDesc, &m_SamplerState))) {
        InvalidateDeviceObjects();
        return false;
    }

    return true;
}

void ForgeBackend_DX11::InvalidateDeviceObjects() {
    SafeRelease(m_VertexShader);
    for (size_t i = 0; i < static_cast<size_t>(ForgePipelineType::Count); ++i) {
        SafeRelease(m_PixelShaders[i]);
    }
    SafeRelease(m_InputLayout);
    SafeRelease(m_SceneVS);
    SafeRelease(m_SceneInputLayout);
    SafeRelease(m_SceneBuffer);
    SafeRelease(m_AnimCB);
    m_SceneCapacity = 0;
    SafeRelease(m_FrameCB);
    SafeRelease(m_ClipCB);
    SafeRelease(m_VertexBuffer);
    SafeRelease(m_IndexBuffer);
    SafeRelease(m_BlendState);
    SafeRelease(m_RasterizerState);
    SafeRelease(m_DepthStencilState);
    SafeRelease(m_SamplerState);
    m_VertexBufferCapacity = 0;
    m_IndexBufferCapacity = 0;
}

bool ForgeBackend_DX11::EnsureBufferCapacity(uint32_t vertexCount, uint32_t indexCount) {
    if (!m_VertexBuffer || m_VertexBufferCapacity < vertexCount) {
        SafeRelease(m_VertexBuffer);
        m_VertexBufferCapacity = vertexCount + 2048;
        D3D11_BUFFER_DESC desc{};
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.ByteWidth = m_VertexBufferCapacity * static_cast<UINT>(sizeof(ForgeDrawVertex));
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(m_Device->CreateBuffer(&desc, nullptr, &m_VertexBuffer))) {
            m_VertexBufferCapacity = 0;
            return false;
        }
    }

    if (!m_IndexBuffer || m_IndexBufferCapacity < indexCount) {
        SafeRelease(m_IndexBuffer);
        m_IndexBufferCapacity = indexCount + 4096;
        D3D11_BUFFER_DESC desc{};
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.ByteWidth = m_IndexBufferCapacity * static_cast<UINT>(sizeof(uint16_t));
        desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(m_Device->CreateBuffer(&desc, nullptr, &m_IndexBuffer))) {
            m_IndexBufferCapacity = 0;
            return false;
        }
    }

    return true;
}

bool ForgeBackend_DX11::Initialize() {
    return CreateDeviceObjects();
}

void ForgeBackend_DX11::Shutdown() {
    InvalidateDeviceObjects();
}

void ForgeBackend_DX11::BeginFrame(uint32_t displayWidth, uint32_t displayHeight) {
    m_DisplayWidth = displayWidth;
    m_DisplayHeight = displayHeight;
}

void ForgeBackend_DX11::RenderDrawList(const ForgeDrawList* drawList) {
    if (!drawList || drawList->GetCommandCount() == 0 || !m_Device || !m_Context) {
        return;
    }
    if (!m_VertexShader && !CreateDeviceObjects()) {
        return;
    }

    const uint32_t vertexCount = drawList->GetVertexCount();
    const uint32_t indexCount = drawList->GetIndexCount();
    if (vertexCount == 0 || indexCount == 0) return;

    if (!EnsureBufferCapacity(vertexCount, indexCount)) {
        return;
    }

    m_Stats.drawCallCount = 0;
    m_Stats.vertexCount = vertexCount;
    m_Stats.indexCount = indexCount;

    DX11StateBackup backup;
    backup.Capture(m_Context);

    // Optional clear of currently bound RTV
    if (m_AutoClear) {
        ID3D11RenderTargetView* rtv = nullptr;
        m_Context->OMGetRenderTargets(1, &rtv, nullptr);
        if (rtv) {
            const float clearRGBA[4] = { m_ClearColor.r, m_ClearColor.g, m_ClearColor.b, m_ClearColor.a };
            m_Context->ClearRenderTargetView(rtv, clearRGBA);
            SafeRelease(rtv);
        }
    }

    // Upload vertices (DISCARD avoids GPU/CPU sync stalls)
    const size_t vboBytes = static_cast<size_t>(vertexCount) * sizeof(ForgeDrawVertex);
    const size_t iboBytes = static_cast<size_t>(indexCount) * sizeof(uint16_t);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_Context->Map(m_VertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, drawList->GetVertices(), vboBytes);
        m_Context->Unmap(m_VertexBuffer, 0);
    }
    if (SUCCEEDED(m_Context->Map(m_IndexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, drawList->GetIndices(), iboBytes);
        m_Context->Unmap(m_IndexBuffer, 0);
    }
    m_Stats.vboBytes = static_cast<uint32_t>(vboBytes);
    m_Stats.iboBytes = static_cast<uint32_t>(iboBytes);
    m_Stats.vboCapacity = m_VertexBufferCapacity * static_cast<uint32_t>(sizeof(ForgeDrawVertex));
    m_Stats.iboCapacity = m_IndexBufferCapacity * static_cast<uint32_t>(sizeof(uint16_t));

    // Upload frame constants (HLSL column-major matrix matches mul(u_Proj, vec4))
    const float scaleX = (m_ScaleX > 0.0f) ? m_ScaleX : 1.0f;
    const float scaleY = (m_ScaleY > 0.0f) ? m_ScaleY : 1.0f;
    const float L = 0.0f;
    const float R = static_cast<float>(m_DisplayWidth) / scaleX;
    const float T = 0.0f;
    const float B = static_cast<float>(m_DisplayHeight) / scaleY;

    if (SUCCEEDED(m_Context->Map(m_FrameCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = static_cast<DX11FrameConstants*>(mapped.pData);
        cb->proj[0][0] = 2.0f / (R - L);     cb->proj[0][1] = 0.0f;               cb->proj[0][2] = 0.0f; cb->proj[0][3] = (R + L) / (L - R);
        cb->proj[1][0] = 0.0f;               cb->proj[1][1] = 2.0f / (T - B);     cb->proj[1][2] = 0.0f; cb->proj[1][3] = (T + B) / (B - T);
        cb->proj[2][0] = 0.0f;               cb->proj[2][1] = 0.0f;               cb->proj[2][2] = 0.5f; cb->proj[2][3] = 0.5f;
        cb->proj[3][0] = 0.0f;               cb->proj[3][1] = 0.0f;               cb->proj[3][2] = 0.0f; cb->proj[3][3] = 1.0f;
        cb->textMode = m_TextMode;
        cb->pxRange = m_PxRange;
        cb->atlasInvSize[0] = m_AtlasInvSize;
        cb->atlasInvSize[1] = m_AtlasInvSize;
        m_Context->Unmap(m_FrameCB, 0);
    }

    // Bind pipeline state
    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<float>(m_DisplayWidth);
    vp.Height = static_cast<float>(m_DisplayHeight);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    vp.TopLeftX = 0.0f;
    vp.TopLeftY = 0.0f;
    m_Context->RSSetViewports(1, &vp);
    m_Context->RSSetState(m_RasterizerState);

    const float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    m_Context->OMSetBlendState(m_BlendState, blendFactor, 0xFFFFFFFFu);
    m_Context->OMSetDepthStencilState(m_DepthStencilState, 0);

    UINT stride = sizeof(ForgeDrawVertex);
    UINT offset = 0;
    m_Context->IASetInputLayout(m_InputLayout);
    m_Context->IASetVertexBuffers(0, 1, &m_VertexBuffer, &stride, &offset);
    m_Context->IASetIndexBuffer(m_IndexBuffer, DXGI_FORMAT_R16_UINT, 0);
    m_Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    m_Context->VSSetShader(m_VertexShader, nullptr, 0);
    m_Context->VSSetConstantBuffers(0, 1, &m_FrameCB);
    ID3D11Buffer* psCBs[2] = { m_FrameCB, m_ClipCB };
    m_Context->PSSetConstantBuffers(0, 2, psCBs);
    m_Context->PSSetSamplers(0, 1, &m_SamplerState);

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
            m_Context->PSSetShader(m_PixelShaders[pipeIdx], nullptr, 0);
            currentPipe = pipeIdx;
        }

        if (clipRects && cmd.clipCount > 0 &&
            (cmd.clipBase != uploadedClipBase || cmd.clipCount != uploadedClipCount)) {
            uint32_t count = cmd.clipCount;
            if (count > FORGE_MAX_CLIP_RECTS_PER_BATCH) count = FORGE_MAX_CLIP_RECTS_PER_BATCH;
            if (cmd.clipBase + count <= totalClips) {
                if (SUCCEEDED(m_Context->Map(m_ClipCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                    std::memcpy(mapped.pData, clipRects + cmd.clipBase, count * sizeof(ForgeVec4));
                    m_Context->Unmap(m_ClipCB, 0);
                    uploadedClipBase = cmd.clipBase;
                    uploadedClipCount = count;
                }
            }
        }

        if (cmd.textureHandle != 0 && cmd.textureHandle != currentTexture) {
            auto* srv = reinterpret_cast<ID3D11ShaderResourceView*>(static_cast<uintptr_t>(cmd.textureHandle));
            m_Context->PSSetShaderResources(0, 1, &srv);
            currentTexture = cmd.textureHandle;
        }

        m_Context->DrawIndexed(cmd.elemCount, cmd.elemOffset, static_cast<INT>(cmd.baseVertex));
        m_Stats.drawCallCount++;
    }

    backup.Restore(m_Context);
}

void ForgeBackend_DX11::EndFrame() {}

void ForgeBackend_DX11::SyncSceneBuffer(const ForgeGpuPrimitive* data, uint32_t count,
                                        const ForgeDirtyRange* dirtyRanges, uint32_t rangeCount) {
    m_Stats.sceneUploadBytes = 0;
    if (!m_Device || !m_Context || !data || count == 0) return;
    if (!m_SceneVS && !CreateDeviceObjects()) return;

    if (!m_SceneBuffer || count > m_SceneCapacity) {
        SafeRelease(m_SceneBuffer);
        m_SceneCapacity = count + 256u;
        D3D11_BUFFER_DESC desc{};
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.ByteWidth = m_SceneCapacity * static_cast<UINT>(sizeof(ForgeGpuPrimitive));
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        if (FAILED(m_Device->CreateBuffer(&desc, nullptr, &m_SceneBuffer))) {
            m_SceneCapacity = 0;
            return;
        }
        D3D11_BOX box{};
        box.left = 0;
        box.right = count * static_cast<UINT>(sizeof(ForgeGpuPrimitive));
        box.top = 0; box.bottom = 1; box.front = 0; box.back = 1;
        m_Context->UpdateSubresource(m_SceneBuffer, 0, &box, data, 0, 0);
        m_Stats.sceneUploadBytes = box.right;
    } else if (dirtyRanges && rangeCount > 0) {
        for (uint32_t i = 0; i < rangeCount; ++i) {
            uint32_t first = dirtyRanges[i].first;
            uint32_t cnt = dirtyRanges[i].count;
            if (first >= count) continue;
            if (first + cnt > count) cnt = count - first;
            D3D11_BOX box{};
            box.left = first * static_cast<UINT>(sizeof(ForgeGpuPrimitive));
            box.right = (first + cnt) * static_cast<UINT>(sizeof(ForgeGpuPrimitive));
            box.top = 0; box.bottom = 1; box.front = 0; box.back = 1;
            m_Context->UpdateSubresource(m_SceneBuffer, 0, &box, data + first, 0, 0);
            m_Stats.sceneUploadBytes += (box.right - box.left);
        }
    }
}

void ForgeBackend_DX11::SyncGpuAnimSlots(const void* slots, uint32_t slotCount) {
    if (!m_Context || !m_AnimCB || !slots || slotCount == 0) return;
    uint32_t n = slotCount > FORGE_MAX_GPU_ANIMS ? FORGE_MAX_GPU_ANIMS : slotCount;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_Context->Map(m_AnimCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, slots, static_cast<size_t>(n) * sizeof(ForgeGpuAnimSlot));
        m_Context->Unmap(m_AnimCB, 0);
    }
}

void ForgeBackend_DX11::RenderSceneBuffer(uint32_t count) {
    if (!m_Device || !m_Context || !m_SceneVS || !m_SceneInputLayout || !m_SceneBuffer || count == 0) return;

    DX11StateBackup backup;
    backup.Capture(m_Context);

    if (m_AutoClear) {
        ID3D11RenderTargetView* rtv = nullptr;
        m_Context->OMGetRenderTargets(1, &rtv, nullptr);
        if (rtv) {
            const float clearRGBA[4] = { m_ClearColor.r, m_ClearColor.g, m_ClearColor.b, m_ClearColor.a };
            m_Context->ClearRenderTargetView(rtv, clearRGBA);
            SafeRelease(rtv);
        }
    }

    const float scaleX = (m_ScaleX > 0.0f) ? m_ScaleX : 1.0f;
    const float scaleY = (m_ScaleY > 0.0f) ? m_ScaleY : 1.0f;
    const float L = 0.0f;
    const float R = static_cast<float>(m_DisplayWidth) / scaleX;
    const float T = 0.0f;
    const float B = static_cast<float>(m_DisplayHeight) / scaleY;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_Context->Map(m_FrameCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = static_cast<DX11FrameConstants*>(mapped.pData);
        cb->proj[0][0] = 2.0f / (R - L);     cb->proj[0][1] = 0.0f;               cb->proj[0][2] = 0.0f; cb->proj[0][3] = (R + L) / (L - R);
        cb->proj[1][0] = 0.0f;               cb->proj[1][1] = 2.0f / (T - B);     cb->proj[1][2] = 0.0f; cb->proj[1][3] = (T + B) / (B - T);
        cb->proj[2][0] = 0.0f;               cb->proj[2][1] = 0.0f;               cb->proj[2][2] = 0.5f; cb->proj[2][3] = 0.5f;
        cb->proj[3][0] = 0.0f;               cb->proj[3][1] = 0.0f;               cb->proj[3][2] = 0.0f; cb->proj[3][3] = 1.0f;
        cb->textMode = m_TextMode;
        cb->pxRange = m_PxRange;
        cb->atlasInvSize[0] = m_AtlasInvSize;
        cb->atlasInvSize[1] = m_AtlasInvSize;
        cb->gpuTime = m_GpuTime;
        m_Context->Unmap(m_FrameCB, 0);
    }

    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<float>(m_DisplayWidth);
    vp.Height = static_cast<float>(m_DisplayHeight);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    m_Context->RSSetViewports(1, &vp);
    m_Context->RSSetState(m_RasterizerState);

    const float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    m_Context->OMSetBlendState(m_BlendState, blendFactor, 0xFFFFFFFFu);
    m_Context->OMSetDepthStencilState(m_DepthStencilState, 0);

    UINT stride = sizeof(ForgeGpuPrimitive);
    UINT offset = 0;
    m_Context->IASetInputLayout(m_SceneInputLayout);
    m_Context->IASetVertexBuffers(0, 1, &m_SceneBuffer, &stride, &offset);
    m_Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

    ID3D11Buffer* vsCBs[3] = { m_FrameCB, m_ClipCB, m_AnimCB };
    m_Context->VSSetShader(m_SceneVS, nullptr, 0);
    m_Context->VSSetConstantBuffers(0, 3, vsCBs);
    m_Context->PSSetShader(m_PixelShaders[static_cast<size_t>(ForgePipelineType::Unified)], nullptr, 0);
    ID3D11Buffer* psCBs[2] = { m_FrameCB, m_ClipCB };
    m_Context->PSSetConstantBuffers(0, 2, psCBs);

    m_Context->DrawInstanced(4, count, 0, 0);
    m_Stats.drawCallCount = 1;
    m_Stats.vertexCount = count * 4;
    m_Stats.indexCount = 0;

    backup.Restore(m_Context);
}

uint64_t ForgeBackend_DX11::CreateTexture(uint32_t width, uint32_t height, const uint8_t* pixels, bool isRGBA) {
    if (!m_Device || width == 0 || height == 0) return 0;

    std::vector<uint8_t> expanded;
    const uint8_t* uploadData = pixels;
    if (pixels && !isRGBA) {
        ExpandRGBToRGBA(width, height, pixels, expanded);
        uploadData = expanded.data();
    }

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA initData{};
    initData.pSysMem = uploadData;
    initData.SysMemPitch = width * 4;

    ID3D11Texture2D* tex = nullptr;
    HRESULT hr = m_Device->CreateTexture2D(&desc, uploadData ? &initData : nullptr, &tex);
    if (FAILED(hr) || !tex) return 0;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;

    ID3D11ShaderResourceView* srv = nullptr;
    hr = m_Device->CreateShaderResourceView(tex, &srvDesc, &srv);
    tex->Release();
    if (FAILED(hr) || !srv) return 0;

    return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(srv));
}

void ForgeBackend_DX11::UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const uint8_t* pixels) {
    if (!m_Context || !handle || !pixels || width == 0 || height == 0) return;

    auto* srv = reinterpret_cast<ID3D11ShaderResourceView*>(static_cast<uintptr_t>(handle));
    ID3D11Resource* res = nullptr;
    srv->GetResource(&res);
    if (!res) return;

    D3D11_BOX box{};
    box.left = x;
    box.top = y;
    box.front = 0;
    box.right = x + width;
    box.bottom = y + height;
    box.back = 1;

    m_Context->UpdateSubresource(res, 0, &box, pixels, width * 4, 0);
    res->Release();
}

void ForgeBackend_DX11::DestroyTexture(uint64_t handle) {
    if (!handle) return;
    auto* srv = reinterpret_cast<ID3D11ShaderResourceView*>(static_cast<uintptr_t>(handle));
    srv->Release();
}

} // namespace forge

#endif
