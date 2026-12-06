#include <ktui/widgets/text_block/text_block_style.hpp>
#include <ktui/presentation/text_measure.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace ktui {

namespace {

[[nodiscard]] bool is_tb_cjk_lead(std::string_view sv, size_t pos, size_t next) noexcept {
    if (next <= pos + 2 || pos >= sv.size()) return false;
    const uint8_t b0 = static_cast<uint8_t>(sv[pos]);
    const uint8_t b1 = static_cast<uint8_t>(sv[pos + 1]);
    const uint8_t b2 = static_cast<uint8_t>(sv[pos + 2]);
    const uint32_t cp = ((b0 & 0x0Fu) << 12u) | ((b1 & 0x3Fu) << 6u) | (b2 & 0x3Fu);
    return (cp >= 0x2E80u && cp <= 0x9FFFu) || (cp >= 0xF900u && cp <= 0xFAFFu) ||
           (cp >= 0xFF00u && cp <= 0xFFEFu);
}

[[nodiscard]] std::string elide_line_to_width(const std::string& s, float max_w,
                                                float font_size, FontWeight weight,
                                                bool italic, const std::string& family,
                                                bool tabular_nums) {
    if (s.empty() || max_w <= 0.0f || max_w >= BoxConstraints::kInfinity) return s;
    const float ellipsis_w = TextMeasure::measure_width(
        "...", font_size, weight, italic, family, tabular_nums);
    const float avail_w = std::max(0.0f, max_w - ellipsis_w);
    const auto stops = kernetile::text::grapheme_boundaries(s);
    size_t pos = 0;
    size_t best_end = 0;
    while (pos < s.size()) {
        auto it = std::upper_bound(stops.begin(), stops.end(), pos);
        size_t next = (it != stops.end()) ? *it : s.size();
        const float w = TextMeasure::measure_width(
            std::string_view(s).substr(0, next), font_size, weight, italic, family, tabular_nums);
        if (w > avail_w) break;
        best_end = next;
        pos = next;
    }
    return s.substr(0, best_end) + "...";
}

} // namespace

