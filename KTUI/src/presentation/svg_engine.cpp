#include <ktui/presentation/svg_engine.hpp>
#include <ktui/core/light_mutex.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable: 4244 4267 4305 4456 4457 4458 4996)
#endif
#define NANOSVG_IMPLEMENTATION
#include <nanosvg.h>
#define NANOSVGRAST_IMPLEMENTATION
#include <nanosvgrast.h>
#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace ktui {

namespace {

uint64_t fnv1a_hash(std::string_view data, uint64_t seed = 0xcbf29ce484222325ULL) noexcept {
    uint64_t h = seed;
    for (unsigned char c : data) {
        h ^= static_cast<uint64_t>(c);
        h *= 0x100000001b3ULL;
    }
    return h;
}

uint64_t combine_hash(uint64_t h, uint64_t v) noexcept {
    h ^= v;
    h *= 0x100000001b3ULL;
    return h;
}

// 线程安全文件内容缓存 (扁平 vector，避免 std::unordered_map 模板膨胀)
std::string load_svg_file_cached(const std::string& path) {
    static LightMutex mtx;
    static std::vector<std::pair<std::string, std::string>> file_cache;

    LightLock lock(mtx);
    for (const auto& kv : file_cache) {
        if (kv.first == path) return kv.second;
    }

    std::string content;
#if !defined(__EMSCRIPTEN__)
    std::FILE* fp = nullptr;
#  if defined(_WIN32)
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (wlen > 0) {
        std::wstring wpath(static_cast<size_t>(wlen), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath.data(), wlen);
        fp = _wfopen(wpath.c_str(), L"rb");
    }
#  else
    fp = std::fopen(path.c_str(), "rb");
#  endif
    if (fp) {
        if (std::fseek(fp, 0, SEEK_END) == 0) {
            long sz = std::ftell(fp);
            if (sz > 0 && sz <= 16L * 1024L * 1024L) {
                std::rewind(fp);
                content.resize(static_cast<size_t>(sz));
                size_t got = std::fread(content.data(), 1, content.size(), fp);
                content.resize(got);
            }
        }
        std::fclose(fp);
    }
#endif
    static constexpr size_t kMaxFileCache = 256;
    if (!content.empty()) {
        if (file_cache.size() >= kMaxFileCache) {
            file_cache.erase(file_cache.begin());
        }
        file_cache.emplace_back(path, content);
    }
    return content;
}

// 在内存中对 R8 蒙版执行双线性旋转采样 (用于设置齿轮等需要连续旋转动效的 SVG 图标，零重复解析 XML)
void rotate_r8_bilinear(const uint8_t* src, uint32_t w, uint32_t h, float angle_rad, uint8_t* dst) noexcept {
    const float cx = (static_cast<float>(w) - 1.0f) * 0.5f;
    const float cy = (static_cast<float>(h) - 1.0f) * 0.5f;
    const float ca = std::cos(-angle_rad);
    const float sa = std::sin(-angle_rad);

    for (uint32_t y = 0; y < h; ++y) {
        float dy = static_cast<float>(y) - cy;
        for (uint32_t x = 0; x < w; ++x) {
            float dx = static_cast<float>(x) - cx;
            float sx = cx + dx * ca - dy * sa;
            float sy = cy + dx * sa + dy * ca;

            int x0 = static_cast<int>(std::floor(sx));
            int y0 = static_cast<int>(std::floor(sy));
            float fx = sx - static_cast<float>(x0);
            float fy = sy - static_cast<float>(y0);

            auto sample = [&](int ix, int iy) noexcept -> float {
                if (ix < 0 || iy < 0 || ix >= static_cast<int>(w) || iy >= static_cast<int>(h)) return 0.0f;
                return static_cast<float>(src[static_cast<size_t>(iy) * w + static_cast<size_t>(ix)]);
            };

            float c00 = sample(x0, y0);
            float c10 = sample(x0 + 1, y0);
            float c01 = sample(x0, y0 + 1);
            float c11 = sample(x0 + 1, y0 + 1);
            float c0 = c00 + fx * (c10 - c00);
            float c1 = c01 + fx * (c11 - c01);
            float val = c0 + fy * (c1 - c0);
            dst[static_cast<size_t>(y) * w + x] = static_cast<uint8_t>(std::clamp(std::lround(val), 0L, 255L));
        }
    }
}

// 线程内复用单个 NanoSVG 光栅器，避免首帧每个 SVG 图标重复分配/销毁
NSVGrasterizer* thread_svg_rasterizer() {
    struct Holder {
        NSVGrasterizer* ptr{nullptr};
        ~Holder() { if (ptr) nsvgDeleteRasterizer(ptr); }
    };
    static thread_local Holder s_holder;
    if (!s_holder.ptr) {
        s_holder.ptr = nsvgCreateRasterizer();
    }
    return s_holder.ptr;
}

// 超采样倍数：NanoSVG 内置仅 5 次垂直子采样 (~20 级覆盖率)，小图标 (<=96px) 用 3x、
// 中大图标用 2x 先高分辨率光栅化再盒式降采样，消除细描边粗细跳动与横线阶梯
uint32_t svg_supersample_factor(uint32_t px_w, uint32_t px_h) noexcept {
    const uint32_t area = px_w * px_h;
    if (area <= 96u * 96u) return 3u;
    if (area <= 256u * 256u) return 2u;
    return 1u;
}

// 缓存未旋转的基础 NanoSVG 光栅化 R8 蒙版，返回 shared_ptr 杜绝并发扩容悬空引用
std::shared_ptr<const std::vector<uint8_t>> rasterize_base_r8(uint64_t base_key, std::string_view svg_xml,
                                                              uint32_t px_w, uint32_t px_h) {
    static LightMutex mtx;
    static std::vector<std::pair<uint64_t, std::shared_ptr<const std::vector<uint8_t>>>> base_cache;
    static constexpr size_t kMaxBaseCache = 512;

    {
        LightLock lock(mtx);
        for (const auto& kv : base_cache) {
            if (kv.first == base_key) return kv.second;
        }
    }

    auto alpha_mask = std::make_shared<std::vector<uint8_t>>(static_cast<size_t>(px_w) * px_h, 0);

    // nsvgParse 会原地修改输入字符串，必须拷贝一份以 '\0' 结尾的缓冲区
    bool ok = false;
    std::string mutable_xml(svg_xml);
    NSVGimage* image = nsvgParse(mutable_xml.data(), "px", 96.0f);
    if (image) {
        if (image->width > 0.0f && image->height > 0.0f) {
            NSVGrasterizer* rast = thread_svg_rasterizer();
            if (rast) {
                const uint32_t ss = svg_supersample_factor(px_w, px_h);
                const uint32_t rw = px_w * ss;
                const uint32_t rh = px_h * ss;
                std::vector<uint8_t> rgba(static_cast<size_t>(rw) * rh * 4u, 0);
                float scale_x = static_cast<float>(rw) / image->width;
                float scale_y = static_cast<float>(rh) / image->height;
                float scale = std::min(scale_x, scale_y);
                float tx = (static_cast<float>(rw) - image->width * scale) * 0.5f;
                float ty = (static_cast<float>(rh) - image->height * scale) * 0.5f;

                nsvgRasterize(rast, image, tx, ty, scale, rgba.data(),
                              static_cast<int>(rw), static_cast<int>(rh),
                              static_cast<int>(rw) * 4);

                // 超采样蒙版盒式降采样回目标像素尺寸 (alpha 平均值即正确覆盖率)
                const uint32_t taps = ss * ss;
                for (uint32_t y = 0; y < px_h; ++y) {
                    for (uint32_t x = 0; x < px_w; ++x) {
                        uint32_t acc = 0;
                        for (uint32_t sy = 0; sy < ss; ++sy) {
                            const uint8_t* row = rgba.data() +
                                (static_cast<size_t>(y) * ss + sy) * rw * 4u;
                            for (uint32_t sx = 0; sx < ss; ++sx) {
                                acc += row[(static_cast<size_t>(x) * ss + sx) * 4u + 3u];
                            }
                        }
                        (*alpha_mask)[static_cast<size_t>(y) * px_w + x] =
                            static_cast<uint8_t>((acc + taps / 2u) / taps);
                    }
                }
                ok = true;
            }
        }
        nsvgDelete(image);
    }

    std::shared_ptr<const std::vector<uint8_t>> result = std::move(alpha_mask);
    if (ok) {
        LightLock lock(mtx);
        for (const auto& kv : base_cache) {
            if (kv.first == base_key) return kv.second;
        }
        if (base_cache.size() >= kMaxBaseCache) {
            base_cache.erase(base_cache.begin());
        }
        base_cache.emplace_back(base_key, result);
    }
    return result;
}

// 缓存完整彩色 NanoSVG 光栅化 RGBA8 位图（保留 SVG 多色填充与渐变）
std::shared_ptr<const std::vector<uint8_t>> rasterize_base_rgba8(uint64_t base_key, std::string_view svg_xml,
                                                                 uint32_t px_w, uint32_t px_h) {
    static LightMutex mtx;
    static std::vector<std::pair<uint64_t, std::shared_ptr<const std::vector<uint8_t>>>> rgba_cache;
    static constexpr size_t kMaxRgbaCache = 256;

    {
        LightLock lock(mtx);
        for (const auto& kv : rgba_cache) {
            if (kv.first == base_key) return kv.second;
        }
    }

    auto rgba = std::make_shared<std::vector<uint8_t>>(static_cast<size_t>(px_w) * px_h * 4u, static_cast<uint8_t>(0));

    bool ok = false;
    std::string mutable_xml(svg_xml);
    NSVGimage* image = nsvgParse(mutable_xml.data(), "px", 96.0f);
    if (image) {
        if (image->width > 0.0f && image->height > 0.0f) {
            NSVGrasterizer* rast = thread_svg_rasterizer();
            if (rast) {
                const uint32_t ss = svg_supersample_factor(px_w, px_h);
                const uint32_t rw = px_w * ss;
                const uint32_t rh = px_h * ss;
                std::vector<uint8_t> hi_res(static_cast<size_t>(rw) * rh * 4u, 0);
                float scale_x = static_cast<float>(rw) / image->width;
                float scale_y = static_cast<float>(rh) / image->height;
                float scale = std::min(scale_x, scale_y);
                float tx = (static_cast<float>(rw) - image->width * scale) * 0.5f;
                float ty = (static_cast<float>(rh) - image->height * scale) * 0.5f;

                nsvgRasterize(rast, image, tx, ty, scale, hi_res.data(),
                              static_cast<int>(rw), static_cast<int>(rh),
                              static_cast<int>(rw) * 4);

                // 超采样盒式降采样：按 alpha 加权累加非预乘 RGBA，避免边缘发暗
                const uint32_t taps = ss * ss;
                for (uint32_t y = 0; y < px_h; ++y) {
                    for (uint32_t x = 0; x < px_w; ++x) {
                        uint32_t sum_a = 0, sum_r = 0, sum_g = 0, sum_b = 0;
                        for (uint32_t sy = 0; sy < ss; ++sy) {
                            const uint8_t* row = hi_res.data() +
                                (static_cast<size_t>(y) * ss + sy) * rw * 4u;
                            for (uint32_t sx = 0; sx < ss; ++sx) {
                                const uint8_t* px = row + (static_cast<size_t>(x) * ss + sx) * 4u;
                                const uint32_t a = px[3];
                                sum_a += a;
                                sum_r += px[0] * a;
                                sum_g += px[1] * a;
                                sum_b += px[2] * a;
                            }
                        }
                        const size_t out = (static_cast<size_t>(y) * px_w + x) * 4u;
                        (*rgba)[out + 3u] = static_cast<uint8_t>((sum_a + taps / 2u) / taps);
                        if (sum_a > 0) {
                            (*rgba)[out + 0u] = static_cast<uint8_t>((sum_r + sum_a / 2u) / sum_a);
                            (*rgba)[out + 1u] = static_cast<uint8_t>((sum_g + sum_a / 2u) / sum_a);
                            (*rgba)[out + 2u] = static_cast<uint8_t>((sum_b + sum_a / 2u) / sum_a);
                        }
                    }
                }
                ok = true;
            }
        }
        nsvgDelete(image);
    }

    if (!ok) {
        return nullptr;
    }

    std::shared_ptr<const std::vector<uint8_t>> result = std::move(rgba);
    {
        LightLock lock(mtx);
        for (const auto& kv : rgba_cache) {
            if (kv.first == base_key) return kv.second;
        }
        if (rgba_cache.size() >= kMaxRgbaCache) {
            rgba_cache.erase(rgba_cache.begin());
        }
        rgba_cache.emplace_back(base_key, result);
    }
    return result;
}

} // namespace

