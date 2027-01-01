#include <ktui/widgets/content_dialog/content_dialog_style.hpp>
#include <ktui/presentation/text_measure.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedContentDialogStyle ContentDialogStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedContentDialogStyle style;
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

std::vector<std::string> FluentContentDialogStyle::wrap_lines(const std::string& text, float font_size, float max_w) {
    std::vector<std::string> lines;
    if (text.empty()) return lines;
    const auto stops = kernetile::text::grapheme_boundaries(text);
    size_t start = 0;
    size_t pos = 0;
    while (pos < text.size()) {
        auto it = std::upper_bound(stops.begin(), stops.end(), pos);
        const size_t next = (it == stops.end()) ? text.size() : *it;
        if (text[pos] == '\n') {
            lines.push_back(text.substr(start, pos - start));
            start = next;
            pos = next;
            continue;
        }
        const float w = TextMeasure::measure_width(std::string_view(text).substr(start, next - start), font_size);
        if (w > max_w && pos > start) {
            lines.push_back(text.substr(start, pos - start));
            start = pos;
        } else {
            pos = next;
        }
    }
    if (start < text.size()) lines.push_back(text.substr(start));
    return lines;
}

void FluentContentDialogStyle::on_begin_close(StyleHost& host) {
    if (m_closing) return;
    m_closing = true;
    m_close_start = std::chrono::steady_clock::now();
    host.request_paint();
}

Vec2 FluentContentDialogStyle::measure(const ContentDialogData& data,
                                       const ContentDialogStyleConfig& cfg,
                                       const BoxConstraints& constraints,
                                       Vec2 window_size,
                                       const Theme&) const {
    float max_w = 760.0f;
    if (constraints.has_bounded_width()) {
        max_w = std::min(max_w, std::max(220.0f, constraints.max_width));
    } else if (window_size.x > 1.0f) {
        max_w = std::min(max_w, std::max(220.0f, window_size.x - 24.0f));
    }
    const float min_w = std::min(300.0f, max_w);
    const float w = std::clamp(cfg.width > 0.0f ? cfg.width : 420.0f, min_w, max_w);
    const float text_w = std::max(80.0f, w - 48.0f);
    const int lines = data.content.empty() ? 0 : static_cast<int>(wrap_lines(data.content, 13.5f, text_w).size());
    float text_h = static_cast<float>(lines) * 21.0f;
    float custom_h = (cfg.content_widget_height > 0.0f)
                         ? ((text_h > 0.0f ? 10.0f : 0.0f) + cfg.content_widget_height)
                         : 0.0f;
    if (text_h <= 0.0f && custom_h <= 0.0f) {
        text_h = 21.0f;
    }
    const bool has_buttons = !data.primary_button_text.empty() ||
                             !data.secondary_button_text.empty() ||
                             !data.close_button_text.empty();
    const float body_h = 24.0f + (data.title.empty() ? 0.0f : 32.0f) + text_h + custom_h + (has_buttons ? 22.0f : 24.0f);
    const float footer_h = has_buttons ? 72.0f : 0.0f;
    return Vec2{w, std::ceil(body_h + footer_h)};
}