TextBlockLayoutResult FluentTextBlockStyle::layout(
    const TextBlockData& data,
    const BoxConstraints& constraints,
    const Theme& /*theme*/) const {
    TextBlockLayoutResult res;
    const FontWeight eff_w = data.effective_weight();
    const float pad_w = data.padding.horizontal();
    const float pad_h = data.padding.vertical();
    const float avail_w = (constraints.max_width < BoxConstraints::kInfinity)
        ? std::max(0.0f, constraints.max_width - pad_w)
        : BoxConstraints::kInfinity;

    const float metric_h = TextMeasure::measure(
        "Ag", data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums).y;
    if (data.line_height > 0.0f) {
        // <= 4.0 视为行高倍率（如 1.5f），> 4.0 视为显式逻辑像素高度（如 24.0f），双语义兼容
        res.resolved_line_height = (data.line_height <= 4.0f)
            ? std::round(std::max(metric_h, data.font_size * data.line_height))
            : data.line_height;
    } else {
        res.resolved_line_height = std::round(std::max(metric_h, data.font_size * 1.38f));
    }

    if (data.text.empty()) {
        res.lines.push_back(TextBlockVisualLine{0, 0, "", 0.0f, false});
        res.size = constraints.constrain(Vec2{pad_w, res.resolved_line_height + pad_h});
        return res;
    }

    const bool soft_wrap = (data.overflow == TextOverflow::Wrap && avail_w < BoxConstraints::kInfinity);
    float max_line_w = 0.0f;

    auto push_line = [&](size_t s, size_t e, std::string txt) {
        float w = txt.empty()
            ? 0.0f
            : TextMeasure::measure_width(txt, data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums);
        max_line_w = std::max(max_line_w, w);
        res.lines.push_back(TextBlockVisualLine{s, e, std::move(txt), w, false});
    };

    size_t pos = 0;
    while (pos <= data.text.size()) {
        size_t nl = data.text.find_first_of("\r\n", pos);
        size_t p_end = (nl == std::string::npos) ? data.text.size() : nl;

        if (!soft_wrap || p_end == pos) {
            push_line(pos, p_end, data.text.substr(pos, p_end - pos));
        } else {
            const float whole_w = TextMeasure::measure_width(
                std::string_view(data.text).substr(pos, p_end - pos),
                data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums);
            if (whole_w <= avail_w + 0.25f) {
                push_line(pos, p_end, data.text.substr(pos, p_end - pos));
            } else {
                const std::string_view para(data.text.data() + pos, p_end - pos);
                const auto stops = kernetile::text::grapheme_boundaries(para);
                size_t line_local_start = 0;
                size_t last_break_end = 0;
                size_t g_pos = 0;
                while (g_pos < para.size()) {
                    auto it = std::upper_bound(stops.begin(), stops.end(), g_pos);
                    size_t next = (it != stops.end()) ? *it : para.size();
                    const std::string_view candidate = para.substr(line_local_start, next - line_local_start);
                    const float w = TextMeasure::measure_width(
                        candidate, data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums);

                    if (g_pos > line_local_start && w > avail_w) {
                        size_t split = (last_break_end > line_local_start) ? last_break_end : g_pos;
                        std::string seg(para.substr(line_local_start, split - line_local_start));
                        while (!seg.empty() && (seg.back() == ' ' || seg.back() == '\t')) {
                            seg.pop_back();
                        }
                        push_line(pos + line_local_start, pos + split, std::move(seg));
                        line_local_start = split;
                        while (line_local_start < para.size() &&
                               (para[line_local_start] == ' ' || para[line_local_start] == '\t')) {
                            ++line_local_start;
                        }
                        g_pos = std::max(g_pos, line_local_start);
                        last_break_end = line_local_start;
                        continue;
                    }

                    const bool is_space = (next == g_pos + 1) && (para[g_pos] == ' ' || para[g_pos] == '\t');
                    if (is_space || is_tb_cjk_lead(para, g_pos, next)) {
                        last_break_end = next;
                    }
                    g_pos = next;
                }
                if (line_local_start < para.size()) {
                    push_line(pos + line_local_start, pos + para.size(), std::string(para.substr(line_local_start)));
                }
            }
        }

        if (nl == std::string::npos) break;
        pos = nl + 1;
        if (data.text[nl] == '\r' && pos < data.text.size() && data.text[pos] == '\n') {
            ++pos;
        }
        if (pos == data.text.size()) break;
    }

    if (res.lines.empty()) {
        res.lines.push_back(TextBlockVisualLine{0, 0, "", 0.0f, false});
    }

    if (data.max_lines > 0 && res.lines.size() > data.max_lines) {
        res.lines.resize(data.max_lines);
        TextBlockVisualLine& last = res.lines.back();
        last.text = elide_line_to_width(last.text, avail_w, data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums);
        last.width = TextMeasure::measure_width(last.text, data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums);
        last.elided = true;
    }

    const float avail_h = (constraints.max_height < BoxConstraints::kInfinity)
        ? std::max(0.0f, constraints.max_height - pad_h)
        : BoxConstraints::kInfinity;
    if (avail_h < BoxConstraints::kInfinity && res.lines.size() > 1 && res.resolved_line_height > 0.0f) {
        const size_t fit_lines = static_cast<size_t>(std::floor((avail_h + 1.0f) / res.resolved_line_height));
        if (fit_lines >= 1 && fit_lines < res.lines.size()) {
            res.lines.resize(fit_lines);
            TextBlockVisualLine& last = res.lines.back();
            last.text = elide_line_to_width(last.text, avail_w, data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums);
            last.width = TextMeasure::measure_width(last.text, data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums);
            last.elided = true;
        }
    }

    float desired_w = max_line_w;
    if (soft_wrap && res.lines.size() > 1) {
        desired_w = avail_w;
    }
    const float desired_h = res.resolved_line_height * static_cast<float>(res.lines.size());
    res.size = constraints.constrain(Vec2{desired_w + pad_w, desired_h + pad_h});

    const float final_inner_w = std::max(0.0f, res.size.x - pad_w);
    if (data.overflow == TextOverflow::Ellipsis && res.lines.size() == 1 && !res.lines[0].elided &&
        res.lines[0].width > final_inner_w + 0.5f) {
        res.lines[0].text = elide_line_to_width(
            res.lines[0].text, final_inner_w, data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums);
        res.lines[0].width = TextMeasure::measure_width(
            res.lines[0].text, data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums);
        res.lines[0].elided = true;
    }

    return res;
}