void SvgEngine::draw_svg_xml(PaintContext& ctx,
                             std::string_view svg_xml,
                             Rect dst_rect,
                             Color tint,
                             float rotation_rad) {
    if (svg_xml.empty() || tint.a <= 0.001f || dst_rect.width() <= 0.0f || dst_rect.height() <= 0.0f) {
        return;
    }

    const uint64_t xml_hash = fnv1a_hash(svg_xml);
    const float scale = std::max(1.0f, ctx.render_scale());
    const uint32_t px_w = std::clamp(static_cast<uint32_t>(std::max(1L, std::lround(dst_rect.width() * scale))), 1U, 256U);
    const uint32_t px_h = std::clamp(static_cast<uint32_t>(std::max(1L, std::lround(dst_rect.height() * scale))), 1U, 256U);

    // 角度量化至 3° 步长 (120 档，覆盖 360° 丝滑旋转且限制图集槽位占用)
    constexpr float kTwoPi = 6.28318530718f;
    float norm_ang = std::fmod(rotation_rad, kTwoPi);
    if (norm_ang < 0.0f) norm_ang += kTwoPi;
    int angle_bucket = static_cast<int>(std::lround(norm_ang / kTwoPi * 120.0f)) % 120;

    uint64_t base_key = combine_hash(combine_hash(xml_hash, px_w), px_h);
    uint64_t atlas_key = combine_hash(base_key, static_cast<uint64_t>(angle_bucket) + 0x517cc1b727220a95ULL);

    Rect aligned_dst = dst_rect;
    if (ctx.pixel_snapping() && angle_bucket == 0) {
        const float inv_s = 1.0f / scale;
        aligned_dst.min_x = std::round(dst_rect.min_x * scale) * inv_s;
        aligned_dst.min_y = std::round(dst_rect.min_y * scale) * inv_s;
        aligned_dst.max_x = std::round(dst_rect.max_x * scale) * inv_s;
        aligned_dst.max_y = std::round(dst_rect.max_y * scale) * inv_s;
    }

    if (ctx.has_cached_mask(atlas_key)) {
        ctx.draw_alpha_mask(atlas_key, aligned_dst, px_w, px_h, nullptr, tint);
        return;
    }

    auto base_mask = rasterize_base_r8(base_key, svg_xml, px_w, px_h);
    if (angle_bucket == 0) {
        ctx.draw_alpha_mask(atlas_key, aligned_dst, px_w, px_h, base_mask->data(), tint);
    } else {
        std::vector<uint8_t> rotated(static_cast<size_t>(px_w) * px_h, 0);
        float quant_rad = (static_cast<float>(angle_bucket) / 120.0f) * kTwoPi;
        rotate_r8_bilinear(base_mask->data(), px_w, px_h, quant_rad, rotated.data());
        ctx.draw_alpha_mask(atlas_key, aligned_dst, px_w, px_h, rotated.data(), tint);
    }
}

