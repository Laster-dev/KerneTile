#include <metal_stdlib>
using namespace metal;

struct Primitive {
    float4 bounds;
    float4 radii;
    float4 color;
    float4 effects;
    uint uv_min;
    uint uv_max;
    uint flags_clip;
    float shadow_y;
};

struct Clip {
    float4 bounds;
    float radius;
    uint parent;
    uint flags;
    uint reserved;
};

struct Tile {
    uint x;
    uint y;
    uint offset;
    uint count;
};

struct FrameUniform {
    uint2 extent;
    uint tile_count;
    uint groups_x;
    uint clip_count;
    uint mica_enabled;
    uint render_flags;
    uint pad1;
    uint4 mica_grid[4];
};

// Apple G2 连续曲率超椭圆圆角 SDF (与 HLSL/WGSL 及 CPU 光栅器严格一致)
inline float box_distance(float2 p, float4 bounds, float4 radii) {
    float2 half_size = (bounds.zw - bounds.xy) * 0.5f;
    float2 delta = p - (bounds.xy + bounds.zw) * 0.5f;
    float raw_r = (delta.x > 0.0f)
        ? ((delta.y > 0.0f) ? radii.z : radii.y)
        : ((delta.y > 0.0f) ? radii.w : radii.x);
    float2 ad = abs(delta);
    float min_half = min(half_size.x, half_size.y);
    float r = clamp(raw_r, 0.0f, min_half);
    float2 q2 = ad - half_size + r;
    return length(max(q2, float2(0.0f))) + min(max(q2.x, q2.y), 0.0f) - r;
}

inline float clip_coverage(float2 p, uint first_clip, constant Clip* clips, uint clip_count) {
    float alpha = 1.0f;
    uint current = first_clip;
    for (uint depth = 0u; depth < 64u && current != 65535u && current < clip_count; ++depth) {
        Clip clip = clips[current];
        if (any(p < clip.bounds.xy) || any(p > clip.bounds.zw)) {
            return 0.0f;
        }
        if (clip.radius > 0.001f) {
            float cd = box_distance(p, clip.bounds, float4(clip.radius));
            if (cd >= 0.5f) {
                return 0.0f;
            }
            alpha *= clamp(0.5f - cd, 0.0f, 1.0f);
        }
        if ((clip.flags & 30u) != 0u) {
            if ((clip.flags & 24u) == 0u) {
                if ((clip.flags & 2u) != 0u) {
                    float top_f = float(clip.reserved & 65535u) / 16.0f;
                    if (top_f > 0.05f) {
                        float u = clamp((p.y - clip.bounds.y) / top_f, 0.0f, 1.0f);
                        alpha *= u * u * (3.0f - 2.0f * u);
                    }
                }
                if ((clip.flags & 4u) != 0u) {
                    float bot_f = float(clip.reserved >> 16u) / 16.0f;
                    if (bot_f > 0.05f) {
                        float u = clamp((clip.bounds.w - p.y) / bot_f, 0.0f, 1.0f);
                        alpha *= u * u * (3.0f - 2.0f * u);
                    }
                }
            } else {
                if ((clip.flags & 2u) != 0u) {
                    float top_f = float(clip.reserved & 255u) * 0.5f;
                    if (top_f > 0.05f) {
                        float u = clamp((p.y - clip.bounds.y) / top_f, 0.0f, 1.0f);
                        alpha *= u * u * (3.0f - 2.0f * u);
                    }
                }
                if ((clip.flags & 4u) != 0u) {
                    float bot_f = float((clip.reserved >> 8u) & 255u) * 0.5f;
                    if (bot_f > 0.05f) {
                        float u = clamp((clip.bounds.w - p.y) / bot_f, 0.0f, 1.0f);
                        alpha *= u * u * (3.0f - 2.0f * u);
                    }
                }
                if ((clip.flags & 8u) != 0u) {
                    float left_f = float((clip.reserved >> 16u) & 255u) * 0.5f;
                    if (left_f > 0.05f) {
                        float u = clamp((p.x - clip.bounds.x) / left_f, 0.0f, 1.0f);
                        alpha *= u * u * (3.0f - 2.0f * u);
                    }
                }
                if ((clip.flags & 16u) != 0u) {
                    float right_f = float((clip.reserved >> 24u) & 255u) * 0.5f;
                    if (right_f > 0.05f) {
                        float u = clamp((clip.bounds.z - p.x) / right_f, 0.0f, 1.0f);
                        alpha *= u * u * (3.0f - 2.0f * u);
                    }
                }
            }
        }
        current = clip.parent;
    }
    return alpha;
}