float FluentTextBlockStyle::line_start_x(
    Vec2 size,
    const TextBlockData& data,
    float line_width) const noexcept {
    const float inner_w = std::max(0.0f, size.x - data.padding.horizontal());
    switch (data.text_alignment) {
        case TextAlignment::Center:
            return data.padding.left + std::max(0.0f, (inner_w - line_width) * 0.5f);
        case TextAlignment::Right:
            return data.padding.left + std::max(0.0f, inner_w - line_width);
        case TextAlignment::Left:
        default:
            return data.padding.left;
    }
}

void FluentTextBlockStyle::paint(PaintContext& ctx,
                                 Vec2 size,
                                 const TextBlockData& data,
                                 const TextBlockSelectionState& sel,
                                 const std::vector<TextBlockVisualLine>& lines,
                                 float resolved_line_height,
                                 const Theme& theme) {
    const ResolvedTextBlockStyle st = TextBlockStyleResolver::resolve(
        theme, data.role, data.color, data.selection_highlight_color);
    if (data.text.empty() || st.text_color.a <= 0.001f) return;

    Rect b = Rect::from_xywh(0.0f, 0.0f, size.x, size.y);
    if (ctx.has_clip() && size.x > 0.0f && size.y > 0.0f &&
        !ctx.is_rect_visible(b, 4.0f)) {
        return;
    }

    const FontWeight eff_w = data.effective_weight();
    const bool draw_sel = data.selection_enabled && sel.has_selection;
    const size_t ss = draw_sel ? sel.sel_start : 0;
    const size_t se = draw_sel ? sel.sel_end : 0;

    ctx.push_clip(b, 0.0f);
    float y = data.padding.top;
    for (size_t i = 0; i < lines.size(); ++i) {
        const TextBlockVisualLine& line = lines[i];
        const float sx = std::round(line_start_x(size, data, line.width));
        const float ry = std::round(y);

        if (draw_sel) {
            const bool overlaps = (ss < line.end && se > line.start) ||
                                  (se > line.end && ss <= line.end && (i + 1 < lines.size()));
            if (overlaps) {
                const std::string_view raw = std::string_view(data.text).substr(
                    line.start, (line.end >= line.start && line.end <= data.text.size()) ? (line.end - line.start) : 0);
                const size_t local_s = (ss > line.start) ? std::min(ss - line.start, raw.size()) : 0;
                const size_t local_e = (se > line.start) ? std::min(se - line.start, raw.size()) : 0;
                const float hx1 = sx + TextMeasure::cursor_x(
                    raw, data.font_size, local_s, eff_w, data.italic, data.font_family, data.tabular_nums);
                float hx2 = sx + TextMeasure::cursor_x(
                    raw, data.font_size, local_e, eff_w, data.italic, data.font_family, data.tabular_nums);
                if (se > line.end && (i + 1 < lines.size())) {
                    hx2 += 6.0f;
                }
                const float hw = std::max(0.0f, hx2 - hx1);
                if (hw > 0.5f) {
                    ctx.draw_rect(Rect::from_xywh(hx1, ry, hw, resolved_line_height),
                                  st.selection_bg, 2.0f, 0.0f);
                }
            }
        }

        if (!line.text.empty()) {
            const float text_h = TextMeasure::measure(
                line.text, data.font_size, eff_w, data.italic, data.font_family, data.tabular_nums).y;
            const float ty = std::round(ry + std::max(0.0f, (resolved_line_height - text_h) * 0.5f));
            ctx.draw_text(line.text, PointF{sx, ty}, data.font_size, st.text_color,
                          eff_w, data.italic, data.font_family, data.tabular_nums);
            if (data.underline) {
                const float uy = std::round(ty + text_h - 1.5f);
                ctx.draw_rect(Rect::from_xywh(sx, uy, line.width, 1.0f), st.text_color, 0.0f, 0.0f);
            }
            if (data.strikethrough) {
                const float sy = std::round(ty + text_h * 0.52f);
                ctx.draw_rect(Rect::from_xywh(sx, sy, line.width, 1.0f), st.text_color, 0.0f, 0.0f);
            }
        }

        y += resolved_line_height;
    }
    ctx.pop_clip();
}

} // namespace ktui
