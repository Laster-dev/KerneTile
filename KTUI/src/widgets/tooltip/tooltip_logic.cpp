#include <ktui/widgets/tooltip/tooltip_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderTooltipPopup::handle_input_message(const InputMessage& msg) {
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

void RenderTooltipPopup::paint(PaintContext& ctx) {
    auto st = m_surface.tick(0.11f);
    if (st.animating) mark_needs_paint();

    const Theme& theme = ThemeContext::current();
    const auto resolved_style = TooltipStyleResolver::resolve(theme);
    const float alpha = st.alpha;
    Rect r = Rect::from_xywh(0.0f, 0.0f, size().x, size().y);

    ctx.draw_elevation_shadow(r, 4.0f, theme.is_dark, 14.0f, alpha);
    Color bg = theme.colors.flyout_surface;
    bg.a *= alpha;
    Color stroke = theme.colors.flyout_stroke;
    stroke.a *= alpha;
    Color fg = resolved_style.text_primary;
    fg.a *= alpha;

    ctx.draw_backdrop_blur(r, bg, 4.0f, 32.0f);
    ctx.draw_rect(r, stroke, 4.0f, 1.0f);

    const float content_w = std::max(12.0f, size().x - 20.0f);
    const auto lines = TextMeasure::wrap_lines(m_text, kFontSize, content_w);
    ctx.push_clip(Rect::from_xywh(8.0f, 2.0f, std::max(0.0f, size().x - 16.0f), std::max(0.0f, size().y - 4.0f)), 0.0f);
    if (lines.size() <= 1u) {
        Vec2 ts = TextMeasure::measure(m_text, kFontSize);
        ctx.draw_text(m_text, PointF{10.0f, std::round((size().y - ts.y) * 0.5f)}, kFontSize, fg);
    } else {
        float single_h = 15.0f;
        for (const auto& line : lines) {
            single_h = std::max(single_h, TextMeasure::measure(line, kFontSize).y);
        }
        const float line_h = std::max(16.0f, std::ceil(single_h * 1.15f));
        const float total_h = static_cast<float>(lines.size()) * line_h;
        float y = std::round((size().y - total_h) * 0.5f);
        for (const auto& line : lines) {
            if (!line.empty()) {
                ctx.draw_text(line, PointF{10.0f, std::round(y)}, kFontSize, fg);
            }
            y += line_h;
        }
    }
    ctx.pop_clip();
}

InputMessageResult RenderTooltipArea::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack:
            if (msg.back_phase == SystemBackPhase::Commit && is_tooltip_open()) {
                dismiss();
                return InputMessageResult::Handled;
            }
            return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderTooltipArea::paint(PaintContext& ctx) {
    if ((m_hovered || m_touch_pressing) && !m_text.empty() && !m_popup_handle.is_open()) {
        double elapsed = FrameClock::global().frame_time_sec() - m_hover_start_sec;
        double delay = m_touch_pressing ? static_cast<double>(touch::kLongPressSec) : static_cast<double>(m_delay_sec);
        if (elapsed >= delay) {
            show_tooltip();
        } else {
            mark_needs_paint();
        }
    }
    if (m_child) {
        PaintContext::OffsetScope scope(ctx, m_child->offset());
        m_child->paint(ctx);
    }
}

void RenderTooltipArea::show_tooltip() {
    if (m_text.empty() || m_popup_handle.is_open()) return;
    Window* win = Window::active_window();
    if (!win) return;

    auto popup = make_render_node<RenderTooltipPopup>(m_text);
    Vec2 sz = popup->compute_ideal_size();
    Vec2 g = global_offset();
    float th = win->titlebar_height();
    const bool use_os = win->should_use_os_popup(m_popup_mode);
    const Rect bounds = use_os
        ? win->monitor_work_area_in_window_coords()
        : Rect::from_xywh(0.0f, th, win->size().x, std::max(0.0f, win->size().y - th));

    // 默认居中显示在目标控件正上方，顶部空间不足时自动翻转至正下方
    float gx = g.x + (size().x - sz.x) * 0.5f;
    gx = std::clamp(gx, bounds.min_x + 6.0f, std::max(bounds.min_x + 6.0f, bounds.max_x - sz.x - 6.0f));
    float gy = g.y + th - sz.y - 6.0f;
    if (gy < bounds.min_y + 6.0f) {
        gy = g.y + th + size().y + 6.0f;
    }
    gy = std::clamp(gy, bounds.min_y + 6.0f, std::max(bounds.min_y + 6.0f, bounds.max_y - sz.y - 6.0f));

    OverlayEntry entry;
    entry.content = popup;
    entry.global_pos = Vec2{std::round(gx), std::round(gy)};
    entry.size = sz;
    entry.dismiss_on_outside_click = false;
    entry.is_modal = false;
    entry.allow_os_popup = true;
    entry.presentation_mode = m_popup_mode;

    m_popup = popup;
    if (!m_popup_handle.open(*win, std::move(entry))) {
        m_popup.reset();
    }
}

void RenderTooltipArea::sync_open_tooltip() {
    if (!m_popup_handle.is_open()) return;
    auto popup = m_popup.lock();
    if (!popup) return;
    popup->set_text(m_text);
    Window* win = Window::active_window();
    if (!win) return;
    Vec2 sz = popup->compute_ideal_size();
    Vec2 g = global_offset();
    float th = win->titlebar_height();
    const bool use_os = win->should_use_os_popup(m_popup_mode);
    const Rect bounds = use_os
        ? win->monitor_work_area_in_window_coords()
        : Rect::from_xywh(0.0f, th, win->size().x, std::max(0.0f, win->size().y - th));
    float gx = std::clamp(g.x + (size().x - sz.x) * 0.5f,
                          bounds.min_x + 6.0f, std::max(bounds.min_x + 6.0f, bounds.max_x - sz.x - 6.0f));
    float gy = g.y + th - sz.y - 6.0f;
    if (gy < bounds.min_y + 6.0f) gy = g.y + th + size().y + 6.0f;
    gy = std::clamp(gy, bounds.min_y + 6.0f, std::max(bounds.min_y + 6.0f, bounds.max_y - sz.y - 6.0f));
    win->set_overlay_size(m_popup_handle.id(), sz);
    win->set_overlay_position(m_popup_handle.id(), Vec2{std::round(gx), std::round(gy)});
}

void RenderTooltipArea::setup_behavior() {
    m_touch_long_press.touch_only = true;
    m_touch_long_press.on_long_press_start = [this](const PointerEvent&) {
        if (!m_text.empty()) {
            m_hovered = false;
            show_tooltip();
            mark_needs_paint();
        }
    };
    m_touch_long_press.on_long_press_end = [this](const PointerEvent&) {
        dismiss();
    };
    add_recognizer(&m_touch_long_press);

    on_pointer_enter = [this](PointerEvent& e) {
        if (!e.is_touch() && !m_text.empty()) {
            m_hovered = true;
            m_hover_start_sec = FrameClock::global().frame_time_sec();
            mark_needs_paint();
        }
    };
    on_pointer_hover = [this](PointerEvent& e) {
        if (!e.is_touch() && !m_hovered && !m_text.empty()) {
            m_hovered = true;
            m_hover_start_sec = FrameClock::global().frame_time_sec();
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (!e.is_touch()) {
            dismiss();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        dismiss();
    };
    on_pointer_cancel = [this](PointerEvent&) {
        dismiss();
    };
}

} // namespace ktui