void SvgEngine::draw_svg_xml_color(PaintContext& ctx,
                                   std::string_view svg_xml,
                                   Rect dst_rect,
                                   float opacity) {
    const float alpha = std::clamp(opacity, 0.0f, 1.0f);
    if (svg_xml.empty() || alpha <= 0.001f || dst_rect.width() <= 0.0f || dst_rect.height() <= 0.0f) {
        return;
    }

    const float scale = std::max(1.0f, ctx.render_scale());
    const float raw_w = std::max(1.0f, dst_rect.width() * scale);
    const float raw_h = std::max(1.0f, dst_rect.height() * scale);
    const float max_side = std::max(raw_w, raw_h);
    const float down = (max_side > 1024.0f) ? (1024.0f / max_side) : 1.0f;
    const uint32_t px_w = std::clamp(static_cast<uint32_t>(std::max(1L, std::lround(raw_w * down))), 1U, 1024U);
    const uint32_t px_h = std::clamp(static_cast<uint32_t>(std::max(1L, std::lround(raw_h * down))), 1U, 1024U);

    const uint64_t xml_hash = fnv1a_hash(svg_xml, 0x9e3779b97f4a7c15ULL);
    const uint64_t base_key = combine_hash(combine_hash(xml_hash, px_w), px_h);
    const uint64_t color_key = combine_hash(base_key, 0x535647434F4C4F52ULL); // "SVGCOLOR"

    Rect aligned_dst = dst_rect;
    if (ctx.pixel_snapping()) {
        const float inv_s = 1.0f / scale;
        aligned_dst.min_x = std::round(dst_rect.min_x * scale) * inv_s;
        aligned_dst.min_y = std::round(dst_rect.min_y * scale) * inv_s;
        aligned_dst.max_x = std::round(dst_rect.max_x * scale) * inv_s;
        aligned_dst.max_y = std::round(dst_rect.max_y * scale) * inv_s;
    }

    if (px_w > 256U || px_h > 256U) {
        auto rgba = rasterize_base_rgba8(base_key, svg_xml, px_w, px_h);
        if (rgba && !rgba->empty()) {
            ctx.draw_direct_image(color_key, aligned_dst, px_w, px_h, rgba->data(), 0.0f,
                                  Color{1.0f, 1.0f, 1.0f, alpha});
        }
        return;
    }

    if (ctx.has_cached_image(color_key)) {
        ctx.draw_image(color_key, aligned_dst, px_w, px_h, nullptr, 0.0f, Color{1.0f, 1.0f, 1.0f, alpha});
        return;
    }

    auto rgba = rasterize_base_rgba8(base_key, svg_xml, px_w, px_h);
    if (rgba && !rgba->empty()) {
        ctx.draw_image(color_key, aligned_dst, px_w, px_h, rgba->data(), 0.0f, Color{1.0f, 1.0f, 1.0f, alpha});
    }
}

