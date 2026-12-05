#include <ktui/widgets/progress_bar/progress_bar_logic.hpp>

namespace ktui {

InputMessageResult RenderProgressBar::handle_input_message(const InputMessage& msg) {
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

void RenderProgressBar::set_value(float val, bool animate) {
    float clamped = std::clamp(val, 0.0f, 1.0f);
    if (std::abs(m_data.value - clamped) > 0.0001f) {
        m_data.value = clamped;
        if (!animate) {
            m_displayed_val = clamped;
        } else {
            m_last_anim_time = std::chrono::steady_clock::now();
        }
        mark_needs_paint();
    }
}

void RenderProgressBar::paint(PaintContext& ctx) {
    update_animations();

    const Theme& theme = ThemeContext::current();
    ResolvedProgressBarStyle style = ProgressBarStyleResolver::resolve(m_data, m_state, theme);

    const float track_w = size().x;
    const float track_h = style.track_height;
    const float track_y = (size().y - track_h) * 0.5f;
    Rect track_rect = Rect::from_xywh(0.0f, track_y, track_w, track_h);

    // 1. WinUI 3 1px 居中极细底线 (仅确定模式显示，不确定模式按 WinUI 3 规范隐藏；可选凹槽解析高斯内阴影)
    if (style.show_rail && style.track_bg.a > 0.001f) {
        const float rail_h = m_inset_shadow ? std::max(track_h, 4.0f) : style.rail_height;
        const float rail_y = (size().y - rail_h) * 0.5f;
        Rect rail_rect = Rect::from_xywh(0.0f, rail_y, track_w, rail_h);
        ctx.draw_rect(rail_rect, style.track_bg, rail_h * 0.5f, 0.0f);
        if (m_inset_shadow) {
            const Color sh = theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.45f} : Color{0.0f, 0.04f, 0.12f, 0.22f};
            ctx.draw_inset_shadow(rail_rect, sh, rail_h * 0.5f, 2.5f, 0.3f, Vec2{0.0f, 1.0f});
        }
    }

    // 2. 进度内容绘制 (通过胶囊裁剪栈确保指示条两端无溢出)
    ctx.push_clip(track_rect, style.corner_radius);

    if (m_data.indeterminate) {
        // WinUI 3 官方双段不确定进度动画 (主长条 + 副短条，独立头尾三次贝塞尔变速伸展收缩)
        auto ease_out_fast = [](float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            float inv = 1.0f - t;
            return 1.0f - inv * inv * inv;
        };
        auto ease_in_out_quad = [](float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            return t < 0.5f ? (2.0f * t * t) : (1.0f - std::pow(-2.0f * t + 2.0f, 2.0f) * 0.5f);
        };
        auto ease_in_cubic = [](float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            return t * t * t;
        };

        const float u = std::fmod(m_phase, 2.0f) * 0.5f; // 归一化周期 [0, 1)

        // 主波 (Leading Long Bar): u in [0.00, 0.68]
        if (u < 0.68f) {
            float t = u / 0.68f;
            float head = ease_out_fast(std::min(1.0f, t * 1.18f));
            float tail = ease_in_cubic(std::max(0.0f, (t - 0.14f) / 0.86f));
            float left = std::clamp(tail, 0.0f, 1.0f) * track_w;
            float right = std::clamp(head, 0.0f, 1.0f) * track_w;
            float w = right - left;
            if (w > 0.5f) {
                ctx.draw_rect(Rect::from_xywh(left, track_y, w, track_h),
                              style.indicator_color, style.corner_radius, 0.0f);
            }
        }

        // 副波 (Trailing Short Bar): u in [0.46, 0.98]
        if (u >= 0.46f && u < 0.98f) {
            float t = (u - 0.46f) / 0.52f;
            float head = ease_in_out_quad(std::min(1.0f, t * 1.25f));
            float tail = ease_in_out_quad(std::max(0.0f, (t - 0.18f) / 0.82f));
            float left = std::clamp(tail, 0.0f, 1.0f) * track_w;
            float right = std::clamp(head, 0.0f, 1.0f) * track_w;
            float w = right - left;
            if (w > 0.5f) {
                ctx.draw_rect(Rect::from_xywh(left, track_y, w, track_h),
                              style.indicator_color, style.corner_radius, 0.0f);
            }
        }
    } else {
        // 确定性平滑插值进度 (WinUI 3 3px 实心药丸指示条)
        if (m_displayed_val > 0.001f) {
            float fill_w = track_w * m_displayed_val;
            Rect fill_rect = Rect::from_xywh(0.0f, track_y, fill_w, track_h);
            ctx.draw_rect(fill_rect, style.indicator_color, style.corner_radius, 0.0f);
        }
    }

    ctx.pop_clip();
}

void RenderProgressBar::update_animations() {
    auto now = std::chrono::steady_clock::now();
    if (m_last_anim_time.time_since_epoch().count() == 0) {
        m_last_anim_time = now;
        if (m_data.indeterminate || std::abs(m_displayed_val - m_data.value) > 0.001f) {
            mark_needs_paint();
        }
        return;
    }
    float dt = std::chrono::duration<float>(now - m_last_anim_time).count();
    m_last_anim_time = now;
    dt = std::clamp(dt, 0.0f, 0.05f);

    bool animating = false;
    if (m_data.indeterminate && !m_state.is_disabled) {
        m_phase += dt; // 2.0s 循环周期
        if (m_phase >= 2.0f) {
            m_phase = std::fmod(m_phase, 2.0f);
        }
        animating = true;
    } else if (!m_data.indeterminate) {
        float diff = m_data.value - m_displayed_val;
        if (std::abs(diff) > 0.001f) {
            m_displayed_val += diff * std::min(1.0f, dt * 26.0f);
            if (std::abs(m_data.value - m_displayed_val) <= 0.001f) {
                m_displayed_val = m_data.value;
            }
            animating = true;
        } else {
            m_displayed_val = m_data.value;
        }
    }

    if (animating) {
        mark_needs_paint();
    }
}

} // namespace ktui
