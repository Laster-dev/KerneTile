#include "kernetile/text/font_engine.hpp"
#include <emscripten.h>
#include <algorithm>
#include <cstring>
#include <unordered_map>

namespace kernetile::text {
namespace {

EM_JS(size_t, segment, (const char* source, size_t length, size_t* boundaries), {
    var text = new TextDecoder().decode(HEAPU8.subarray(source, source + length));
    if (typeof Intl.Segmenter === 'function' && !Module['ktSegmenter'])
        Module['ktSegmenter'] = new Intl.Segmenter(undefined, {granularity: 'grapheme'});
    var chunks = Module['ktSegmenter']
        ? Array.from(Module['ktSegmenter'].segment(text), item => item.segment)
        : Array.from(text);
    var offset = 0;
    HEAPU32[boundaries >> 2] = 0;
    for (var i = 0; i < chunks.length; ++i) {
        offset += lengthBytesUTF8(chunks[i]);
        HEAPU32[(boundaries >> 2) + i + 1] = offset;
    }
    return chunks.length + 1;
});

EM_JS(void, measure, (const char* source, float size, int weight, int italic, int mono, int tabular_nums, float* values), {
    var canvas = Module['ktTextCanvas'];
    if (!canvas && typeof document !== 'undefined')
        canvas = Module['ktTextCanvas'] = document.createElement('canvas');
    var text = UTF8ToString(source);
    var ctx = canvas && canvas.getContext('2d', {willReadFrequently: true});
    if (ctx) {
        var fam = mono
            ? '"Cascadia Mono", "Cascadia Code", Consolas, "Courier New", ui-monospace, monospace'
            : '"Microsoft YaHei UI", "Segoe UI", system-ui, sans-serif';
        if ('fontVariantNumeric' in ctx)
            ctx.fontVariantNumeric = tabular_nums ? 'tabular-nums' : 'normal';
        ctx.font = (italic ? 'italic ' : '') + (weight > 0 ? weight : 400) + ' ' + size + 'px ' + fam;
        var metrics = ctx.measureText(text);
        HEAPF32[values >> 2] = metrics.width;
        HEAPF32[(values >> 2) + 1] = metrics.fontBoundingBoxAscent ?? size * 0.8;
        HEAPF32[(values >> 2) + 2] = metrics.fontBoundingBoxDescent ?? size * 0.2;
    } else {
        HEAPF32[values >> 2] = Array.from(text).length * size * (mono ? 0.6 : 0.55);
        HEAPF32[(values >> 2) + 1] = size * 0.8;
        HEAPF32[(values >> 2) + 2] = size * 0.2;
    }
});

EM_JS(int, raster, (const char* source, float size, float subpixel_x, int weight, int italic, int mono, int tabular_nums, int* box, uint8_t* dest, size_t capacity), {
    var canvas = Module['ktTextCanvas'];
    if (!canvas && typeof document !== 'undefined')
        canvas = Module['ktTextCanvas'] = document.createElement('canvas');
    if (!canvas || (!dest && capacity)) return 0;
    var text = UTF8ToString(source);
    var ctx = canvas.getContext('2d', {willReadFrequently: true});
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    var fam = mono
        ? '"Cascadia Mono", "Cascadia Code", Consolas, "Courier New", ui-monospace, monospace'
        : '"Microsoft YaHei UI", "Segoe UI", system-ui, sans-serif';
    var fontSpec = (italic ? 'italic ' : '') + (weight > 0 ? weight : 400) + ' ' + size + 'px ' + fam;
    if ('fontVariantNumeric' in ctx)
        ctx.fontVariantNumeric = tabular_nums ? 'tabular-nums' : 'normal';
    ctx.font = fontSpec;
    var m = ctx.measureText(text);
    var left = Math.floor(-m.actualBoundingBoxLeft);
    var top = Math.floor(-m.actualBoundingBoxAscent);
    var width = Math.ceil(m.actualBoundingBoxRight + subpixel_x) - left;
    var height = Math.ceil(m.actualBoundingBoxDescent) - top;
    if (!(width > 0 && height > 0) || width > 2048 || height > 2048) return 0;
    HEAP32[box >> 2] = width;
    HEAP32[(box >> 2) + 1] = height;
    HEAP32[(box >> 2) + 2] = left;
    HEAP32[(box >> 2) + 3] = -top;
    if (capacity < width * height) return width * height;

    // 直接在物理像素分辨率 (font_size * dpr) 下 1:1 光栅化，保留浏览器 Skia/DirectWrite 原生像素网格 Hinting，
    // 避免高倍超采样 + 盒式滤波把 1px 字体笔画糊化到相邻像素
    canvas.width = width;
    canvas.height = height;
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    if ('fontVariantNumeric' in ctx)
        ctx.fontVariantNumeric = tabular_nums ? 'tabular-nums' : 'normal';
    ctx.font = fontSpec;
    // 使用纯黑 #000 而非 #fff：Chromium/Skia 在绘制白字时会套用白底反转 Gamma 增粗表导致 Alpha 偏厚偏黑，
    // 而 #000 走正常线性覆盖率表，与 Windows DirectWrite CreateAlphaTexture 输出的字重几乎一致
    ctx.fillStyle = '#000';
    ctx.fillText(text, -left + subpixel_x, -top);

    var data = ctx.getImageData(0, 0, width, height).data;
    for (var i = 0; i < width * height; ++i) HEAPU8[dest + i] = data[i * 4 + 3];
    return width * height;
});

EM_JS(int, register_web_font, (const char* family_name, const uint8_t* ptr, size_t len), {
    if (typeof FontFace === 'undefined' || typeof document === 'undefined' || !document.fonts) return 0;
    try {
        var fam = UTF8ToString(family_name);
        var bytes = HEAPU8.slice(ptr, ptr + len);
        var face = new FontFace(fam, bytes);
        document.fonts.add(face);
        face.load();
        return 1;
    } catch (e) {
        return 0;
    }
});

class BrowserTextEngine final : public ITextEngine {
public:
    bool register_font_memory(std::string_view family_alias, std::span<const uint8_t> font_bytes) override {
        if (family_alias.empty() || font_bytes.empty()) return false;
        std::string alias(family_alias);
        return register_web_font(alias.c_str(), font_bytes.data(), font_bytes.size()) != 0;
    }
    FontMetrics get_metrics(float size, std::string_view family, uint16_t font_weight, bool italic) override {
        const int mono = (family == "monospace") ? 1 : 0;
        float values[3]{};
        measure("M", size, static_cast<int>(font_weight > 0 ? font_weight : 400), italic ? 1 : 0, mono, 0, values);
        return {size, values[1], -values[2], values[1] + values[2]};
    }

