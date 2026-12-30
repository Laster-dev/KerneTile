#include <ktui/widgets/breadcrumb_bar/breadcrumb_bar_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderBreadcrumbBar::handle_input_message(const InputMessage& msg) {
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

void RenderBreadcrumbBar::set_properties(std::vector<BreadcrumbItem> items,
                                         float font_size,
                                         Fn<void(size_t, const BreadcrumbItem&)> on_item_clicked,
                                         Fn<void(size_t, const std::string&)> on_sibling_selected) {
    if (m_items != items || std::abs(m_style_config.font_size - font_size) > 0.001f) {
        m_items = std::move(items);
        m_style_config.font_size = font_size;
        m_hovered_slot = -1;
        m_hovered_chev = false;
        m_pressed_slot = -1;
        m_pressed_chev = false;
        mark_needs_layout();
    }
    m_on_item_clicked = std::move(on_item_clicked);
    m_on_sibling_selected = std::move(on_sibling_selected);
}

void RenderBreadcrumbBar::set_items_value(const std::vector<BreadcrumbItem>& items) {
    if (m_items != items) {
        m_items = items;
        m_hovered_slot = -1;
        m_hovered_chev = false;
        m_pressed_slot = -1;
        m_pressed_chev = false;
        mark_needs_layout();
    }
}

void RenderBreadcrumbBar::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IBreadcrumbBarStyle, FluentBreadcrumbBarStyle>();
    }
    auto res = m_style->layout(m_items, m_style_config, m_constraints);
    m_slots = std::move(res.slots);
    m_collapsed_count = res.collapsed_count;
    set_size(res.size);
}

void RenderBreadcrumbBar::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<IBreadcrumbBarStyle, FluentBreadcrumbBarStyle>();
    }
    BreadcrumbBarInteractiveState state{
        .hovered_slot = m_hovered_slot,
        .hovered_chev = m_hovered_chev,
        .pressed_slot = m_pressed_slot,
        .pressed_chev = m_pressed_chev
    };
    m_style->paint(ctx, size(), m_items, m_slots, state, m_style_config, ThemeContext::current());
}

void RenderBreadcrumbBar::open_collapsed_menu(const Rect& ell_rect) {
    Window* win = Window::for_node(this);
    if (!win || m_collapsed_count == 0) return;

    const MountedBoxRef<RenderBreadcrumbBar> self(this);
    std::vector<MenuFlyoutItem> menu_items;
    for (size_t i = 0; i < m_collapsed_count && i < m_items.size(); ++i) {
        const auto& item = m_items[i];
        size_t idx = i;
        menu_items.push_back(MenuFlyoutItem(item.label())
            .svg_path(item.svg_path())
            .on_click([self, idx]() {
                auto* bar = self.get();
                if (!bar) return;
                if (idx < bar->m_items.size() && bar->m_on_item_clicked) {
                    bar->m_on_item_clicked(idx, bar->m_items[idx]);
                }
            }));
    }

    Vec2 g = global_offset();
    g.y += win->window_origin_y_for_node(this);
    m_popup.close();
    m_popup.attach_external(win, MenuFlyout::show_at(
        menu_items, Vec2{g.x + ell_rect.min_x, g.y + size().y + 4.0f},
        [self]() { if (auto* bar = self.get()) bar->m_popup.reset_tracking(); },
        nullptr, nullptr, PopupPresentationMode::Auto, win));
}

void RenderBreadcrumbBar::open_sibling_menu(size_t item_idx, const Rect& anchor) {
    Window* win = Window::for_node(this);
    if (!win || item_idx >= m_items.size()) return;
    const auto& sibs = m_items[item_idx].siblings();
    if (sibs.empty()) return;

    const MountedBoxRef<RenderBreadcrumbBar> self(this);
    std::vector<MenuFlyoutItem> menu_items;
    menu_items.reserve(sibs.size());
    for (const auto& sib : sibs) {
        bool is_cur = (sib == m_items[item_idx].label());
        std::string chosen = sib;
        menu_items.push_back(MenuFlyoutItem(is_cur ? ("✓ " + sib) : sib)
            .on_click([self, item_idx, chosen]() {
                auto* bar = self.get();
                if (!bar || item_idx >= bar->m_items.size()) return;
                bar->m_items[item_idx].id(chosen).label(chosen);
                if (item_idx + 1 < bar->m_items.size()) bar->m_items.resize(item_idx + 1);
                bar->mark_needs_layout();
                bar->mark_needs_paint();
                if (bar->m_on_sibling_selected) bar->m_on_sibling_selected(item_idx, chosen);
            }));
    }

    Vec2 g = global_offset();
    g.y += win->window_origin_y_for_node(this);
    m_popup.close();
    m_popup.attach_external(win, MenuFlyout::show_at(
        menu_items, Vec2{g.x + anchor.min_x, g.y + size().y + 4.0f},
        [self]() { if (auto* bar = self.get()) bar->m_popup.reset_tracking(); },
        nullptr, nullptr, PopupPresentationMode::Auto, win));
}

