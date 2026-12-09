#include <ktui/widgets/radio/radio_style.hpp>
#include <ktui/animation/motion_settings.hpp>
#include <ktui/presentation/text_measure.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace ktui {

namespace {
Color lerp_color(const Color& a, const Color& b, float t) noexcept {
    const float c = std::clamp(t, 0.0f, 1.0f);
    return Color{
        a.r + (b.r - a.r) * c,
        a.g + (b.g - a.g) * c,
        a.b + (b.b - a.b) * c,
        a.a + (b.a - a.a) * c
    };
}
} // namespace

// ==============================================================================
// 1. WinUIRadioStyleResolver & FluentRadioButtonStyle
// ==============================================================================
ResolvedWinUIRadioStyle WinUIRadioStyleResolver::resolve(const RadioButtonData& data,
                                                         const RadioButtonInteractiveState& state,
                                                         const RadioButtonStyleConfig& cfg,
                                                         const Theme& theme,
                                                         float hover_progress,
                                                         float press_progress) {
    ResolvedWinUIRadioStyle s;
    s.outer_diameter = 20.0f;
    s.border_width = 1.0f;
    s.font_size = cfg.font_size > 0.0f ? cfg.font_size : 13.0f;
    s.gap = cfg.gap > 0.0f ? cfg.gap : 8.0f;
    s.row_height = std::max(28.0f, s.font_size + 12.0f);

    const float rest_r = 5.0f;
    const float hov_r = 6.0f;
    const float prs_r = 4.0f;
    const float h = rest_r + (hov_r - rest_r) * std::clamp(hover_progress, 0.0f, 1.0f);
    s.inner_radius = h + (prs_r - h) * std::clamp(press_progress, 0.0f, 1.0f);

    if (theme.is_dark) {
        const Color accent_rest  = Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f};
        const Color accent_hover = Color{108.0f / 255.0f, 210.0f / 255.0f, 255.0f / 255.0f, 1.0f};
        const Color accent_press = Color{76.0f / 255.0f, 180.0f / 255.0f, 229.0f / 255.0f, 1.0f};

        if (data.checked) {
            s.outer_fill   = state.is_pressed ? accent_press : (state.is_hovered ? accent_hover : accent_rest);
            s.outer_border = Color::transparent();
            s.inner_dot    = Color{0.0f, 0.0f, 0.0f, 0.90f};
        } else {
            s.outer_fill   = state.is_pressed ? Color{1.0f, 1.0f, 1.0f, 0.08f}
                           : (state.is_hovered ? Color{1.0f, 1.0f, 1.0f, 0.055f} : Color{0.0f, 0.0f, 0.0f, 0.10f});
            s.outer_border = state.is_hovered ? Color{1.0f, 1.0f, 1.0f, 0.72f} : Color{1.0f, 1.0f, 1.0f, 0.544f};
            s.inner_dot    = Color::transparent();
        }
        s.text = theme.colors.text_primary;
    } else {
        const Color accent_rest  = Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};
        const Color accent_hover = Color{25.0f / 255.0f, 110.0f / 255.0f, 192.0f / 255.0f, 1.0f};
        const Color accent_press = Color{49.0f / 255.0f, 126.0f / 255.0f, 200.0f / 255.0f, 1.0f};

        if (data.checked) {
            s.outer_fill   = state.is_pressed ? accent_press : (state.is_hovered ? accent_hover : accent_rest);
            s.outer_border = Color::transparent();
            s.inner_dot    = Color::white();
        } else {
            s.outer_fill   = state.is_pressed ? Color{0.0f, 0.0f, 0.0f, 0.06f}
                           : (state.is_hovered ? Color{0.0f, 0.0f, 0.0f, 0.038f} : Color{0.0f, 0.0f, 0.0f, 0.02f});
            s.outer_border = state.is_hovered ? Color{0.0f, 0.0f, 0.0f, 0.62f} : Color{0.0f, 0.0f, 0.0f, 0.446f};
            s.inner_dot    = Color::transparent();
        }
        s.text = theme.colors.text_primary;
    }

    if (state.is_disabled) {
        s.inner_radius = rest_r;
        if (theme.is_dark) {
            s.outer_fill   = data.checked ? Color{1.0f, 1.0f, 1.0f, 0.16f} : Color::transparent();
            s.outer_border = data.checked ? Color::transparent() : Color{1.0f, 1.0f, 1.0f, 0.16f};
            s.inner_dot    = data.checked ? Color{0.0f, 0.0f, 0.0f, 0.50f} : Color::transparent();
            s.text         = Color{1.0f, 1.0f, 1.0f, 0.36f};
        } else {
            s.outer_fill   = data.checked ? Color{0.0f, 0.0f, 0.0f, 0.22f} : Color::transparent();
            s.outer_border = data.checked ? Color::transparent() : Color{0.0f, 0.0f, 0.0f, 0.22f};
            s.inner_dot    = data.checked ? Color::white() : Color::transparent();
            s.text         = Color{0.0f, 0.0f, 0.0f, 0.36f};
        }
    }
    return s;
}