inline float2 erf_approx(float2 x) {
    float2 v = abs(x);
    float2 v2 = v * v;
    float2 t = 1.0f / (1.0f + 0.278393f * v + 0.230389f * v2 + 0.000972f * v2 * v + 0.078108f * v2 * v2);
    float2 t2 = t * t;
    return sign(x) * (1.0f - t2 * t2);
}

inline float3 srgb_to_linear_rgb(float3 c) {
    float3 sc = clamp(c, float3(0.0f), float3(1.0f));
    return select(pow((sc + 0.055f) / 1.055f, float3(2.4f)), sc / 12.92f, sc <= float3(0.04045f));
}

inline float3 linear_to_srgb_rgb(float3 c) {
    float3 lc = clamp(c, float3(0.0f), float3(1.0f));
    return clamp(select(1.055f * pow(lc, float3(1.0f / 2.4f)) - 0.055f, lc * 12.92f, lc <= float3(0.0031308f)),
                 float3(0.0f), float3(1.0f));
}

inline float3 linear_srgb_to_oklab(float3 c) {
    float l = 0.4122214708f * c.r + 0.5363325363f * c.g + 0.0514459929f * c.b;
    float m = 0.2119034982f * c.r + 0.6806995451f * c.g + 0.1073969566f * c.b;
    float s = 0.0883024619f * c.r + 0.2817188376f * c.g + 0.6299787005f * c.b;
    float l_ = pow(max(l, 0.0f), 1.0f / 3.0f);
    float m_ = pow(max(m, 0.0f), 1.0f / 3.0f);
    float s_ = pow(max(s, 0.0f), 1.0f / 3.0f);
    return float3(
        0.2104542553f * l_ + 0.7936177850f * m_ - 0.0040720468f * s_,
        1.9779984951f * l_ - 2.4285922050f * m_ + 0.4505937099f * s_,
        0.0259040371f * l_ + 0.7827717662f * m_ - 0.8086757660f * s_
    );
}

inline float3 oklab_to_linear_srgb(float3 lab) {
    float l_ = lab.x + 0.3963377774f * lab.y + 0.2158037573f * lab.z;
    float m_ = lab.x - 0.1055613458f * lab.y - 0.0638541728f * lab.z;
    float s_ = lab.x - 0.0894841775f * lab.y - 1.2914855480f * lab.z;
    float l = l_ * l_ * l_;
    float m = m_ * m_ * m_;
    float s = s_ * s_ * s_;
    return clamp(float3(
        4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s,
        -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s,
        -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s
    ), float3(0.0f), float3(1.0f));
}

inline float4 lerp_oklab_premul(float4 p0, float4 p1, float t) {
    float tc = clamp(t, 0.0f, 1.0f);
    float a = clamp(mix(p0.a, p1.a, tc), 0.0f, 1.0f);
    float3 s0 = (p0.a > 1e-4f) ? clamp(p0.rgb / p0.a, float3(0.0f), float3(1.0f)) : float3(0.0f);
    float3 s1 = (p1.a > 1e-4f) ? clamp(p1.rgb / p1.a, float3(0.0f), float3(1.0f)) : float3(0.0f);
    float3 eff0 = (p0.a <= 1e-4f && p1.a > 1e-4f) ? s1 : s0;
    float3 eff1 = (p1.a <= 1e-4f && p0.a > 1e-4f) ? s0 : s1;
    float3 lab0 = linear_srgb_to_oklab(srgb_to_linear_rgb(eff0));
    float3 lab1 = linear_srgb_to_oklab(srgb_to_linear_rgb(eff1));
    float3 mid_srgb = linear_to_srgb_rgb(oklab_to_linear_srgb(mix(lab0, lab1, tc)));
    return float4(mid_srgb * a, a);
}

inline float eval_font_gamma_cov(float cov, float font_px, float4 fg_pm, float4 bg_pm) {
    if (cov <= 0.0001f || cov >= 0.9999f) return cov;
    float size_w = clamp((28.0f - font_px) / 16.0f, 0.0f, 1.0f);
    if (size_w <= 0.001f) return cov;
    float3 fg_rgb = (fg_pm.a > 1e-4f) ? clamp(fg_pm.rgb / fg_pm.a, float3(0.0f), float3(1.0f)) : float3(0.0f);
    float3 luma_w = float3(0.2126f, 0.7152f, 0.0722f);
    float fg_luma = dot(fg_rgb, luma_w);
    float bg_a = clamp(bg_pm.a, 0.0f, 1.0f);
    float bg_luma = (bg_pm.a > 1e-4f) ? clamp(dot(bg_pm.rgb / bg_pm.a, luma_w), 0.0f, 1.0f) : 0.5f;
    float polarity = clamp(fg_luma - bg_luma, -1.0f, 1.0f) * bg_a;
    float gamma = (polarity >= 0.0f)
        ? (1.0f + 0.12f * size_w * polarity)
        : (1.0f / (1.0f + 0.48f * size_w * (-polarity)));
    if (abs(gamma - 1.0f) <= 0.001f) return cov;
    return clamp(pow(max(cov, 1e-5f), gamma), 0.0f, 1.0f);
}

