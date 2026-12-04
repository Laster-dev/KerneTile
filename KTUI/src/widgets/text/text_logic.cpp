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
        const bool soft_wrap = (m_overflow == TextOverflow::Wrap && max_w < BoxConstraints::kInfinity);
        float max_line_w = 0.0f;
        if (soft_wrap) {
            // 使用 UAX #14 英文按词折行 + 中文避头尾标点（Kinsoku）线性断行算法
            m_wrapped_lines = TextMeasure::wrap_lines(
                m_text, m_font_size, max_w, m_font_weight, false, m_font_family, m_tabular_nums);
            for (const auto& line : m_wrapped_lines) {
                if (!line.empty()) {
                    max_line_w = std::max(max_line_w, TextMeasure::measure_width(
                        line, m_font_size, m_font_weight, false, m_font_family, m_tabular_nums));
                }
            }
        } else {
            size_t start = 0;
            while (start <= m_text.size()) {
                size_t nl = m_text.find_first_of("\r\n", start);
                size_t end = (nl == std::string::npos) ? m_text.size() : nl;
                std::string line = m_text.substr(start, end - start);
                if (!line.empty()) {
                    max_line_w = std::max(max_line_w, TextMeasure::measure_width(
                        line, m_font_size, m_font_weight, false, m_font_family, m_tabular_nums));
                }
                m_wrapped_lines.emplace_back(std::move(line));
                if (nl == std::string::npos) break;
                start = nl + 1;
                if (m_text[nl] == '\r' && start < m_text.size() && m_text[start] == '\n') {
                    ++start;
                }
                if (start == m_text.size()) break;
            }
        }
        if (m_max_lines > 0 && m_wrapped_lines.size() > m_max_lines) {
            m_wrapped_lines.resize(m_max_lines);
            std::string& last = m_wrapped_lines.back();
            if (max_w < BoxConstraints::kInfinity && !last.empty()) {
                const float ellipsis_w = TextMeasure::measure_width("...", m_font_size, m_font_weight, false, m_font_family, m_tabular_nums);
                const float avail_w = std::max(0.0f, max_w - ellipsis_w);
                const auto stops = kernetile::text::grapheme_boundaries(last);
                size_t pos = 0;
                size_t best_end = 0;
                while (pos < last.size()) {
                    size_t next = *std::upper_bound(stops.begin(), stops.end(), pos);
                    float w = TextMeasure::measure_width(std::string_view(last).substr(0, next), m_font_size, m_font_weight, false, m_font_family, m_tabular_nums);
                    if (w > avail_w) break;
                    best_end = next;
                    pos = next;
                }
                last = last.substr(0, best_end) + "...";
            } else {
                last += "...";
            }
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