void FluentRadioButtonStyle::on_event(const RadioStyleEvent& ev,
                                      const RadioButtonData&,
                                      const RadioButtonInteractiveState&,
                                      const RadioButtonStyleConfig&,
                                      const Theme&,
                                      StyleHost& host) {
    if (ev.kind == RadioStyleEvent::Kind::CheckedChanged) {
        if (!ev.animate || !m_initialized) {
            m_initialized = true;
            m_check_progress = ev.checked ? 1.0f : 0.0f;
        } else {
            m_last_anim_time = std::chrono::steady_clock::now();
        }
    } else {
        m_last_anim_time = std::chrono::steady_clock::now();
    }
    host.request_paint();
}

void FluentRadioButtonStyle::update_animations(const RadioButtonData& data,
                                               const RadioButtonInteractiveState& state,
                                               StyleHost& host) {
    const auto now = std::chrono::steady_clock::now();
    const float target_hover = state.is_hovered ? 1.0f : 0.0f;
    const float target_press = state.is_pressed ? 1.0f : 0.0f;
    const float target_check = data.checked ? 1.0f : 0.0f;

    if (!m_initialized || !MotionSettings::animations_enabled()) {
        m_initialized = true;
        m_check_progress = target_check;
        m_hover_progress = target_hover;
        m_press_progress = target_press;
        m_last_anim_time = now;
        return;
    }

    if (m_last_anim_time.time_since_epoch().count() == 0) {
        m_last_anim_time = now;
        if (std::abs(m_hover_progress - target_hover) > 0.005f ||
            std::abs(m_press_progress - target_press) > 0.005f ||
            std::abs(m_check_progress - target_check) > 0.005f) {
            host.request_paint();
        }
        return;
    }
    const float dt = std::clamp(std::chrono::duration<float>(now - m_last_anim_time).count(), 0.0f, 0.05f);
    m_last_anim_time = now;

    bool animating = false;
    auto step = [&](float& cur, float tgt, float speed) {
        if (std::abs(cur - tgt) > 0.005f) {
            cur += (tgt - cur) * std::min(1.0f, dt * speed);
            animating = true;
        } else {
            cur = tgt;
        }
    };
    step(m_hover_progress, target_hover, 20.0f);
    step(m_press_progress, target_press, 24.0f);
    step(m_check_progress, target_check, 22.0f);

    if (animating) host.request_paint();
}

Vec2 FluentRadioButtonStyle::measure(const RadioButtonData& data,
                                     const RadioButtonInteractiveState& state,
                                     const RadioButtonStyleConfig& cfg,
                                     const BoxConstraints& constraints,
                                     const Theme& theme) {
    const auto s = WinUIRadioStyleResolver::resolve(data, state, cfg, theme);
    m_wrapped_lines.clear();
    float w = s.outer_diameter;
    float h = s.row_height;

    if (!data.label.empty()) {
        const Vec2 label_sz = TextMeasure::measure(data.label, s.font_size);
        const float avail_label_w = constraints.has_bounded_width()
            ? std::max(40.0f, constraints.max_width - s.outer_diameter - s.gap - 4.0f)
            : std::numeric_limits<float>::infinity();
        if (std::isfinite(avail_label_w) && label_sz.x > avail_label_w) {
            m_wrapped_lines = TextMeasure::wrap_lines(data.label, s.font_size, avail_label_w);
            float max_lw = 0.0f;
            for (const auto& ln : m_wrapped_lines) {
                max_lw = std::max(max_lw, TextMeasure::measure_width(ln, s.font_size));
            }
            const float line_h = std::max(s.font_size * 1.35f, label_sz.y);
            w += s.gap + max_lw + 4.0f;
            h = std::max(h, static_cast<float>(m_wrapped_lines.size()) * line_h + 6.0f);
        } else {
            w += s.gap + label_sz.x + 4.0f;
            h = std::max(h, label_sz.y + 6.0f);
        }
    }
    return constraints.constrain(Vec2{std::ceil(w), std::ceil(h)});
}