inline float4 blend_glyph_linear_premul(float4 fg_pm, float4 bg_pm, float cov) {
    float sa = clamp(fg_pm.a * cov, 0.0f, 1.0f);
    if (sa <= 1e-5f) return bg_pm;
    if (sa >= 0.9999f) return float4(fg_pm.rgb, 1.0f);
    float dst_a = clamp(bg_pm.a, 0.0f, 1.0f);
    float one_minus_sa = 1.0f - sa;
    float out_a = sa + dst_a * one_minus_sa;
    if (out_a <= 1e-5f) return float4(0.0f);
    float3 fg_srgb = (fg_pm.a > 1e-4f) ? clamp(fg_pm.rgb / fg_pm.a, float3(0.0f), float3(1.0f)) : float3(0.0f);
    float3 bg_srgb = (dst_a > 1e-4f) ? clamp(bg_pm.rgb / dst_a, float3(0.0f), float3(1.0f)) : float3(0.0f);
    float3 luma_w = float3(0.2126f, 0.7152f, 0.0722f);
    float fg_luma = dot(fg_srgb, luma_w);
    float bg_luma = (dst_a > 1e-4f) ? dot(bg_srgb, luma_w) : 0.5f;
    float polarity = clamp(fg_luma - bg_luma, -1.0f, 1.0f) * dst_a;
    float lin_w = clamp((polarity + 0.25f) * 4.0f, 0.0f, 1.0f);
    float4 srgb_col = float4(fg_pm.rgb * cov + bg_pm.rgb * one_minus_sa, out_a);
    if (lin_w <= 0.001f) return srgb_col;
    float3 fg_lin = srgb_to_linear_rgb(fg_srgb);
    float3 bg_lin = srgb_to_linear_rgb(bg_srgb);
    float3 out_lin = (fg_lin * sa + bg_lin * (dst_a * one_minus_sa)) / out_a;
    float4 lin_col = float4(linear_to_srgb_rgb(out_lin) * out_a, out_a);
    return mix(srgb_col, lin_col, lin_w);
}

inline float eval_acrylic_grain(float2 p, float scale) {
    float sc = max(scale, 1.0f);
    uint gx = uint(max(0, int(floor(p.x / sc))));
    uint gy = uint(max(0, int(floor(p.y / sc))));
    uint h = gx * 747796405u + gy * 2891336453u + 277803737u;
    h = ((h >> ((h >> 28u) + 4u)) ^ h) * 277803737u;
    h = (h >> 22u) ^ h;
    float u0 = float(h & 65535u) / 65535.0f;
    float u1 = float((h >> 16u) & 65535u) / 65535.0f;
    return (u0 + u1) - 1.0f;
}

inline float2 kt_seg_dist_s(float2 p, float2 a, float2 b) {
    float2 pa = p - a;
    float2 ba = b - a;
    float len2 = max(dot(ba, ba), 1e-6f);
    float t = clamp(dot(pa, ba) / len2, 0.0f, 1.0f);
    return float2(length(pa - ba * t), t * sqrt(len2));
}

inline float coverage(float2 p, Primitive prim, texture2d<float, access::sample> atlas, sampler atlas_sampler) {
    if ((prim.flags_clip & 16u) != 0u) {
        float2 extent = prim.bounds.zw - prim.bounds.xy;
        if (any(p < prim.bounds.xy) || any(p > prim.bounds.zw) || any(extent <= float2(0.0f))) {
            return 0.0f;
        }
        float2 uv0 = float2(float(prim.uv_min & 65535u), float(prim.uv_min >> 16u));
        float2 uv1 = float2(float(prim.uv_max & 65535u), float(prim.uv_max >> 16u));
        uint aw = atlas.get_width();
        uint ah = atlas.get_height();
        float2 atlas_dim = float2(float(aw), float(ah));
        float2 a0 = (uv0 / 65535.0f) * atlas_dim;
        float2 a1 = (uv1 / 65535.0f) * atlas_dim;
        float2 span = a1 - a0;
        if (all(abs(span - extent) < float2(0.08f)) && all(abs(prim.bounds.xy - round(prim.bounds.xy)) < float2(0.02f))) {
            int2 tc = clamp(int2(round(a0)) + int2(floor(p - prim.bounds.xy)), int2(0), int2(int(aw) - 1, int(ah) - 1));
            return atlas.read(uint2(tc)).r;
        }
        float2 uv = mix(uv0, uv1, (p - prim.bounds.xy) / extent) / 65535.0f;
        return atlas.sample(atlas_sampler, uv, level(0.0f)).r;
    }
    float max_r = max(max(prim.radii.x, prim.radii.y), max(prim.radii.z, prim.radii.w));
    float distance;
    if (max_r <= 0.001f) {
        float2 d_box = abs(p - (prim.bounds.xy + prim.bounds.zw) * 0.5f) - (prim.bounds.zw - prim.bounds.xy) * 0.5f;
        distance = max(d_box.x, d_box.y);
    } else {
        distance = box_distance(p, prim.bounds, prim.radii);
    }
    if (prim.effects.x > 0.0f) {
        float half_border = prim.effects.x * 0.5f;
        distance = abs(distance + half_border) - half_border;
    }
    return clamp(0.5f - distance, 0.0f, 1.0f);
}

