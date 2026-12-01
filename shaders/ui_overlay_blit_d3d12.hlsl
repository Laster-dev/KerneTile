Texture2D<float4> g_overlay_tex : register(t0);

cbuffer OverlayParams : register(b0) {
    uint g_convert_srgb_to_linear;
    uint3 g_pad;
};

struct VSOut {
    float4 pos : SV_Position;
};

VSOut vs_overlay(uint vertex_id : SV_VertexID) {
    VSOut o;
    float2 uv = float2((vertex_id << 1) & 2, vertex_id & 2);
    o.pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    return o;
}

float3 srgb_to_linear(float3 c) {
    float3 lo = saturate(c) / 12.92;
    float3 hi = pow(max(saturate(c) + 0.055, 0.0) / 1.055, 2.4);
    return float3(
        c.r <= 0.04045 ? lo.r : hi.r,
        c.g <= 0.04045 ? lo.g : hi.g,
        c.b <= 0.04045 ? lo.b : hi.b
    );
}

float4 ps_overlay(VSOut input) : SV_Target {
    // 1:1 精确像素采样：免疫 m_output 按 256px 向上对齐带来的纹理填充区拉伸
    float4 c = g_overlay_tex.Load(int3(int2(input.pos.xy), 0));
    if (g_convert_srgb_to_linear != 0u && c.a > 1e-5) {
        // c 为 sRGB 空间预乘值 (C_srgb * a)，先解预乘转为线性后再重新预乘，确保 sRGB/HDR RTV 下 Alpha 混合正确
        float3 straight_srgb = saturate(c.rgb / c.a);
        c.rgb = srgb_to_linear(straight_srgb) * c.a;
    }
    return c;
}
