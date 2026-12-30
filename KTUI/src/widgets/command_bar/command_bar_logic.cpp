#include <ktui/widgets/command_bar/command_bar_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderCommandBar::handle_input_message(const InputMessage& msg) {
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

void RenderCommandBar::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<ICommandBarStyle, FluentCommandBarStyle>();
    }
    m_layout = m_style->layout(m_content_text, m_primary, m_secondary, m_style_config, m_constraints);
    set_size(m_layout.size);
}

void RenderCommandBar::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<ICommandBarStyle, FluentCommandBarStyle>();
    }
    CommandBarInteractiveState state{
        .hovered_slot = m_hovered_slot,
        .pressed_slot = m_pressed_slot,
        .overflow_open = m_overflow_open,
        .pointer_active = m_pointer_active,
        .pointer_local_pos = m_pointer_pos
    };
    m_style->paint(ctx, size(), m_content_text, m_primary, m_layout, state, m_style_config, ThemeContext::current());
}

void RenderCommandBar::open_overflow_menu(const Rect& more_rect) {
    Window* win = Window::for_node(this);
    if (!win) return;

    const MountedBoxRef<RenderCommandBar> self(this);
    std::vector<MenuFlyoutItem> items;
    for (size_t i = m_layout.visible_primary_count; i < m_primary.size(); ++i) {
        const auto& p = m_primary[i];
        if (p.is_separator()) {
            items.push_back(MenuFlyoutItem::separator());
        } else {
            size_t idx = i;
            items.push_back(MenuFlyoutItem(p.label())
                .shortcut(p.shortcut())
                .svg_path(p.svg_path())
                .disabled(p.disabled())
                .is_checkable(p.is_toggle())
                .checked(p.checked())
                .on_click([self, idx]() {
                    auto* bar = self.get();
                    if (!bar) return;
                    if (idx < bar->m_primary.size()) bar->trigger_primary_item(idx);
                }));
        }
    }
    if (!items.empty() && !m_secondary.empty()) {
        items.push_back(MenuFlyoutItem::separator());
    }
    for (size_t i = 0; i < m_secondary.size(); ++i) {
        const auto& s = m_secondary[i];
        if (s.is_separator()) {
            items.push_back(MenuFlyoutItem::separator());
        } else {
            size_t si = i;
            items.push_back(MenuFlyoutItem(s.label())
                .shortcut(s.shortcut())
                .svg_path(s.svg_path())
                .disabled(s.disabled())
                .is_checkable(s.is_toggle())
                .checked(s.checked())
                .on_click([self, si]() {
                    auto* bar = self.get();
                    if (!bar || si >= bar->m_secondary.size()) return;
                    auto& sec = bar->m_secondary[si];
                    if (sec.disabled() || sec.is_separator()) return;
                    Fn<void(bool)> toggle_cb;
                    Fn<void()> click_cb = sec.on_click();
                    bool next_checked = sec.checked();
                    if (sec.is_toggle()) {
                        next_checked = !sec.checked();
                        sec.checked(next_checked);
                        toggle_cb = sec.on_toggle();
                        bar->mark_needs_paint();
                    }
                    if (toggle_cb) toggle_cb(next_checked);
                    if (click_cb) click_cb();
                }));
        }
    }
    if (items.empty()) return;

    Vec2 g = global_offset();
    g.y += win->window_origin_y_for_node(this);
    Vec2 anchor{g.x + more_rect.max_x - 190.0f, g.y + size().y + 4.0f};
    m_popup.close();
    m_overflow_open = true;
    mark_needs_paint();
    uint64_t overlay_id = MenuFlyout::show_at(items, anchor, [self]() {
        auto* bar = self.get();
        if (!bar) return;
        bar->m_popup.reset_tracking();
        bar->m_overflow_open = false;
        bar->mark_needs_paint();
    }, nullptr, nullptr, PopupPresentationMode::Auto, win);
    if (overlay_id != 0) {
        m_popup.attach_external(win, overlay_id);
    } else {
        m_overflow_open = false;
    }
}

void RenderCommandBar::trigger_primary_item(size_t idx) {
    if (idx >= m_primary.size()) return;
    auto& item = m_primary[idx];
    if (item.disabled() || item.is_separator()) return;
    Fn<void(bool)> toggle_cb;
    Fn<void()> click_cb = item.on_click();
    bool next_checked = item.checked();
    if (item.is_toggle()) {
        next_checked = !item.checked();
        item.checked(next_checked);
        toggle_cb = item.on_toggle();
        mark_needs_paint();
    }
    if (toggle_cb) toggle_cb(next_checked);
    if (click_cb) click_cb();
}

void RenderCommandBar::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        return e.button == PointerButton::Primary && hit_test_slot(e.local_position) >= 0;
    };
    m_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        m_pressed_slot = hit_test_slot(e.local_position);
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        int ps = m_pressed_slot;
        m_pressed_slot = -1;
        if (e.is_touch()) {
            m_hovered_slot = -1;
            m_pointer_active = false;
        }
        if (ps >= 0 && hit_test_slot(e.local_position) == ps && ps < static_cast<int>(m_layout.slots.size())) {
            const auto& slot = m_layout.slots[static_cast<size_t>(ps)];
            if (slot.is_more) {
                open_overflow_menu(slot.rect);
            } else {
                trigger_primary_item(slot.primary_idx);
            }
        }
        mark_needs_paint();
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed_slot != -1) {
            m_pressed_slot = -1;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_hover = [this](PointerEvent& e) {
        int hs = hit_test_slot(e.local_position);
        bool need_paint = false;
        if (hs >= 0 &&
            e.device_kind != PointerDeviceKind::Touch &&
            ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal)) {
            m_pointer_pos = e.local_position;
            m_pointer_active = true;
            need_paint = true;
        } else if (m_pointer_active) {
            m_pointer_active = false;
            need_paint = true;
        }
        if (hs != m_hovered_slot) {
            m_hovered_slot = hs;
            cursor_shape = (hs >= 0) ? CursorShape::PointingHand : CursorShape::Defer;
            need_paint = true;
        }
        if (need_paint) mark_needs_paint();
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_hovered_slot != -1 || m_pressed_slot != -1 || m_pointer_active) {
            m_hovered_slot = -1;
            m_pressed_slot = -1;
            m_pointer_active = false;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (e.button != PointerButton::Primary) return;
        int hs = hit_test_slot(e.local_position);
        if (hs >= 0) {
            m_pressed_slot = hs;
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        int ps = m_pressed_slot;
        m_pressed_slot = -1;
        if (ps >= 0 && hit_test_slot(e.local_position) == ps && ps < static_cast<int>(m_layout.slots.size())) {
            const auto& slot = m_layout.slots[static_cast<size_t>(ps)];
            if (slot.is_more) {
                open_overflow_menu(slot.rect);
            } else {
                trigger_primary_item(slot.primary_idx);
            }
        }
        mark_needs_paint();
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_hovered_slot != -1 || m_pressed_slot != -1 || m_pointer_active) {
            m_hovered_slot = -1;
            m_pressed_slot = -1;
            m_pointer_active = false;
            cursor_shape = CursorShape::Arrow;
            mark_needs_paint();
        }
    };
}

} // namespace ktui