inline float4 unpack_rgba8(uint packed) {
    return float4(
        float(packed & 255u),
        float((packed >> 8u) & 255u),
        float((packed >> 16u) & 255u),
        float((packed >> 24u) & 255u)
    ) / 255.0f;
}

inline uint mica_cell(constant FrameUniform& frame, uint ix, uint iy) {
    uint4 row = frame.mica_grid[iy];
    if (ix == 0u) return row.x;
    if (ix == 1u) return row.y;
    if (ix == 2u) return row.z;
    return row.w;
}

inline float4 sample_mica(float2 p, constant FrameUniform& frame) {
    float2 uv = clamp(p / max(float2(frame.extent), float2(1.0f)), float2(0.0f), float2(1.0f)) * 3.0f;
    uint2 i0 = min(uint2(uv), uint2(2u, 2u));
    float2 f = uv - float2(i0);
    float4 c00 = unpack_rgba8(mica_cell(frame, i0.x, i0.y));
    float4 c10 = unpack_rgba8(mica_cell(frame, i0.x + 1u, i0.y));
    float4 c01 = unpack_rgba8(mica_cell(frame, i0.x, i0.y + 1u));
    float4 c11 = unpack_rgba8(mica_cell(frame, i0.x + 1u, i0.y + 1u));
    return mix(mix(c00, c10, f.x), mix(c01, c11, f.x), f.y);
}