void FluentRadioButtonStyle::paint(PaintContext& ctx,
                                   const Rect& bounds,
                                   const RadioButtonData& data,
                                   const RadioButtonInteractiveState& state,
                                   const RadioButtonStyleConfig& cfg,
                                   const Theme& theme,
                                   StyleHost& host) {
    update_animations(data, state, host);

    const auto s = WinUIRadioStyleResolver::resolve(data, state, cfg, theme, m_hover_progress, m_press_progress);
    const float h = bounds.height();
    const float d = s.outer_diameter;
    const float r = d * 0.5f;
    const float cy = std::round(h * 0.5f);
    const float cx = r;

    const Rect outer_rect = Rect::from_xywh(cx - r, cy - r, d, d);

    if (s.outer_fill.a > 0.001f) {
        ctx.draw_rect(outer_rect, s.outer_fill, r, 0.0f);
    }
    if (s.outer_border.a > 0.001f && s.border_width > 0.0f) {
        ctx.draw_rect(outer_rect, s.outer_border, r, s.border_width);
    }

    if (m_check_progress > 0.01f && s.inner_dot.a > 0.001f) {
        const float ir = s.inner_radius * m_check_progress;
        const Rect inner_rect = Rect::from_xywh(cx - ir, cy - ir, ir * 2.0f, ir * 2.0f);
        ctx.draw_rect(inner_rect, s.inner_dot, ir, 0.0f);
    }

    if (!data.label.empty()) {
        const float tx = std::round(d + s.gap);
        if (m_wrapped_lines.size() > 1) {
            const float line_h = std::max(s.font_size * 1.35f, TextMeasure::measure("Hg", s.font_size).y);
            const float total_h = static_cast<float>(m_wrapped_lines.size()) * line_h;
            float ty = std::round(std::max(0.0f, (h - total_h) * 0.5f));
            for (const auto& ln : m_wrapped_lines) {
                ctx.draw_text(ln, PointF{tx, ty}, s.font_size, s.text);
                ty += line_h;
            }
        } else {
            const Vec2 label_sz = TextMeasure::measure(data.label, s.font_size);
            const float ty = std::round((h - label_sz.y) * 0.5f);
            ctx.draw_text(data.label, PointF{tx, ty}, s.font_size, s.text);
        }
    }
}

// ==============================================================================
// 2. RadioStyleResolver & FluentRadioCardStyle
// ==============================================================================
ResolvedRadioStyle RadioStyleResolver::resolve(const RadioCardStyleConfig& cfg,
                                               const RadioButtonInteractiveState& state,
                                               const Theme& theme) {
    ResolvedRadioStyle style;
    style.tile_width = cfg.tile_width > 0.0f ? cfg.tile_width : 84.0f;
    style.tile_height = cfg.tile_height > 0.0f ? cfg.tile_height : 68.0f;
    style.corner_radius = cfg.corner_radius > 0.0f ? cfg.corner_radius : 8.0f;
    style.border_width = 1.5f;
    style.dot_diameter = 10.0f;
    style.dot_margin = 6.0f;
    style.font_size = cfg.font_size > 0.0f ? cfg.font_size : 13.0f;

    if (theme.is_dark) {
        style.background = state.is_hovered ? Color{1.0f, 1.0f, 1.0f, 0.075f} : Color{1.0f, 1.0f, 1.0f, 0.045f};
        style.border_idle = Color{1.0f, 1.0f, 1.0f, 0.14f};
        style.accent = Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f};
        style.dot_bg = Color{0.18f, 0.19f, 0.22f, 1.0f};
        style.icon_idle = Color{0.82f, 0.84f, 0.88f, 1.0f};
        style.label_idle = Color{0.76f, 0.79f, 0.84f, 1.0f};
    } else {
        style.background = state.is_hovered ? Color{0.0f, 0.0f, 0.0f, 0.045f} : Color{1.0f, 1.0f, 1.0f, 0.75f};
        style.border_idle = Color{0.0f, 0.0f, 0.0f, 0.14f};
        style.accent = Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};
        style.dot_bg = Color::white();
        style.icon_idle = Color{0.25f, 0.28f, 0.33f, 1.0f};
        style.label_idle = Color{0.20f, 0.23f, 0.28f, 1.0f};
    }

    if (state.is_disabled) {
        style.background.a *= 0.5f;
        style.border_idle.a *= 0.5f;
        style.accent.a *= 0.45f;
        style.icon_idle.a *= 0.45f;
        style.label_idle.a *= 0.45f;
    }

    return style;
}