    TextLayoutResult shape_text(std::string_view text, float size, std::string_view family, uint16_t font_weight, bool italic, bool tabular_nums = false) override {
        const uint16_t w = font_weight > 0 ? font_weight : 400;
        const bool mono = (family == "monospace");
        TextLayoutResult result;
        result.metrics = get_metrics(size, family, w, italic);
        result.total_height = result.metrics.line_height;
        const auto stops = grapheme_boundaries(text);
        float tabular_digit_advance = 0.0f;
        bool has_tabular_digit_advance = false;
        auto get_tabular_digit_advance = [&]() {
            if (!has_tabular_digit_advance) {
                for (char d = '0'; d <= '9'; ++d) {
                    char buf[2]{d, '\0'};
                    float dv[3]{};
                    measure(buf, size, static_cast<int>(w), italic ? 1 : 0, mono ? 1 : 0, 1, dv);
                    tabular_digit_advance = std::max(tabular_digit_advance, dv[0]);
                }
                has_tabular_digit_advance = true;
            }
            return tabular_digit_advance;
        };
        for (size_t i = 1; i < stops.size(); ++i) {
            const auto offset = stops[i - 1];
            const std::string cluster(text.substr(offset, stops[i] - offset));
            std::string key = std::to_string(w) + (italic ? 'I' : 'N') + (mono ? 'M' : 'P') + (tabular_nums ? 'T' : 'L') + '\x1F' + cluster;
            auto [it, inserted] = m_ids.try_emplace(key, glyph_base + static_cast<uint32_t>(m_clusters.size()));
            if (inserted) m_clusters.push_back(ClusterKey{cluster, w, italic, mono, tabular_nums});
            float values[3]{};
            measure(cluster.c_str(), size, static_cast<int>(w), italic ? 1 : 0, mono ? 1 : 0, tabular_nums ? 1 : 0, values);
            result.carets.push_back({offset, result.total_width});
            GlyphPlacement glyph{};
            glyph.glyph_id = it->second;
            glyph.y = result.metrics.ascender;
            glyph.cluster = offset;
            if (tabular_nums && cluster.size() == 1 && cluster[0] >= '0' && cluster[0] <= '9') {
                const float tab_w = get_tabular_digit_advance();
                const float advance = std::max(tab_w, values[0]);
                glyph.x = result.total_width + (advance - values[0]) * 0.5f;
                glyph.advance_x = advance;
            } else {
                glyph.x = result.total_width;
                glyph.advance_x = values[0];
            }
            result.glyphs.push_back(glyph);
            result.total_width += glyph.advance_x;
        }
        result.carets.push_back({text.size(), result.total_width});
        return result;
    }

