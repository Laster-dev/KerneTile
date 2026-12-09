#include <ktui/widgets/toast/toast_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderToast::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack:
            if (msg.back_phase == SystemBackPhase::Commit && !m_closing) {
                begin_dismiss();
                return InputMessageResult::Handled;
            }
            return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderToast::paint(PaintContext& ctx) {
    auto now = std::chrono::steady_clock::now();
    float dt = std::clamp(std::chrono::duration<float>(now - m_last_tick).count(), 0.0f, 0.05f);
    m_last_tick = now;

    float alpha = 1.0f;
    float slide_x = 0.0f;
    float slide_y = 0.0f;

    const float w = size().x;
    const float h = size().y;

    if (m_closing) {
        if (!MotionSettings::animations_enabled()) {
            if (!m_close_dispatched) {
                m_close_dispatched = true;
                if (m_on_finish_close) m_on_finish_close();
            }
            return;
        }
        float t = std::clamp(std::chrono::duration<float>(now - m_close_start).count() / 0.18f, 0.0f, 1.0f);
        float accel = t * t;
        alpha = 1.0f - t;
        if (m_is_os_popup) {
            if (m_desc.placement == ToastPlacement::BottomCenter) slide_y = (h + 24.0f) * accel;
            else slide_x = (w + 24.0f) * accel;
        } else {
            if (m_desc.placement == ToastPlacement::BottomCenter) slide_y = 16.0f * accel;
            else slide_x = 28.0f * accel;
        }
        if (t < 1.0f) {
            mark_needs_paint();
        } else if (!m_close_dispatched) {
            m_close_dispatched = true;
            if (m_on_finish_close) m_on_finish_close();
            return;
        }
    } else {
        if (!MotionSettings::animations_enabled()) {
            alpha = 1.0f;
            slide_x = 0.0f;
            slide_y = 0.0f;
        } else {
            float t = std::clamp(std::chrono::duration<float>(now - m_open_start).count() / 0.22f, 0.0f, 1.0f);
            float ease = 1.0f - std::pow(1.0f - t, 3.0f);
            alpha = std::clamp(t * 1.4f, 0.0f, 1.0f);
            if (m_is_os_popup) {
                if (m_desc.placement == ToastPlacement::BottomCenter) slide_y = (1.0f - ease) * (h + 24.0f);
                else slide_x = (1.0f - ease) * (w + 24.0f);
            } else {
                if (m_desc.placement == ToastPlacement::BottomCenter) slide_y = (1.0f - ease) * 18.0f;
                else slide_x = (1.0f - ease) * 32.0f;
            }
            if (t < 1.0f) mark_needs_paint();
        }

        // 自动倒计时 (悬停时暂停，鼠标离开继续，悬停态不空转重绘)
        if (m_desc.duration_sec > 0.0f && !m_hovered) {
            m_elapsed_life += dt;
            if (m_elapsed_life >= m_desc.duration_sec) {
                begin_dismiss();
            }
            mark_needs_paint();
        }
    }

    if (m_pos_animating) {
        float diff = m_target_y - m_current_y;
        if (!MotionSettings::animations_enabled() || std::abs(diff) < 0.35f) {
            m_current_y = m_target_y;
            m_pos_animating = false;
        } else {
            float k = 1.0f - std::exp(-dt * 16.0f);
            m_current_y += diff * k;
            mark_needs_paint();
        }
        if (!m_is_os_popup) {
            Window* w_host = (m_host_window && Window::is_live_window(m_host_window) && !m_host_window->is_closed())
                ? m_host_window : Window::active_window();
            if (w_host && m_overlay_id != 0) {
                w_host->set_overlay_position(m_overlay_id, Vec2{std::round(m_current_x), std::round(m_current_y)});
            }
        }
    }

    // 独立 OS 浮窗模式：直接由系统窗口自身驱动屏幕边缘滑入/滑出与补位下沉，不开关 WS_EX_LAYERED 避免与 D3D12 交换链冲突
    if (m_is_os_popup) {
        const float px = std::round(m_current_x + slide_x);
        const float py = std::round(m_current_y + slide_y);
        if (!m_has_pushed_pos || px != m_last_pushed_x || py != m_last_pushed_y) {
            Window* w_host = (m_host_window && Window::is_live_window(m_host_window) && !m_host_window->is_closed())
                ? m_host_window : Window::active_window();
            if (w_host && m_overlay_id != 0) {
                w_host->set_overlay_position(m_overlay_id, Vec2{px, py});
                m_has_pushed_pos = true;
                m_last_pushed_x = px;
                m_last_pushed_y = py;
            }
        }
        slide_x = 0.0f;
        slide_y = 0.0f;
        alpha = 1.0f;
    }

    if (!m_style) {
        return;
    }

    ToastInteractiveState st{};
    st.is_hovered = m_hovered;
    st.is_close_hovered = m_close_hovered;
    st.is_action_hovered = m_action_hovered;
    st.is_closing = m_closing;
    st.is_os_popup = m_is_os_popup;
    st.alpha = alpha;
    st.slide_x = slide_x;
    st.slide_y = slide_y;
    st.remaining_fraction = (m_desc.duration_sec > 0.0f)
        ? std::clamp(1.0f - m_elapsed_life / m_desc.duration_sec, 0.0f, 1.0f)
        : 1.0f;

    const Theme& theme = ThemeContext::current();
    m_style->paint(ctx, size(), m_desc, st, theme, *this, m_hits);
}