void SvgEngine::draw_svg_file(PaintContext& ctx,
                              const std::string& file_path,
                              Rect dst_rect,
                              Color tint,
                              float rotation_rad) {
    if (file_path.empty()) return;
    std::string xml = load_svg_file_cached(file_path);
    if (!xml.empty()) {
        draw_svg_xml(ctx, xml, dst_rect, tint, rotation_rad);
    }
}

void SvgEngine::draw_svg_file_color(PaintContext& ctx,
                                    const std::string& file_path,
                                    Rect dst_rect,
                                    float opacity) {
    if (file_path.empty()) return;
    std::string xml = load_svg_file_cached(file_path);
    if (!xml.empty()) {
        draw_svg_xml_color(ctx, xml, dst_rect, opacity);
    }
}

void SvgEngine::draw_svg_path(PaintContext& ctx,
                              std::string_view path_d,
                              float viewbox_w,
                              float viewbox_h,
                              Rect dst_rect,
                              Color tint,
                              float stroke_width,
                              bool fill,
                              float rotation_rad) {
    if (path_d.empty()) return;
    for (char ch : path_d) {
        if (ch == '"' || ch == '\'' || ch == '<' || ch == '>' || ch == '&' || ch == '\0') {
            return;
        }
    }

    // 细描边低于 1 个设备像素时 NanoSVG 覆盖率严重偏低 (断线/忽粗忽细)，抬到最小 1px
    if (!fill && stroke_width > 0.0f && viewbox_w > 0.0f) {
        const float device_px_per_unit = std::min(dst_rect.width(), dst_rect.height()) *
            std::max(1.0f, ctx.render_scale()) / viewbox_w;
        if (device_px_per_unit > 0.0f && stroke_width * device_px_per_unit < 1.0f) {
            stroke_width = 1.0f / device_px_per_unit;
        }
    }

    char header[160];
    std::snprintf(header, sizeof(header),
                  "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 %.2f %.2f\" width=\"%.2f\" height=\"%.2f\"><path d=\"",
                  viewbox_w, viewbox_h, viewbox_w, viewbox_h);

    std::string xml;
    xml.reserve(path_d.size() + 256);
    xml.append(header);
    xml.append(path_d);
    if (stroke_width > 0.0f) {
        char tail[128];
        std::snprintf(tail, sizeof(tail),
                      "\" fill=\"%s\" stroke=\"#ffffff\" stroke-width=\"%.2f\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/></svg>",
                      fill ? "#ffffff" : "none", stroke_width);
        xml.append(tail);
    } else {
        xml.append("\" fill=\"#ffffff\"/></svg>");
    }

    draw_svg_xml(ctx, xml, dst_rect, tint, rotation_rad);
}

} // namespace ktui