bool FluentContentDialogStyle::paint(PaintContext& ctx,
                                     const Rect& bounds,
                                     Vec2 live_dialog_pos,
                                     Vec2 live_window_size,
                                     const ContentDialogData& data,
                                     const ContentDialogInteractiveState& state,
                                     const ContentDialogStyleConfig& cfg,
                                     const Theme& theme,
                                     std::vector<ContentDialogButtonHit>& out_buttons,
                                     StyleHost& host) {
    const auto now = std::chrono::steady_clock::now();
    float scale_factor = 1.0f;
    float alpha = 1.0f;
    float smoke_alpha = 1.0f;

    if (m_closing || state.is_closing) {
        if (!MotionSettings::animations_enabled()) {
            m_closing = true;
            if (!m_close_finished) {
                m_close_finished = true;
                return true;
            }
            return false;
        }
        if (!m_closing) {
            m_closing = true;
            m_close_start = now;
        }
        const float elapsed = std::chrono::duration<float>(now - m_close_start).count();
        const float t = std::clamp(elapsed / 0.12f, 0.0f, 1.0f);
        const float accel = t * t;
        scale_factor = 1.0f + 0.05f * accel;
        alpha = 1.0f - t;
        smoke_alpha = 1.0f - t;
        if (t < 1.0f) {
            host.request_paint();
        } else if (!m_close_finished) {
            m_close_finished = true;
            return true;
        }
    } else if (!MotionSettings::animations_enabled()) {
        scale_factor = 1.0f;
        alpha = 1.0f;
        smoke_alpha = 1.0f;
        m_open_progress = 1.0f;
    } else {
        const float elapsed = std::chrono::duration<float>(now - m_open_start).count();
        const float t_scale = std::clamp(elapsed / 0.25f, 0.0f, 1.0f);
        const float t_alpha = std::clamp(elapsed / 0.15f, 0.0f, 1.0f);
        const float t_smoke = std::clamp(elapsed / 0.18f, 0.0f, 1.0f);
        const float ease_scale = 1.0f - std::pow(1.0f - t_scale, 4.0f);
        scale_factor = 1.05f - 0.05f * ease_scale;
        alpha = 1.0f - std::pow(1.0f - t_alpha, 2.0f);
        smoke_alpha = 1.0f - std::pow(1.0f - t_smoke, 2.0f);
        m_open_progress = t_scale;
        if (t_scale < 1.0f || t_smoke < 1.0f) {
            host.request_paint();
        }
    }

    if (live_window_size.x > 0.0f && live_window_size.y > 0.0f && smoke_alpha > 0.001f) {
        const float max_smoke = theme.is_dark ? 0.45f : 0.30f;
        ctx.draw_rect(
            Rect::from_xywh(-live_dialog_pos.x, -live_dialog_pos.y,
                            live_window_size.x, live_window_size.y),
            Color{0.0f, 0.0f, 0.0f, max_smoke * smoke_alpha}, 0.0f, 0.0f);
    }

    const float base_w = bounds.width();
    const float base_h = bounds.height();
    const float w = base_w * scale_factor;
    const float h = base_h * scale_factor;
    const float dx = (base_w - w) * 0.5f;
    const float dy = (base_h - h) * 0.5f;
    const bool has_buttons = !data.primary_button_text.empty() ||
                             !data.secondary_button_text.empty() ||
                             !data.close_button_text.empty();
    const float footer_h = has_buttons ? (72.0f * scale_factor) : 0.0f;
    const float body_h = h - footer_h;

    const Color body_bg = theme.is_dark
        ? Color{43.0f / 255.0f, 43.0f / 255.0f, 43.0f / 255.0f, alpha}
        : Color{1.0f, 1.0f, 1.0f, alpha};
    const Color footer_bg = theme.is_dark
        ? Color{32.0f / 255.0f, 32.0f / 255.0f, 32.0f / 255.0f, alpha}
        : Color{243.0f / 255.0f, 243.0f / 255.0f, 243.0f / 255.0f, alpha};
    const Color border = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.10f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.12f * alpha};
    const Color divider = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.07f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.08f * alpha};
    const Color title_col = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.96f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.92f * alpha};
    const Color msg_col = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.78f * alpha}
        : Color{0.0f, 0.0f, 0.0f, 0.72f * alpha};

    ctx.draw_elevation_shadow(Rect::from_xywh(dx, dy, w, h), 8.0f, theme.is_dark, 64.0f, alpha);

    const Rect dlg_rect = Rect::from_xywh(dx, dy, w, h);
    if (has_buttons) {
        ctx.draw_rounded_rect(Rect::from_xywh(dx, dy, w, body_h), body_bg, 8.0f, 8.0f, 0.0f, 0.0f);
        ctx.draw_rounded_rect(Rect::from_xywh(dx, dy + body_h, w, footer_h), footer_bg, 0.0f, 0.0f, 8.0f, 8.0f);
        ctx.draw_rect(Rect::from_xywh(dx, dy + body_h, w, 1.0f), divider, 0.0f, 0.0f);
    } else {
        ctx.draw_rounded_rect(dlg_rect, body_bg, 8.0f, 8.0f, 8.0f, 8.0f);
    }
    ctx.draw_rect(dlg_rect, border, 8.0f, 1.0f);
    if (cfg.directional_rim) {
        const Color top_hi = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.28f * alpha} : Color{1.0f, 1.0f, 1.0f, 0.78f * alpha};
        const Color bot_sh = theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.36f * alpha} : Color{0.0f, 0.0f, 0.0f, 0.16f * alpha};
        ctx.draw_directional_rim(dlg_rect, top_hi, bot_sh, 8.0f, 1.0f, Vec2{-0.18f, -0.98f}, 0.28f);
    }

    float cur_y = dy + 24.0f * scale_factor;
    const float text_x = dx + 24.0f * scale_factor;
    if (!data.title.empty()) {
        ctx.draw_text(data.title, PointF{std::round(text_x), std::round(cur_y)}, 18.0f, title_col);
        cur_y += 32.0f * scale_factor;
    }
    if (!data.content.empty()) {
        const auto lines = wrap_lines(data.content, 13.5f, base_w - 48.0f);
        for (const auto& line : lines) {
            ctx.draw_text(line, PointF{std::round(text_x), std::round(cur_y)}, 13.5f, msg_col);
            cur_y += 21.0f * scale_factor;
        }
    }

    out_buttons.clear();
    struct BtnSpec {
        std::string label;
        ContentDialogResult res;
        bool accent;
    };
    std::vector<BtnSpec> specs;
    if (!data.primary_button_text.empty()) specs.push_back({data.primary_button_text, ContentDialogResult::Primary, true});
    if (!data.secondary_button_text.empty()) specs.push_back({data.secondary_button_text, ContentDialogResult::Secondary, false});
    if (!data.close_button_text.empty()) specs.push_back({data.close_button_text, ContentDialogResult::Close, false});

    const int n = static_cast<int>(specs.size());
    if (n > 0) {
        const float pad_x = 24.0f * scale_factor;
        const float gap = 8.0f * scale_factor;
        const float btn_h = 32.0f * scale_factor;
        const float btn_y = std::round(dy + body_h + (footer_h - btn_h) * 0.5f);
        const float avail_w = w - pad_x * 2.0f - gap * static_cast<float>(n - 1);
        const float btn_w = (n == 1) ? std::min(160.0f * scale_factor, avail_w) : (avail_w / static_cast<float>(n));
        const float start_x = dx + ((n == 1) ? (w - pad_x - btn_w) : pad_x);

        for (int i = 0; i < n; ++i) {
            const Rect br = Rect::from_xywh(std::round(start_x + static_cast<float>(i) * (btn_w + gap)), btn_y, std::round(btn_w), btn_h);
            out_buttons.push_back({br, specs[static_cast<size_t>(i)].res});

            const bool hov = (state.hovered_button == i);
            const bool prs = (state.pressed_button == i);
            Color bbg, bbd, btc;
            if (specs[static_cast<size_t>(i)].accent) {
                if (theme.is_dark) {
                    bbg = prs ? Color{76.0f / 255.0f, 180.0f / 255.0f, 229.0f / 255.0f, alpha}
                              : (hov ? Color{108.0f / 255.0f, 210.0f / 255.0f, 255.0f / 255.0f, alpha}
                                     : Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, alpha});
                    bbd = Color::transparent();
                    btc = Color{0.0f, 0.0f, 0.0f, 0.90f * alpha};
                } else {
                    bbg = prs ? Color{49.0f / 255.0f, 126.0f / 255.0f, 200.0f / 255.0f, alpha}
                              : (hov ? Color{25.0f / 255.0f, 110.0f / 255.0f, 192.0f / 255.0f, alpha}
                                     : Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, alpha});
                    bbd = Color::transparent();
                    btc = Color{1.0f, 1.0f, 1.0f, alpha};
                }
            } else {
                if (theme.is_dark) {
                    bbg = prs ? Color{1.0f, 1.0f, 1.0f, 0.04f * alpha}
                              : (hov ? Color{1.0f, 1.0f, 1.0f, 0.09f * alpha} : Color{1.0f, 1.0f, 1.0f, 0.06f * alpha});
                    bbd = Color{1.0f, 1.0f, 1.0f, 0.09f * alpha};
                    btc = Color{1.0f, 1.0f, 1.0f, 0.96f * alpha};
                } else {
                    bbg = prs ? Color{0.0f, 0.0f, 0.0f, 0.04f * alpha}
                              : (hov ? Color{249.0f / 255.0f, 249.0f / 255.0f, 249.0f / 255.0f, 0.65f * alpha}
                                     : Color{1.0f, 1.0f, 1.0f, 0.90f * alpha});
                    bbd = Color{0.0f, 0.0f, 0.0f, 0.10f * alpha};
                    btc = Color{0.0f, 0.0f, 0.0f, 0.90f * alpha};
                }
            }
            ctx.draw_rect(br, bbg, 4.0f, 0.0f);
            if (bbd.a > 0.001f) ctx.draw_rect(br, bbd, 4.0f, 1.0f);
            const Vec2 lsz = TextMeasure::measure(specs[static_cast<size_t>(i)].label, 13.0f);
            ctx.draw_text(specs[static_cast<size_t>(i)].label,
                          PointF{std::round(br.min_x + (br.width() - lsz.x) * 0.5f),
                                 std::round(br.min_y + (br.height() - lsz.y) * 0.5f)},
                          13.0f, btc);
        }
    }
    return false;
}

} // namespace ktui