kernel void compose(
    constant Primitive* primitives [[buffer(0)]],
    constant uint* indices [[buffer(1)]],
    constant Tile* tiles [[buffer(2)]],
    constant Clip* clips [[buffer(3)]],
    constant FrameUniform& frame [[buffer(4)]],
    texture2d<float, access::sample> atlas [[texture(0)]],
    texture2d<float, access::write> output [[texture(1)]],
    texture2d<float, access::sample> color_atlas [[texture(2)]],
    texture2d<float, access::read> scene_tex [[texture(3)]],
    texture2d<float, access::sample> blur_tex [[texture(4)]],
    constant float* waveform_data [[buffer(5)]],
    sampler atlas_sampler [[sampler(0)]],
    uint2 group [[threadgroup_position_in_grid]],
    uint2 local [[thread_position_in_threadgroup]],
    uint tid [[thread_index_in_threadgroup]])
{
    threadgroup uint tile_indices[64];
    uint tile_index = group.y * frame.groups_x + group.x;
    if (tile_index >= frame.tile_count) {
        return;
    }
    Tile tile = tiles[tile_index];
    uint primitive_count = tile.count;
    uint2 pixel = uint2(tile.x, tile.y) * 16u + local;
    float2 p = float2(pixel) + 0.5f;
    uint pass_mode = frame.pad1 >> 28u;
    uint split_id = frame.pad1 & 0x0FFFFFFFu;
    float4 color = float4(0.0f);
    if (pass_mode == 2u) {
        uint2 clamped_px = min(pixel, max(frame.extent, uint2(1u)) - uint2(1u));
        color = scene_tex.read(clamped_px);
    } else if (frame.mica_enabled != 0u) {
        color = sample_mica(p, frame);
        if ((frame.render_flags & 4u) != 0u) {
            float g_off = eval_acrylic_grain(p, 1.0f) * 0.018f * color.a;
            color = float4(clamp(color.rgb + float3(g_off), float3(0.0f), float3(color.a)), color.a);
        }
    }

    for (uint start = 0u; start < primitive_count; start += 64u) {
        uint count = min(64u, primitive_count - start);
        if (tid < count) {
            tile_indices[tid] = indices[tile.offset + start + tid];
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (uint i = 0u; i < count; ++i) {
            uint prim_id = tile_indices[i];
            if (pass_mode == 1u && prim_id >= split_id) continue;
            if (pass_mode == 2u && prim_id < split_id) continue;
            Primitive prim = primitives[prim_id];
            float clip_a = clip_coverage(p, prim.flags_clip >> 16u, clips, frame.clip_count);
            if (clip_a <= 0.0001f) continue;

            if ((prim.flags_clip & 0xF672u) == 0u && prim.effects.y > 0.0f) {
                float2 origin = float2(prim.effects.w, prim.shadow_y);
                float spread = prim.effects.z;
                float sigma = prim.effects.y * sqrt(2.0f);
                float2 amount = (erf_approx((p - prim.bounds.xy - origin + spread) / sigma)
                    - erf_approx((p - prim.bounds.zw - origin - spread) / sigma)) * 0.5f;
                float alpha = prim.color.a * amount.x * amount.y * clip_a;
                color = float4(0.0f, 0.0f, 0.0f, alpha) + color * (1.0f - alpha);
            }

            float4 source = float4(0.0f);
            if ((prim.flags_clip & 0xC000u) == 0xC000u) {
                // 原生波形/面积带图元：1 序列 = 1 图元，逐像素按 1D 高度数据求填充 + 描边 + 虚线
                uint base = prim.uv_min;
                uint count = prim.uv_max;
                if (count >= 2u && prim.radii.y > 0.0f && all(p >= prim.bounds.xy) && all(p <= prim.bounds.zw)) {
                    float x0 = prim.radii.x;
                    float dx = prim.radii.y;
                    float y_base = prim.radii.z;
                    float y_scale = prim.radii.w;
                    float fidx = clamp((p.x - x0) / dx, 0.0f, float(count - 1u));
                    uint i0 = min(uint(fidx), count - 2u);
                    float frac = fidx - float(i0);
                    float h0 = waveform_data[base + i0];
                    float h1 = waveform_data[base + i0 + 1u];
                    float h = mix(h0, h1, frac);
                    float y_top = y_base + h * y_scale;
                    float stroke_half = prim.effects.x;
                    float fill_alpha = prim.effects.y;
                    float dash_period = prim.effects.z;
                    float dash_duty = prim.effects.w;
                    float slope = (h1 - h0) * y_scale / dx;
                    float inv_len = rsqrt(1.0f + slope * slope);
                    float fill_cov = clamp((p.y - y_top) * inv_len + 0.5f, 0.0f, 1.0f) * fill_alpha;
                    float stroke_cov = 0.0f;
                    if (stroke_half > 0.0f) {
                        float2 pa = float2(x0 + float(i0) * dx, y_base + h0 * y_scale);
                        float2 pb = float2(pa.x + dx, y_base + h1 * y_scale);
                        float2 best = kt_seg_dist_s(p, pa, pb);
                        uint best_seg = i0;
                        float reach = stroke_half + 0.5f;
                        if (i0 > 0u && frac * dx <= reach) {
                            float hp = waveform_data[base + i0 - 1u];
                            float2 cand = kt_seg_dist_s(p, float2(pa.x - dx, y_base + hp * y_scale), pa);
                            if (cand.x < best.x) { best = cand; best_seg = i0 - 1u; }
                        }
                        if (i0 + 2u < count && (1.0f - frac) * dx <= reach) {
                            float hn = waveform_data[base + i0 + 2u];
                            float2 cand = kt_seg_dist_s(p, pb, float2(pb.x + dx, y_base + hn * y_scale));
                            if (cand.x < best.x) { best = cand; best_seg = i0 + 1u; }
                        }
                        stroke_cov = clamp(0.5f - (best.x - stroke_half), 0.0f, 1.0f);
                        if (dash_period > 0.0f && stroke_cov > 0.0f) {
                            float s = waveform_data[base + count + best_seg] + best.y;
                            float dash_len = dash_period * dash_duty;
                            float phase = s - floor(s / dash_period) * dash_period;
                            float dash_sdf = (phase < dash_len)
                                ? min(phase, dash_len - phase)
                                : max(dash_len - phase, phase - dash_period);
                            stroke_cov *= clamp(dash_sdf + 0.5f, 0.0f, 1.0f);
                        }
                    }
                    float4 fill = prim.color * fill_cov;
                    float4 stroke = prim.color * stroke_cov;
                    source = stroke + fill * (1.0f - stroke.a);
                    source.a = clamp(source.a, 0.0f, 1.0f);
                }
            } else if ((prim.flags_clip & 0x8000u) != 0u) {
                float2 a = prim.radii.xy;
                float2 b = prim.radii.zw;
                float2 pa = p - a;
                float2 ba = b - a;
                float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6f), 0.0f, 1.0f);
                float d = length(pa - ba * h) - prim.effects.x;
                source = prim.color * clamp(0.5f - d, 0.0f, 1.0f);
            } else if ((prim.flags_clip & 32u) != 0u) {
                float2 extent = prim.bounds.zw - prim.bounds.xy;
                float cov = clamp(0.5f - box_distance(p, prim.bounds, prim.radii), 0.0f, 1.0f);
                if (cov > 0.0f && all(extent > float2(0.0f))) {
                    float2 uv0 = float2(float(prim.uv_min & 65535u), float(prim.uv_min >> 16u));
                    float2 uv1 = float2(float(prim.uv_max & 65535u), float(prim.uv_max >> 16u));
                    float2 uv = mix(uv0, uv1, (p - prim.bounds.xy) / extent) / 65535.0f;
                    float4 tex = color_atlas.sample(atlas_sampler, uv, level(0.0f));
                    float4 tex_pm = float4(tex.rgb * tex.a, tex.a);
                    source = tex_pm * prim.color * cov;
                }
            } else if ((prim.flags_clip & 512u) != 0u) {
                float reveal_radius = prim.effects.y;
                if (reveal_radius > 0.001f && all(p >= prim.bounds.xy) && all(p <= prim.bounds.zw)) {
                    float dist = length(p - float2(prim.effects.w, prim.shadow_y));
                    if (dist < reveal_radius) {
                        float u = clamp(1.0f - dist / reveal_radius, 0.0f, 1.0f);
                        float radial = u * u;
                        float4 eval_bounds = prim.bounds;
                        float4 eval_radii = prim.radii;
                        uint clip_idx = prim.flags_clip >> 16u;
                        if (clip_idx != 65535u && clip_idx < frame.clip_count) {
                            Clip c = clips[clip_idx];
                            if ((c.flags & 1u) != 0u) {
                                eval_bounds = c.bounds;
                            }
                        }
                        float d = box_distance(p, eval_bounds, eval_radii);
                        if (prim.effects.x > 0.0f || (prim.flags_clip & 4u) != 0u) {
                            float bw = (prim.effects.x > 0.0f) ? prim.effects.x : 1.0f;
                            float half_border = bw * 0.5f;
                            d = abs(d + half_border) - half_border;
                        }
                        float geom_cov = clamp(0.5f - d, 0.0f, 1.0f);
                        float intensity = (prim.effects.z > 0.0f) ? prim.effects.z : 1.0f;
                        float cov = clamp(geom_cov * radial * intensity, 0.0f, 1.0f);
                        source = prim.color * cov;
                    }
                }
            } else if ((prim.flags_clip & 1024u) != 0u && (prim.flags_clip & 16u) == 0u) {
                float rim_w = max(prim.effects.x, 1.0f);
                float half_rim = rim_w * 0.5f;
                float fresnel_glow = max(prim.effects.z, 0.0f);
                float d = box_distance(p, prim.bounds, prim.radii);
                float d_rim = abs(d + half_rim) - half_rim;
                float stroke_cov = clamp(0.5f - d_rim, 0.0f, 1.0f);
                float glow_cov = (d <= 0.0f && fresnel_glow > 0.001f) ? (exp(d * 0.55f) * fresnel_glow * 0.35f) : 0.0f;
                if (stroke_cov > 0.0001f || glow_cov > 0.0001f) {
                    float2 raw_ldir = float2(prim.effects.w, prim.shadow_y);
                    float l_len = length(raw_ldir);
                    float2 ldir = (l_len > 1e-4f) ? (raw_ldir / l_len) : float2(0.0f, -1.0f);
                    float nx = box_distance(p + float2(0.5f, 0.0f), prim.bounds, prim.radii) -
                               box_distance(p - float2(0.5f, 0.0f), prim.bounds, prim.radii);
                    float ny = box_distance(p + float2(0.0f, 0.5f), prim.bounds, prim.radii) -
                               box_distance(p - float2(0.0f, 0.5f), prim.bounds, prim.radii);
                    float2 n_vec = float2(nx, ny);
                    float n_len = length(n_vec);
                    float2 nrm = (n_len > 1e-5f) ? (n_vec / n_len) : float2(0.0f, -1.0f);
                    float ndotl = clamp(dot(nrm, ldir), -1.0f, 1.0f);
                    float top_factor = pow(clamp(ndotl * 0.5f + 0.5f, 0.0f, 1.0f), 1.8f);
                    float grazing = 1.0f - abs(ndotl);
                    float top_w = clamp(top_factor + 0.22f * grazing * clamp(ndotl + 0.35f, 0.0f, 1.0f), 0.0f, 1.0f);
                    float bot_w = pow(clamp(-ndotl, 0.0f, 1.0f), 1.4f);
                    float4 bot_col = float4(
                        float(prim.uv_min & 65535u),
                        float(prim.uv_min >> 16u),
                        float(prim.uv_max & 65535u),
                        float(prim.uv_max >> 16u)
                    ) / 65535.0f;
                    float4 rim_raw = prim.color * top_w + bot_col * bot_w;
                    float rim_a = clamp(rim_raw.a, 0.0f, 1.0f);
                    float4 rim_col = float4(clamp(rim_raw.rgb, float3(0.0f), float3(rim_a)), rim_a);
                    float4 stroke_src = rim_col * stroke_cov;
                    float4 glow_raw = prim.color * (clamp(ndotl, 0.0f, 1.0f) * glow_cov);
                    float glow_a = clamp(glow_raw.a, 0.0f, 1.0f);
                    float4 glow_src = float4(clamp(glow_raw.rgb, float3(0.0f), float3(glow_a)), glow_a);
                    float4 combined = stroke_src + glow_src * (1.0f - stroke_src.a);
                    float src_a = clamp(combined.a, 0.0f, 1.0f);
                    source = float4(clamp(combined.rgb, float3(0.0f), float3(src_a)), src_a);
                }
            } else if ((prim.flags_clip & 8192u) != 0u && (prim.flags_clip & 16u) == 0u) {
                float cov_outer = clamp(0.5f - box_distance(p, prim.bounds, prim.radii), 0.0f, 1.0f);
                if (cov_outer > 0.0001f) {
                    float2 p_s = p - float2(prim.effects.w, prim.shadow_y);
                    float d_in = box_distance(p_s, prim.bounds, prim.radii) + prim.effects.z;
                    float inv_s = 1.0f / (max(prim.effects.y, 0.25f) * 1.41421356f);
                    float erfv = erf_approx(float2(d_in * inv_s, 0.0f)).x;
                    float inset_a = clamp(0.5f * (1.0f + erfv), 0.0f, 1.0f) * cov_outer;
                    source = prim.color * inset_a;
                }
            } else if ((prim.flags_clip & 64u) != 0u && (prim.flags_clip & 16u) == 0u) {
                float cov = coverage(p, prim, atlas, atlas_sampler);
                if (pass_mode == 2u) {
                    float2 uv = clamp(p / max(float2(frame.extent), float2(1.0f)), float2(0.0f), float2(1.0f));
                    float4 blurred = blur_tex.sample(atlas_sampler, uv, level(0.0f));
                    float3 tint_rgb = prim.color.rgb / max(prim.color.a, 0.001f);
                    float tint_luma = dot(tint_rgb, float3(0.299f, 0.587f, 0.114f));
                    float bg_luma = dot(blurred.rgb, float3(0.299f, 0.587f, 0.114f));
                    float3 lum_bg = clamp(blurred.rgb + float3((tint_luma - bg_luma) * 0.55f), float3(0.0f), float3(1.0f));
                    float3 frosted_rgb = prim.color.rgb + lum_bg * (1.0f - prim.color.a);
                    float grain = eval_acrylic_grain(p, 1.0f) * 0.015f;
                    frosted_rgb = clamp(frosted_rgb + float3(grain), float3(0.0f), float3(1.0f));
                    float4 frosted = float4(frosted_rgb, prim.color.a + blurred.a * (1.0f - prim.color.a));
                    float ca = cov * clip_a;
                    color = frosted * ca + color * (1.0f - ca);
                    continue;
                }
                source = prim.color * cov;
            } else if ((prim.flags_clip & 4096u) != 0u && (prim.flags_clip & 16u) == 0u) {
                float cov = coverage(p, prim, atlas, atlas_sampler);
                float grain_scale = max(prim.effects.y, 1.0f);
                float grain_amp = clamp(prim.effects.z, 0.0f, 0.25f);
                float g_off = eval_acrylic_grain(p, grain_scale) * grain_amp * prim.color.a;
                float3 base_rgb = clamp(prim.color.rgb + float3(g_off), float3(0.0f), float3(prim.color.a));
                source = float4(base_rgb, prim.color.a) * cov;
            } else if ((prim.flags_clip & 2u) != 0u && (prim.flags_clip & 16u) == 0u) {
                float2 g0 = float2(prim.effects.w, prim.shadow_y);
                float2 g1 = float2(prim.effects.y, prim.effects.z);
                float2 gdir = g1 - g0;
                float len2 = dot(gdir, gdir);
                if (len2 <= 1e-6f) {
                    g0 = prim.bounds.xy;
                    gdir = float2(0.0f, prim.bounds.w - prim.bounds.y);
                    len2 = dot(gdir, gdir);
                }
                float t = (len2 > 1e-6f) ? clamp(dot(p - g0, gdir) / len2, 0.0f, 1.0f) : 0.0f;
                float4 c1 = float4(
                    float(prim.uv_min & 65535u),
                    float(prim.uv_min >> 16u),
                    float(prim.uv_max & 65535u),
                    float(prim.uv_max >> 16u)
                ) / 65535.0f;
                float4 base_color = ((prim.flags_clip & 2048u) != 0u)
                    ? lerp_oklab_premul(prim.color, c1, t)
                    : mix(prim.color, c1, t);
                source = base_color * coverage(p, prim, atlas, atlas_sampler);
            } else {
                float cov = coverage(p, prim, atlas, atlas_sampler);
                if ((frame.render_flags & 2u) != 0u && (prim.flags_clip & 0x0110u) == 0x0110u) {
                    if (cov > 0.0001f) {
                        float font_px = (prim.effects.x > 0.5f) ? prim.effects.x : 13.0f;
                        cov = eval_font_gamma_cov(cov, font_px, prim.color, color);
                        color = blend_glyph_linear_premul(prim.color, color, cov * clip_a);
                    }
                    continue;
                }
                source = prim.color * cov;
            }
            source *= clip_a;
            color = source + color * (1.0f - source.a);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
    }

    if (pass_mode != 1u && (frame.render_flags & 1u) != 0u && color.a > 0.0f) {
        float ign = fract(52.9829189f * fract(dot(float2(pixel), float2(0.06711056f, 0.00583715f))));
        color = float4(clamp(color.rgb + float3((ign - 0.5f) / 255.0f), float3(0.0f), float3(1.0f)), color.a);
    }
    if (all(pixel < frame.extent)) {
        output.write(color, pixel);
    }
}