void RenderToast::setup_behavior() {
    auto hit_close_or_action = [this](const PointerEvent& e, bool& is_close, bool& is_action) {
        Rect close_hit = e.is_touch() ? touch::expand_hit_rect(m_hits.close_rect, touch::kMinTargetSize) : m_hits.close_rect;
        Rect act_hit = (m_hits.action_rect.width() > 0.0f)
            ? (e.is_touch() ? touch::expand_hit_rect(m_hits.action_rect, touch::kMinTargetSize) : m_hits.action_rect)
            : Rect{};
        is_close = close_hit.contains(e.local_position);
        is_action = !is_close && (act_hit.width() > 0.0f && act_hit.contains(e.local_position));
    };

    m_tap.allow_pointer_predicate = [this, hit_close_or_action](const PointerEvent& e) {
        if (e.button != PointerButton::Primary) return false;
        bool is_close = false, is_action = false;
        hit_close_or_action(e, is_close, is_action);
        return is_close || is_action;
    };
    m_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
        m_hovered = true;
    };
    m_tap.on_tap = [this, hit_close_or_action](const PointerEvent& e) {
        m_arena_tap_active = false;
        m_hovered = false;
        bool is_close = false, is_action = false;
        hit_close_or_action(e, is_close, is_action);
        if (is_close) {
            begin_dismiss();
        } else if (is_action) {
            if (m_desc.on_action) m_desc.on_action();
            begin_dismiss();
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        m_hovered = false;
    };
    add_recognizer(&m_tap);

    auto config_swipe = [this](DragGestureRecognizer& drag, bool is_bottom_vertical) {
        drag.touch_only = true;
        drag.allow_pointer_predicate = [this, is_bottom_vertical](const PointerEvent& e) {
            if (e.button != PointerButton::Primary) return false;
            return (m_desc.placement == ToastPlacement::BottomCenter) == is_bottom_vertical;
        };
        drag.on_start = [this](const DragStartDetails& d) {
            m_arena_swipe_active = true;
            m_hovered = true;
            m_touch_swiping = true;
            m_touch_start = d.local_position;
            m_touch_dx = 0.0f;
            m_touch_dy = 0.0f;
        };
        drag.on_update = [this](const DragUpdateDetails& d) {
            if (!m_touch_swiping) return;
            m_touch_dx = d.local_position.x - m_touch_start.x;
            m_touch_dy = d.local_position.y - m_touch_start.y;
            mark_needs_paint();
        };
        drag.on_end = [this](const DragEndDetails& d) {
            m_arena_swipe_active = false;
            if (!m_touch_swiping) return;
            m_touch_swiping = false;
            m_hovered = false;
            const float dx = m_touch_dx;
            const float dy = m_touch_dy;
            m_touch_dx = 0.0f;
            m_touch_dy = 0.0f;
            bool dismiss = (m_desc.placement == ToastPlacement::BottomCenter)
                ? (dy > 36.0f || d.primary_velocity > touch::kSwipeVelocityPxSec)
                : (std::abs(dx) > size().x * 0.35f || std::abs(d.primary_velocity) > touch::kSwipeVelocityPxSec);
            if (dismiss) {
                begin_dismiss();
            } else {
                mark_needs_paint();
            }
        };
        drag.on_cancel = [this]() {
            m_arena_swipe_active = false;
            m_touch_swiping = false;
            m_touch_dx = 0.0f;
            m_touch_dy = 0.0f;
            m_hovered = false;
            mark_needs_paint();
        };
        add_recognizer(&drag);
    };
    config_swipe(m_h_swipe, false);
    config_swipe(m_v_swipe, true);

    on_pointer_hover = [this](PointerEvent& e) {
        m_hovered = true;
        bool ch = m_hits.close_rect.contains(e.local_position);
        bool ah = m_hits.action_rect.width() > 0.0f && m_hits.action_rect.contains(e.local_position);
        if (ch != m_close_hovered || ah != m_action_hovered) {
            m_close_hovered = ch;
            m_action_hovered = ah;
            mark_needs_paint();
        }
    };
    on_pointer_move = [this](PointerEvent& e) {
        if (m_arena_swipe_active) return;
        if (e.is_touch() && m_touch_swiping) {
            m_touch_dx = e.local_position.x - m_touch_start.x;
            m_touch_dy = e.local_position.y - m_touch_start.y;
            mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        m_hovered = false;
        m_close_hovered = false;
        m_action_hovered = false;
        mark_needs_paint();
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active || m_arena_swipe_active) return;
        if (e.button != PointerButton::Primary) return;
        Rect close_hit = e.is_touch() ? touch::expand_hit_rect(m_hits.close_rect, 40.0f) : m_hits.close_rect;
        Rect act_hit = (m_hits.action_rect.width() > 0.0f)
            ? (e.is_touch() ? touch::expand_hit_rect(m_hits.action_rect, 40.0f) : m_hits.action_rect)
            : Rect{};
        if (close_hit.contains(e.local_position)) {
            begin_dismiss();
            return;
        } else if (act_hit.width() > 0.0f && act_hit.contains(e.local_position)) {
            if (m_desc.on_action) m_desc.on_action();
            begin_dismiss();
            return;
        }
        if (e.is_touch()) {
            m_hovered = true;
            m_touch_swiping = true;
            m_touch_start = e.local_position;
            m_touch_dx = 0.0f;
            m_touch_dy = 0.0f;
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active || m_arena_swipe_active) return;
        if (e.is_touch() && m_touch_swiping) {
            m_touch_swiping = false;
            m_hovered = false;
            float dx = e.local_position.x - m_touch_start.x;
            float dy = e.local_position.y - m_touch_start.y;
            m_touch_dx = 0.0f;
            m_touch_dy = 0.0f;
            bool dismiss = (m_desc.placement == ToastPlacement::BottomCenter)
                ? (dy > 36.0f)
                : (std::abs(dx) > size().x * 0.35f);
            if (dismiss) {
                begin_dismiss();
            } else {
                mark_needs_paint();
            }
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_arena_swipe_active = false;
        m_touch_swiping = false;
        m_touch_dx = 0.0f;
        m_touch_dy = 0.0f;
        m_hovered = false;
        m_close_hovered = false;
        m_action_hovered = false;
        mark_needs_paint();
    };
}

} // namespace ktui
