#include <ktui/widgets/text/text_style.hpp>
#include <ktui/presentation/text_measure.hpp>

#include <algorithm>
#include <string_view>

namespace ktui {

ResolvedTextStyle TextStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedTextStyle style;
    style.background = theme.colors.background;
    style.surface = theme.colors.surface;
    style.border = theme.colors.border;
    style.text_primary = theme.colors.text_primary;
    style.text_secondary = theme.colors.text_secondary;
    style.accent = theme.colors.primary;
    style.hover_overlay = theme.colors.hover_overlay;
    style.active_overlay = theme.colors.active_overlay;
    style.focus_ring = theme.colors.focus_ring;
    style.corner_radius = theme.radii.md;
    style.font_size = theme.typography.base;
    style.padding = EdgeInsets(theme.spacing.xs, theme.spacing.md);
    return style;
}

Vec2 FluentTextStyle::layout(const TextData& data,
                             const BoxConstraints& constraints,
                             const Theme& /*theme*/) {
    m_wrapped_lines.clear();
    m_elided_text.clear();

    Vec2 measured = TextMeasure::measure(data.text, data.font_size, data.font_weight, false, data.font_family, data.tabular_nums);
    float max_w = constraints.max_width;
    const bool has_newline = !data.text.empty() && (data.text.find('\n') != std::string::npos || data.text.find('\r') != std::string::npos);
    const bool needs_wrap = !data.text.empty() && (has_newline || (data.overflow == TextOverflow::Wrap && max_w < BoxConstraints::kInfinity && measured.x > max_w));

    if (needs_wrap) {
        const bool soft_wrap = (data.overflow == TextOverflow::Wrap && max_w < BoxConstraints::kInfinity);
        float max_line_w = 0.0f;
        if (soft_wrap) {
            // 使用 UAX #14 英文按词折行 + 中文避头尾标点（Kinsoku）线性断行算法
            m_wrapped_lines = TextMeasure::wrap_lines(
                data.text, data.font_size, max_w, data.font_weight, false, data.font_family, data.tabular_nums);
            for (const auto& line : m_wrapped_lines) {
                if (!line.empty()) {
                    max_line_w = std::max(max_line_w, TextMeasure::measure_width(
                        line, data.font_size, data.font_weight, false, data.font_family, data.tabular_nums));
                }
            }
        } else {
            size_t start = 0;
            while (start <= data.text.size()) {
                size_t nl = data.text.find_first_of("\r\n", start);
                size_t end = (nl == std::string::npos) ? data.text.size() : nl;
                std::string line = data.text.substr(start, end - start);
                if (!line.empty()) {
                    max_line_w = std::max(max_line_w, TextMeasure::measure_width(
                        line, data.font_size, data.font_weight, false, data.font_family, data.tabular_nums));
                }
                m_wrapped_lines.emplace_back(std::move(line));
                if (nl == std::string::npos) break;
                start = nl + 1;
                if (data.text[nl] == '\r' && start < data.text.size() && data.text[start] == '\n') {
                    ++start;
                }
                if (start == data.text.size()) break;
            }
        }
        if (data.max_lines > 0 && m_wrapped_lines.size() > data.max_lines) {
            m_wrapped_lines.resize(data.max_lines);
            std::string& last = m_wrapped_lines.back();
            if (max_w < BoxConstraints::kInfinity && !last.empty()) {
                const float ellipsis_w = TextMeasure::measure_width("...", data.font_size, data.font_weight, false, data.font_family, data.tabular_nums);
                const float avail_w = std::max(0.0f, max_w - ellipsis_w);
                const auto stops = kernetile::text::grapheme_boundaries(last);
                size_t pos = 0;
                size_t best_end = 0;
                while (pos < last.size()) {
                    size_t next = *std::upper_bound(stops.begin(), stops.end(), pos);
                    float w = TextMeasure::measure_width(std::string_view(last).substr(0, next), data.font_size, data.font_weight, false, data.font_family, data.tabular_nums);
                    if (w > avail_w) break;
                    best_end = next;
                    pos = next;
                }
                last = last.substr(0, best_end) + "...";
            } else {
                last += "...";
            }
        }
        float line_h = TextMeasure::measure({}, data.font_size, data.font_weight, false, data.font_family, data.tabular_nums).y;
        m_cached_line_height = line_h;
        float target_w = soft_wrap ? std::min(max_w, std::max(max_line_w, measured.x)) : max_line_w;
        if (soft_wrap && m_wrapped_lines.size() > 1 && !has_newline) {
            target_w = max_w;
        }
        return constraints.constrain(Vec2{target_w, line_h * static_cast<float>(std::max<size_t>(1, m_wrapped_lines.size()))});
    }

    Vec2 sz = constraints.constrain(measured);
    if (data.overflow == TextOverflow::Ellipsis && measured.x > sz.x + 0.5f && !data.text.empty()) {
        const auto stops = kernetile::text::grapheme_boundaries(data.text);
        const auto next_stop = [&stops](size_t pos) { return *std::upper_bound(stops.begin(), stops.end(), pos); };
        float ellipsis_w = TextMeasure::measure_width("...", data.font_size, data.font_weight, false, data.font_family, data.tabular_nums);
        float avail_w = std::max(0.0f, sz.x - ellipsis_w);
        size_t pos = 0;
        size_t best_end = 0;
        while (pos < data.text.size()) {
            size_t next = next_stop(pos);
            float w = TextMeasure::measure_width(std::string_view(data.text).substr(0, next), data.font_size, data.font_weight, false, data.font_family, data.tabular_nums);
            if (w > avail_w) break;
            best_end = next;
            pos = next;
        }
        m_elided_text = data.text.substr(0, best_end) + "...";
    }
    return sz;
}