bool FluentRadioCardStyle::step_track(float from, float to, float& val, float& elapsed, float dur, float dt) noexcept {
    if (elapsed < dur) {
        elapsed = std::min(dur, elapsed + dt);
        const float t = kEaseCurve.evaluate(elapsed / dur);
        val = from + (to - from) * t;
        return elapsed < dur;
    }
    val = to;
    return false;
}

void FluentRadioCardStyle::sync_targets_immediate(const RadioCardData& data,
                                                  const RadioButtonInteractiveState& state) noexcept {
    const float b_target = (!state.is_disabled && (data.checked || state.is_hovered)) ? 1.0f : 0.0f;
    const float c_target = data.checked ? 1.0f : 0.0f;
    m_border_from = m_border_to = m_border_val = b_target;
    m_border_elapsed = kBorderDurSec;
    m_dot_from = m_dot_to = m_dot_val = b_target;
    m_dot_elapsed = kDotDurSec;
    m_checked_from = m_checked_to = m_checked_val = c_target;
    m_checked_elapsed = kLabelDurSec;
}

void FluentRadioCardStyle::update_anim_targets(const RadioCardData& data,
                                               const RadioButtonInteractiveState& state) {
    const float b_target = (!state.is_disabled && (data.checked || state.is_hovered)) ? 1.0f : 0.0f;
    const float c_target = data.checked ? 1.0f : 0.0f;

    if (m_border_to != b_target)  { m_border_from = m_border_val;   m_border_to = b_target;  m_border_elapsed = 0.0f; }
    if (m_dot_to != b_target)     { m_dot_from = m_dot_val;         m_dot_to = b_target;     m_dot_elapsed = 0.0f; }
    if (m_checked_to != c_target) { m_checked_from = m_checked_val; m_checked_to = c_target; m_checked_elapsed = 0.0f; }
    m_last_tick_time = std::chrono::steady_clock::now();
}

void FluentRadioCardStyle::on_event(const RadioStyleEvent& ev,
                                    const RadioCardData& data,
                                    const RadioButtonInteractiveState& state,
                                    const RadioCardStyleConfig& cfg,
                                    const Theme& theme,
                                    StyleHost& host) {
    switch (ev.kind) {
        case RadioStyleEvent::Kind::CheckedChanged:
            if (!ev.animate || !m_initialized) {
                m_initialized = true;
                sync_targets_immediate(data, state);
            } else {
                update_anim_targets(data, state);
            }
            host.request_paint();
            break;
        case RadioStyleEvent::Kind::PointerEnter:
            update_anim_targets(data, state);
            host.request_paint();
            break;
        case RadioStyleEvent::Kind::PointerHover:
            if (!state.is_disabled && !ev.is_touch && theme.resolve_pointer_reveal(cfg.enable_pointer_reveal)) {
                m_reveal_pos = ev.local_pos;
                m_reveal_active = true;
                host.request_paint();
            }
            break;
        case RadioStyleEvent::Kind::PointerExit:
        case RadioStyleEvent::Kind::PointerCancel:
            m_reveal_active = false;
            update_anim_targets(data, state);
            host.request_paint();
            break;
        case RadioStyleEvent::Kind::PressUp:
            if (ev.is_touch) m_reveal_active = false;
            host.request_paint();
            break;
        case RadioStyleEvent::Kind::DisabledChanged:
            if (state.is_disabled || !theme.resolve_pointer_reveal(cfg.enable_pointer_reveal)) {
                m_reveal_active = false;
            }
            update_anim_targets(data, state);
            host.request_paint();
            break;
        default:
            host.request_paint();
            break;
    }
}

Vec2 FluentRadioCardStyle::measure(const RadioCardData&,
                                   const RadioButtonInteractiveState& state,
                                   const RadioCardStyleConfig& cfg,
                                   const BoxConstraints& constraints,
                                   const Theme& theme) {
    const auto style = RadioStyleResolver::resolve(cfg, state, theme);
    return constraints.constrain(Vec2{std::round(style.tile_width), std::round(style.tile_height)});
}