void RenderBreadcrumbBar::hit_test_slot(PointF p, int& out_slot, bool& out_chev) const noexcept {
    out_slot = -1;
    out_chev = false;
    for (size_t i = 0; i < m_slots.size(); ++i) {
        if (m_slots[i].rect.contains(p)) {
            out_slot = static_cast<int>(i);
            out_chev = false;
            return;
        }
        if (!m_slots[i].chev_rect.is_empty() && m_slots[i].chev_rect.contains(p)) {
            if (!m_slots[i].is_ellipsis && m_slots[i].item_idx < m_items.size() &&
                !m_items[m_slots[i].item_idx].siblings().empty()) {
                out_slot = static_cast<int>(i);
                out_chev = true;
                return;
            }
        }
    }
}

void RenderBreadcrumbBar::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (e.button != PointerButton::Primary) return false;
        int hs = -1;
        bool hc = false;
        hit_test_slot(e.local_position, hs, hc);
        if (hs < 0) return false;
        const auto& slot = m_slots[static_cast<size_t>(hs)];
        return hc || slot.is_ellipsis || slot.item_idx + 1 < m_items.size();
    };
    m_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        int hs = -1;
        bool hc = false;
        hit_test_slot(e.local_position, hs, hc);
        if (hs >= 0) {
            m_pressed_slot = hs;
            m_pressed_chev = hc;
            mark_needs_paint();
        }
    };
    m_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        int ps = m_pressed_slot;
        bool pc = m_pressed_chev;
        m_pressed_slot = -1;
        m_pressed_chev = false;
        if (e.is_touch()) {
            m_hovered_slot = -1;
            m_hovered_chev = false;
        }
        int hs = -1;
        bool hc = false;
        hit_test_slot(e.local_position, hs, hc);
        if (ps >= 0 && hs == ps && hc == pc && ps < static_cast<int>(m_slots.size())) {
            const auto& slot = m_slots[static_cast<size_t>(ps)];
            if (pc) {
                open_sibling_menu(slot.item_idx, slot.chev_rect);
            } else if (slot.is_ellipsis) {
                open_collapsed_menu(slot.rect);
            } else if (slot.item_idx < m_items.size() && m_on_item_clicked) {
                m_on_item_clicked(slot.item_idx, m_items[slot.item_idx]);
            }
        }
        mark_needs_paint();
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed_slot != -1) {
            m_pressed_slot = -1;
            m_pressed_chev = false;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_hover = [this](PointerEvent& e) {
        int hs = -1;
        bool hc = false;
        hit_test_slot(e.local_position, hs, hc);
        if (hs >= 0 && !hc && !m_slots[static_cast<size_t>(hs)].is_ellipsis &&
            m_slots[static_cast<size_t>(hs)].item_idx + 1 == m_items.size()) {
            hs = -1;
        }
        if (hs != m_hovered_slot || hc != m_hovered_chev) {
            m_hovered_slot = hs;
            m_hovered_chev = hc;
            cursor_shape = (hs >= 0) ? CursorShape::PointingHand : CursorShape::Defer;
            mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_hovered_slot != -1 || m_pressed_slot != -1) {
            m_hovered_slot = -1;
            m_hovered_chev = false;
            m_pressed_slot = -1;
            m_pressed_chev = false;
            cursor_shape = CursorShape::Arrow;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (e.button != PointerButton::Primary) return;
        int hs = -1;
        bool hc = false;
        hit_test_slot(e.local_position, hs, hc);
        if (hs >= 0) {
            const auto& slot = m_slots[static_cast<size_t>(hs)];
            if (hc || slot.is_ellipsis || slot.item_idx + 1 < m_items.size()) {
                m_pressed_slot = hs;
                m_pressed_chev = hc;
                mark_needs_paint();
            }
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        int ps = m_pressed_slot;
        bool pc = m_pressed_chev;
        m_pressed_slot = -1;
        m_pressed_chev = false;
        int hs = -1;
        bool hc = false;
        hit_test_slot(e.local_position, hs, hc);
        if (ps >= 0 && hs == ps && hc == pc && ps < static_cast<int>(m_slots.size())) {
            const auto& slot = m_slots[static_cast<size_t>(ps)];
            if (pc) {
                open_sibling_menu(slot.item_idx, slot.chev_rect);
            } else if (slot.is_ellipsis) {
                open_collapsed_menu(slot.rect);
            } else if (slot.item_idx < m_items.size() && m_on_item_clicked) {
                m_on_item_clicked(slot.item_idx, m_items[slot.item_idx]);
            }
        }
        mark_needs_paint();
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_hovered_slot = -1;
        m_hovered_chev = false;
        m_pressed_slot = -1;
        m_pressed_chev = false;
        cursor_shape = CursorShape::Arrow;
        mark_needs_paint();
    };
}

} // namespace ktui