    FontRasterResult rasterize_glyph(uint32_t id, float size, bool enable_stem_darkening) override {
        return rasterize_glyph_subpixel(id, size, 0.0f, enable_stem_darkening);
    }

    FontRasterResult rasterize_glyph_subpixel(uint32_t id, float size, float subpixel_x, bool) override {
        std::string text;
        uint16_t weight = 400;
        bool italic = false;
        bool mono = false;
        bool tabular_nums = false;
        if (id >= glyph_base && id - glyph_base < m_clusters.size()) {
            text = m_clusters[id - glyph_base].text;
            weight = m_clusters[id - glyph_base].weight;
            italic = m_clusters[id - glyph_base].italic;
            mono = m_clusters[id - glyph_base].mono;
            tabular_nums = m_clusters[id - glyph_base].tabular_nums;
        } else if (id > 0 && id < 128) {
            text.push_back(static_cast<char>(id));
        }
        if (text.empty()) return {};
        int box[4]{};
        const int count = raster(text.c_str(), size, subpixel_x, static_cast<int>(weight), italic ? 1 : 0, mono ? 1 : 0, tabular_nums ? 1 : 0, box, nullptr, 0);
        if (!count) return {};
        FontRasterResult result{static_cast<uint32_t>(box[0]), static_cast<uint32_t>(box[1]),
                                box[2], box[3], std::vector<uint8_t>(count)};
        raster(text.c_str(), size, subpixel_x, static_cast<int>(weight), italic ? 1 : 0, mono ? 1 : 0, tabular_nums ? 1 : 0, box, result.r8_bitmap.data(), result.r8_bitmap.size());
        return result;
    }

private:
    struct ClusterKey { std::string text; uint16_t weight; bool italic; bool mono; bool tabular_nums; };
    static constexpr uint32_t glyph_base = 1u << 31;
    std::unordered_map<std::string, uint32_t> m_ids;
    std::vector<ClusterKey> m_clusters;
};
} // namespace

std::unique_ptr<ITextEngine> create_text_engine() { return std::make_unique<BrowserTextEngine>(); }
std::unique_ptr<ITextEngine> create_directwrite_engine() { return nullptr; }

std::vector<size_t> grapheme_boundaries(std::string_view text) {
    if (text.empty()) return {0};
    std::vector<size_t> result(text.size() + 1);
    result.resize(segment(text.data(), text.size(), result.data()));
    result.back() = text.size();
    return result;
}
} // namespace kernetile::text
