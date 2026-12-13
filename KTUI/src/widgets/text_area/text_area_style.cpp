#include <ktui/widgets/text_area/text_area_style.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/widgets/common/fluent_chrome.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedTextAreaStyle TextAreaStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedTextAreaStyle style;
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

Vec2 FluentTextAreaStyle::measure(const TextAreaData& data,
                                  const BoxConstraints& constraints,
                                  const Theme& /*theme*/) const {
    float header_h = data.header.empty() ? 0.0f : 22.0f;
    float w = (data.width > 0.0f) ? data.width : (std::isfinite(constraints.max_width) ? constraints.max_width : 360.0f);
    float h = (data.height > 0.0f) ? data.height : 120.0f;
    return constraints.constrain(Vec2{w, header_h + h});
}

void FluentTextAreaStyle::paint(PaintContext& ctx,
                                Vec2 /*size*/,
                                const TextAreaData& data,
                                const TextAreaInteractiveState& state,
                                const TextAreaPaintState& ps,
                                const Theme& theme,
                                StyleHost& host) {
    bool anim_f = FluentInputChrome::step_focus_anim(m_focus_anim, state.is_focused && !state.is_disabled);
    if (anim_f) host.request_paint();

    Rect box = ps.box_rect;
    Color text_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, state.is_disabled ? 0.36f : 0.96f}
                                 : Color{0.0f, 0.0f, 0.0f, state.is_disabled ? 0.36f : 0.90f};
    Color ph_c   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.54f} : Color{0.0f, 0.0f, 0.0f, 0.54f};
    Color winui_accent = theme.is_dark
        ? Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f}
        : Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};

    if (!data.header.empty()) {
        ctx.draw_text(data.header, PointF{0.0f, 2.0f}, 13.0f, text_c);
    }

    Color bg, border, bottom_line;
    if (theme.is_dark) {
        bg = state.is_disabled ? Color{1.0f, 1.0f, 1.0f, 0.03f}
           : (state.is_focused ? Color{30.0f / 255.0f, 30.0f / 255.0f, 30.0f / 255.0f, 0.96f}
                               : (state.is_hovered ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{1.0f, 1.0f, 1.0f, 0.055f}));
        border      = Color{1.0f, 1.0f, 1.0f, state.is_disabled ? 0.05f : 0.08f};
        bottom_line = Color{1.0f, 1.0f, 1.0f, state.is_disabled ? 0.06f : 0.54f};
    } else {
        bg = state.is_disabled ? Color{0.96f, 0.96f, 0.96f, 0.16f}
           : (state.is_focused ? Color{1.0f, 1.0f, 1.0f, 0.65f}
                               : (state.is_hovered ? Color{249.0f / 255.0f, 249.0f / 255.0f, 249.0f / 255.0f, 0.25f}
                                                   : Color{1.0f, 1.0f, 1.0f, 0.35f}));
        border      = Color{0.0f, 0.0f, 0.0f, state.is_disabled ? 0.05f : 0.08f};
        bottom_line = Color{0.0f, 0.0f, 0.0f, state.is_disabled ? 0.06f : 0.45f};
    }

    ctx.draw_rect(box, bg, 4.0f, 0.0f);
    ctx.draw_rect(box, border, 4.0f, 1.0f);
    ctx.push_clip(box, 4.0f);
    ctx.draw_rect(Rect::from_xywh(box.min_x, box.max_y - 1.0f, box.width(), 1.0f), bottom_line, 0.0f, 0.0f);
    if (m_focus_anim > 0.01f && !state.is_disabled) {
        float half_w = box.width() * 0.5f * m_focus_anim;
        float cx = (box.min_x + box.max_x) * 0.5f;
        ctx.draw_rect(Rect::from_xywh(cx - half_w, box.max_y - 2.0f, half_w * 2.0f, 2.0f), winui_accent, 0.0f, 0.0f);
    }
    ctx.pop_clip();

    Rect clip = Rect::from_xywh(box.min_x + 2.0f, box.min_y + 2.0f,
                                std::max(0.0f, box.width() - 4.0f),
                                std::max(0.0f, box.height() - 4.0f));
    ctx.push_clip(clip, 3.0f);

    const float font_sz = ps.font_size;
    const float line_h = ps.line_height;
    const bool show_sel = ps.has_selection && ps.ime_preedit.empty();
    Color sel_col = FluentInputChrome::selection_bg(theme, state.is_focused);
    Color sel_txt_col = FluentInputChrome::selection_text(theme);

    if (data.text.empty() && ps.ime_preedit.empty()) {
        if (!data.placeholder.empty()) {
            ctx.draw_text(data.placeholder, PointF{box.min_x + 11.0f, box.min_y + 8.0f}, font_sz, ph_c);
        }
    } else if (ps.lines) {
        const size_t pre_start = ps.caret;
        const size_t pre_end = ps.caret + ps.ime_preedit.size();
        const auto& lines = *ps.lines;
        for (size_t i = 0; i < lines.size(); ++i) {
            float ly = box.min_y + 8.0f + static_cast<float>(i) * line_h - ps.scroll_y;
            if (ly + line_h < box.min_y || ly > box.max_y) continue;
            const auto& line = lines[i];

            if (!line.text.empty()) {
                ctx.draw_text(line.text, PointF{box.min_x + 11.0f, ly}, font_sz, text_c);
            }

            if (show_sel) {
                size_t ov_s = std::max(ps.sel_start, line.start);
                size_t ov_e = std::min(ps.sel_end, line.end);
                bool spans_newline = (ps.sel_start <= line.end && ps.sel_end > line.end);
                if (ov_s < ov_e || spans_newline) {
                    size_t rel_s = (ov_s > line.start) ? std::min(ov_s - line.start, line.text.size()) : 0;
                    size_t rel_e = (ov_e > line.start) ? std::min(ov_e - line.start, line.text.size()) : 0;
                    float x0 = box.min_x + 11.0f + TextMeasure::measure_width(line.text.substr(0, rel_s), font_sz);
                    float x1 = box.min_x + 11.0f + TextMeasure::measure_width(line.text.substr(0, rel_e), font_sz);
                    if (spans_newline) x1 += 6.0f;
                    if (x1 > x0) {
                        Rect sel_r = Rect::from_xywh(x0, ly - 1.0f, x1 - x0, line_h);
                        ctx.draw_rect(sel_r, sel_col, 0.0f, 0.0f);
                        if (state.is_focused && !line.text.empty()) {
                            ctx.push_clip(sel_r, 0.0f);
                            ctx.draw_text(line.text, PointF{box.min_x + 11.0f, ly}, font_sz, sel_txt_col);
                            ctx.pop_clip();
                        }
                    }
                }
            }

            if (!ps.ime_preedit.empty()) {
                size_t p_s = std::max(pre_start, line.start);
                size_t p_e = std::min(pre_end, line.end);
                if (p_s < p_e) {
                    size_t rel_s = std::min(p_s - line.start, line.text.size());
                    size_t rel_e = std::min(p_e - line.start, line.text.size());
                    float ux0 = box.min_x + 11.0f + TextMeasure::measure_width(line.text.substr(0, rel_s), font_sz);
                    float ux1 = box.min_x + 11.0f + TextMeasure::measure_width(line.text.substr(0, rel_e), font_sz);
                    ctx.draw_rect(Rect::from_xywh(ux0, ly + line_h - 3.0f, std::max(2.0f, ux1 - ux0), 1.5f),
                                  winui_accent, 0.0f, 0.0f);
                }
            }
        }
    }

    if (state.is_focused && !state.is_disabled) {
        if (ps.smooth_caret) {
            auto frame = m_spring_caret.evaluate(std::round(ps.caret_pos.x), std::round(ps.caret_pos.y), 1.5f, line_h - 3.0f, true, false);
            if (frame.visible) {
                Color c = text_c;
                c.a *= frame.opacity;
                if (c.a > 0.01f) {
                    ctx.draw_rect(frame.rect, c, 0.75f, 0.0f);
                }
            }
            if (frame.animating) host.request_paint();
        } else if (ps.caret_visible) {
            ctx.draw_rect(Rect::from_xywh(std::round(ps.caret_pos.x), std::round(ps.caret_pos.y), 1.5f, line_h - 3.0f),
                          text_c, 0.5f, 0.0f);
        }
    } else if (ps.smooth_caret) {
        m_spring_caret.reset();
    }

    ctx.pop_clip();
}

} // namespace ktui