void FluentRadioCardStyle::paint(PaintContext& ctx,
                                 const Rect& bounds,
                                 const RadioCardData& data,
                                 const RadioButtonInteractiveState& state,
                                 const RadioCardStyleConfig& cfg,
                                 const Theme& theme,
                                 StyleHost& host) {
    const auto style = RadioStyleResolver::resolve(cfg, state, theme);

    if (!m_initialized || !MotionSettings::animations_enabled()) {
        m_initialized = true;
        sync_targets_immediate(data, state);
    }

    if (MotionSettings::animations_enabled()) {
        const auto now = std::chrono::steady_clock::now();
        float dt = 0.0f;
        if (m_last_tick_time.time_since_epoch().count() != 0) {
            dt = std::clamp(std::chrono::duration<float>(now - m_last_tick_time).count(), 0.0f, 0.1f);
        }
        m_last_tick_time = now;

        bool active = false;
        active |= step_track(m_border_from, m_border_to, m_border_val, m_border_elapsed, kBorderDurSec, dt);
        active |= step_track(m_dot_from, m_dot_to, m_dot_val, m_dot_elapsed, kDotDurSec, dt);
        active |= step_track(m_checked_from, m_checked_to, m_checked_val, m_checked_elapsed, kLabelDurSec, dt);
        if (active) host.request_paint();
    }

    ctx.draw_rect(bounds, style.background, style.corner_radius, 0.0f);
    const Color border_col = lerp_color(style.border_idle, style.accent, m_border_val);
    ctx.draw_rect(bounds, border_col, style.corner_radius, style.border_width);
    if (theme.resolve_pointer_reveal(cfg.enable_pointer_reveal) && m_reveal_active && !state.is_disabled) {
        const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.09f} : Color{0.0f, 0.0f, 0.0f, 0.05f};
        const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.30f} : Color{0.0f, 0.0f, 0.0f, 0.20f};
        ctx.draw_pointer_reveal(bounds, m_reveal_pos, 72.0f, surf, edge, style.corner_radius, style.border_width);
    }

    if (m_dot_val > 0.01f) {
        const float full_d = style.dot_diameter;
        const float d = full_d * m_dot_val;
        const float cx = std::round(bounds.min_x + style.dot_margin + full_d * 0.5f);
        const float cy = std::round(bounds.min_y + style.dot_margin + full_d * 0.5f);
        const Rect dot_rect = Rect::from_xywh(cx - d * 0.5f, cy - d * 0.5f, d, d);

        Color dot_fill = lerp_color(style.dot_bg, style.accent, m_checked_val);
        dot_fill.a *= m_dot_val;
        ctx.draw_rect(dot_rect, dot_fill, d * 0.5f, 0.0f);
        if (m_checked_val < 0.99f) {
            Color dot_border = lerp_color(style.border_idle, style.accent, m_checked_val);
            dot_border.a *= m_dot_val;
            ctx.draw_rect(dot_rect, dot_border, d * 0.5f, 1.2f);
        }
    }

    const bool has_icon = static_cast<bool>(data.icon_painter) || !data.icon_text.empty();
    const bool has_label = !data.label.empty();
    const Color icon_col = lerp_color(style.icon_idle, style.accent, m_checked_val);
    const Color label_col = lerp_color(style.label_idle, style.accent, m_checked_val);

    constexpr float kIconSize = 22.0f;
    constexpr float kIconLabelGap = 4.0f;
    const Vec2 label_sz = has_label ? TextMeasure::measure(data.label, style.font_size) : Vec2{0.0f, 0.0f};
    const float content_h = (has_icon ? kIconSize : 0.0f) +
                            ((has_icon && has_label) ? kIconLabelGap : 0.0f) +
                            (has_label ? label_sz.y : 0.0f);
    float cur_y = std::round(bounds.min_y + (bounds.height() - content_h) * 0.5f);

    if (has_icon) {
        const Rect icon_rect = Rect::from_xywh(std::round(bounds.min_x + (bounds.width() - kIconSize) * 0.5f), cur_y, kIconSize, kIconSize);
        if (data.icon_painter) {
            data.icon_painter(ctx, icon_rect, icon_col);
        } else {
            const Vec2 glyph_sz = TextMeasure::measure(data.icon_text, 18.0f);
            ctx.draw_text(data.icon_text,
                          PointF{std::round(icon_rect.min_x + (icon_rect.width() - glyph_sz.x) * 0.5f),
                                 std::round(icon_rect.min_y + (icon_rect.height() - glyph_sz.y) * 0.5f)},
                          18.0f, icon_col);
        }
        cur_y = std::round(cur_y + kIconSize + kIconLabelGap);
    }

    if (has_label) {
        const float label_x = std::round(bounds.min_x + (bounds.width() - label_sz.x) * 0.5f);
        ctx.draw_text(data.label, PointF{label_x, cur_y}, style.font_size, label_col);
    }
}

} // namespace ktui
