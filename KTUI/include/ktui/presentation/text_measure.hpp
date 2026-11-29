#pragma once

#include <ktui/pal/font_resolver.hpp>
#include <ktui/pal/platform_types.hpp>
#include <kernetile/text/font_engine.hpp>
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#if defined(_MSC_VER)
#define KTUI_TM_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define KTUI_TM_NOINLINE __attribute__((noinline))
#else
#define KTUI_TM_NOINLINE
#endif

namespace ktui {

class TextMeasure {
public:
    KTUI_TM_NOINLINE static Vec2 measure(std::string_view text, float font_size,
                        FontWeight weight = FontWeight::Regular, bool italic = false,
                        std::string_view font_family = "", bool tabular_nums = false) {
        const auto layout = kernetile::text::layout_text(
            text, font_size, static_cast<uint16_t>(weight), italic, font_family, tabular_nums);
        return {layout->total_width, layout->total_height};
    }

    KTUI_TM_NOINLINE static float measure_width(std::string_view text, float font_size,
                               FontWeight weight = FontWeight::Regular, bool italic = false,
                               std::string_view font_family = "", bool tabular_nums = false) {
        return measure(text, font_size, weight, italic, font_family, tabular_nums).x;
    }

    KTUI_TM_NOINLINE static float cursor_x(std::string_view text, float font_size, size_t byte,
                                           FontWeight weight = FontWeight::Regular, bool italic = false,
                                           std::string_view font_family = "", bool tabular_nums = false) {
        const auto layout = kernetile::text::layout_text(
            text, font_size, static_cast<uint16_t>(weight), italic, font_family, tabular_nums);
        const auto it = std::upper_bound(layout->carets.begin(), layout->carets.end(), byte,
            [](size_t offset, const kernetile::text::CaretStop& stop) { return offset < stop.byte; });
        return it == layout->carets.begin() ? 0.0f : std::prev(it)->x;
    }

    KTUI_TM_NOINLINE static size_t hit_test_cursor(std::string_view text, float font_size, float x,
                                                   FontWeight weight = FontWeight::Regular, bool italic = false,
                                                   std::string_view font_family = "", bool tabular_nums = false) {
        const auto layout = kernetile::text::layout_text(
            text, font_size, static_cast<uint16_t>(weight), italic, font_family, tabular_nums);
        const auto it = std::min_element(layout->carets.begin(), layout->carets.end(), [x](auto a, auto b) {
            return std::abs(a.x - x) < std::abs(b.x - x);
        });
        return it == layout->carets.end() ? 0 : it->byte;
    }

    KTUI_TM_NOINLINE static std::vector<std::string> wrap_lines(
        std::string_view text, float font_size, float max_width,
        FontWeight weight = FontWeight::Regular, bool italic = false,
        std::string_view font_family = "", bool tabular_nums = false)
    {
        std::vector<std::string> lines;
        if (text.empty()) return lines;
        if (!(max_width > 0.0f) || !std::isfinite(max_width)) {
            lines.emplace_back(text);
            return lines;
        }
        // 按段落单次调用 layout_text() 获取全部 carets x 坐标，线性折行，
        // 彻底避免对每个字素前缀重复调用 measure_width() 污染全局布局缓存
        size_t para_start = 0;
        while (para_start <= text.size()) {
            const size_t nl = text.find_first_of("\r\n", para_start);
            const size_t para_end = (nl == std::string_view::npos) ? text.size() : nl;
            const std::string_view para = text.substr(para_start, para_end - para_start);
            if (para.empty()) {
                if (nl != std::string_view::npos) {
                    lines.emplace_back();
                }
            } else {
                const auto layout = kernetile::text::layout_text(
                    para, font_size, static_cast<uint16_t>(weight), italic, font_family, tabular_nums);
                if (layout->total_width <= max_width || layout->carets.size() <= 1) {
                    lines.emplace_back(para);
                } else {
                    size_t line_start = 0;
                    float line_origin_x = 0.0f;
                    size_t prev_byte = 0;
                    float prev_x = 0.0f;
                    for (const auto& stop : layout->carets) {
                        if (stop.byte <= line_start) {
                            prev_byte = stop.byte;
                            prev_x = stop.x;
                            continue;
                        }
                        if (stop.x - line_origin_x > max_width && prev_byte > line_start) {
                            lines.emplace_back(para.substr(line_start, prev_byte - line_start));
                            line_start = prev_byte;
                            line_origin_x = prev_x;
                        }
                        prev_byte = stop.byte;
                        prev_x = stop.x;
                    }
                    if (line_start < para.size()) {
                        lines.emplace_back(para.substr(line_start));
                    }
                }
            }
            if (nl == std::string_view::npos) break;
            para_start = nl + 1;
            if (text[nl] == '\r' && para_start < text.size() && text[para_start] == '\n') {
                ++para_start;
            }
            if (para_start == text.size()) break;
        }
        return lines;
    }
};

} // namespace ktui
