#include <ktui/widgets/text/text_logic.hpp>

namespace ktui {

InputMessageResult RenderText::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack: return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderText::perform_layout() {
    m_wrapped_lines.clear();
    m_elided_text.clear();

    Vec2 measured = TextMeasure::measure(m_text, m_font_size, m_font_weight, false, m_font_family, m_tabular_nums);
    float max_w = m_constraints.max_width;
    const bool has_newline = !m_text.empty() && (m_text.find('\n') != std::string::npos || m_text.find('\r') != std::string::npos);
    const bool needs_wrap = !m_text.empty() && (has_newline || (m_overflow == TextOverflow::Wrap && max_w < BoxConstraints::kInfinity && measured.x > max_w));

    if (needs_wrap) {
        const auto stops = kernetile::text::grapheme_boundaries(m_text);
        const auto next_stop = [&stops](size_t pos) { return *std::upper_bound(stops.begin(), stops.end(), pos); };
        const bool soft_wrap = (m_overflow == TextOverflow::Wrap && max_w < BoxConstraints::kInfinity);
        // UTF-8 码点安全自动换行与显式换行拆分
        size_t line_start = 0;
        size_t pos = 0;
        float max_line_w = 0.0f;
        while (pos < m_text.size()) {
            size_t next = next_stop(pos);
            if (m_text[pos] == '\n' || m_text[pos] == '\r') {
                std::string line = m_text.substr(line_start, pos - line_start);
                if (!soft_wrap) {
                    max_line_w = std::max(max_line_w, TextMeasure::measure_width(line, m_font_size, m_font_weight, false, m_font_family, m_tabular_nums));
                }
                m_wrapped_lines.emplace_back(std::move(line));
                line_start = next;
                pos = next;
                continue;
            }
            if (soft_wrap) {
                float w = TextMeasure::measure_width(std::string_view(m_text).substr(line_start, next - line_start), m_font_size, m_font_weight, false, m_font_family, m_tabular_nums);
                if (w > max_w && pos > line_start) {
                    m_wrapped_lines.emplace_back(m_text.substr(line_start, pos - line_start));
                    line_start = pos;
                    continue;
                }
                max_line_w = std::max(max_line_w, w);
            }
            pos = next;
        }
        if (line_start < m_text.size()) {
            std::string tail = m_text.substr(line_start);
            if (!soft_wrap) {
                max_line_w = std::max(max_line_w, TextMeasure::measure_width(tail, m_font_size, m_font_weight, false, m_font_family, m_tabular_nums));
            }
            m_wrapped_lines.emplace_back(std::move(tail));
        }
        float line_h = TextMeasure::measure({}, m_font_size, m_font_weight, false, m_font_family, m_tabular_nums).y;
        m_cached_line_height = line_h;
        float target_w = soft_wrap ? std::min(max_w, std::max(max_line_w, measured.x)) : max_line_w;
        if (soft_wrap && m_wrapped_lines.size() > 1 && !has_newline) {
            target_w = max_w;
        }
        m_size = m_constraints.constrain(Vec2{target_w, line_h * static_cast<float>(std::max<size_t>(1, m_wrapped_lines.size()))});
    } else {
        m_size = m_constraints.constrain(measured);
        if (m_overflow == TextOverflow::Ellipsis && measured.x > m_size.x + 0.5f && !m_text.empty()) {
            const auto stops = kernetile::text::grapheme_boundaries(m_text);
            const auto next_stop = [&stops](size_t pos) { return *std::upper_bound(stops.begin(), stops.end(), pos); };
            float ellipsis_w = TextMeasure::measure_width("...", m_font_size, m_font_weight, false, m_font_family, m_tabular_nums);
            float avail_w = std::max(0.0f, m_size.x - ellipsis_w);
            size_t pos = 0;
            size_t best_end = 0;
            while (pos < m_text.size()) {
                size_t next = next_stop(pos);
                float w = TextMeasure::measure_width(std::string_view(m_text).substr(0, next), m_font_size, m_font_weight, false, m_font_family, m_tabular_nums);
                if (w > avail_w) break;
                best_end = next;
                pos = next;
            }
            m_elided_text = m_text.substr(0, best_end) + "...";
        }
    }
}

void RenderText::paint(PaintContext& context) {
    // alpha < 0 表示自动跟随当前深浅色主题的语义角色色板，彻底消除浅色模式下白字问题
    Color draw_col = m_color;
    if (draw_col.a < 0.0f) {
        const auto& colors = ThemeContext::current().colors;
        switch (m_role) {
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
    if (m_text.empty() || draw_col.a <= 0.001f) return;
    if (context.has_clip() && m_size.x > 0.0f && m_size.y > 0.0f &&
        !context.is_rect_visible(bounds(), 4.0f)) {
        return;
    }

    // 强制硬件视口裁剪，绝不允许文本溢出自身包围盒
    context.push_clip(bounds(), 0.0f);
    if (!m_wrapped_lines.empty()) {
        float line_h = (m_cached_line_height > 0.0f)
            ? m_cached_line_height
            : TextMeasure::measure("A", m_font_size, m_font_weight, false, m_font_family, m_tabular_nums).y;
        float y = 0.0f;
        for (const auto& line : m_wrapped_lines) {
            if (!line.empty()) {
                context.draw_text(line, PointF{0.0f, y}, m_font_size, draw_col, m_font_weight, false, m_font_family, m_tabular_nums);
            }
            y += line_h;
        }
    } else {
        const std::string& to_draw = m_elided_text.empty() ? m_text : m_elided_text;
        context.draw_text(to_draw, PointF{0.0f, 0.0f}, m_font_size, draw_col, m_font_weight, false, m_font_family, m_tabular_nums);
    }
    context.pop_clip();
}

} // namespace ktui