inline void sample_gauss_1d(uint2 gid, float2 dir,
                            texture2d<float, access::sample> blur_src,
                            sampler blur_sampler,
                            texture2d<float, access::write> blur_dst) {
    uint2 dst_sz = uint2(blur_dst.get_width(), blur_dst.get_height());
    if (gid.x >= dst_sz.x || gid.y >= dst_sz.y) return;
    float2 uv = (float2(gid) + 0.5f) / float2(dst_sz);
    float2 texel = dir * (1.9f / max(float2(dst_sz), float2(1.0f)));
    const float w[7] = {0.13625f, 0.12889f, 0.10932f, 0.08316f, 0.05674f, 0.03472f, 0.01904f};
    float4 acc = blur_src.sample(blur_sampler, uv, level(0.0f)) * w[0];
    for (int k = 1; k <= 6; ++k) {
        float2 off = texel * float(k);
        acc += (blur_src.sample(blur_sampler, clamp(uv + off, float2(0.0f), float2(1.0f)), level(0.0f))
              + blur_src.sample(blur_sampler, clamp(uv - off, float2(0.0f), float2(1.0f)), level(0.0f))) * w[k];
    }
    blur_dst.write(acc, gid);
}

kernel void blur_h(
    texture2d<float, access::sample> blur_src [[texture(0)]],
    texture2d<float, access::write> blur_dst [[texture(1)]],
    sampler blur_sampler [[sampler(0)]],
    uint2 gid [[thread_position_in_grid]]) {
    sample_gauss_1d(gid, float2(1.0f, 0.0f), blur_src, blur_sampler, blur_dst);
}

kernel void blur_v(
    texture2d<float, access::sample> blur_src [[texture(0)]],
    texture2d<float, access::write> blur_dst [[texture(1)]],
    sampler blur_sampler [[sampler(0)]],
    uint2 gid [[thread_position_in_grid]]) {
    sample_gauss_1d(gid, float2(0.0f, 1.0f), blur_src, blur_sampler, blur_dst);
}

struct VertexOut {
    float4 position [[position]];
};

vertex VertexOut fullscreen(uint index [[vertex_id]]) {
    const float2 positions[3] = {float2(-1.0f, -1.0f), float2(3.0f, -1.0f), float2(-1.0f, 3.0f)};
    VertexOut out;
    out.position = float4(positions[index], 0.0f, 1.0f);
    return out;
}

fragment float4 present(VertexOut vert [[stage_in]],
                        texture2d<float, access::read> composed [[texture(0)]]) {
    uint2 coord = min(uint2(vert.position.xy),
                      uint2(max(1u, composed.get_width()) - 1u, max(1u, composed.get_height()) - 1u));
    return composed.read(coord);
}