void FluentTextStyle::paint(PaintContext& context,
                            Vec2 size,
                            const TextData& data,
                            const Theme& theme) {
    // alpha < 0 表示自动跟随当前深浅色主题的语义角色色板，彻底消除浅色模式下白字问题
    Color draw_col = data.color;
    if (draw_col.a < 0.0f) {
        const auto& colors = theme.colors;
        switch (data.role) {
            case TextRole::Secondary:
            case TextRole::Subtitle:
                draw_col = colors.text_secondary;
                break;
            case TextRole::Muted:
            case TextRole::Caption:
                draw_col = colors.text_muted;
                break;
            case TextRole::Accent:
                draw_col = colors.primary;
                break;
            case TextRole::Primary:
            case TextRole::Title:
            default:
                draw_col = colors.text_primary;
                break;
        }
    }
    if (data.text.empty() || draw_col.a <= 0.001f) return;
    Rect b = Rect::from_xywh(0.0f, 0.0f, size.x, size.y);
    if (context.has_clip() && size.x > 0.0f && size.y > 0.0f &&
        !context.is_rect_visible(b, 4.0f)) {
        return;
    }

    // 强制硬件视口裁剪，底部预留 2px 字形下伸部（descender）容差，防止分数 DPI 取整裁切 g/j/p/q/y 底部
    Rect clip_b = Rect::from_xywh(0.0f, 0.0f, size.x, size.y + 2.0f);
    context.push_clip(clip_b, 0.0f);
    if (!m_wrapped_lines.empty()) {
        float line_h = (m_cached_line_height > 0.0f)
            ? m_cached_line_height
            : TextMeasure::measure("A", data.font_size, data.font_weight, false, data.font_family, data.tabular_nums).y;
        float y = 0.0f;
        for (const auto& line : m_wrapped_lines) {
            if (!line.empty()) {
                context.draw_text(line, PointF{0.0f, y}, data.font_size, draw_col, data.font_weight, false, data.font_family, data.tabular_nums);
            }
            y += line_h;
        }
    } else {
        const std::string& to_draw = m_elided_text.empty() ? data.text : m_elided_text;
        context.draw_text(to_draw, PointF{0.0f, 0.0f}, data.font_size, draw_col, data.font_weight, false, data.font_family, data.tabular_nums);
    }
    context.pop_clip();
}

} // namespace ktui
