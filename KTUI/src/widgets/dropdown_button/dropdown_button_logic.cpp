#include <ktui/widgets/dropdown_button/dropdown_button_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderDropDownButton::handle_input_message(const InputMessage& msg) {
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

void RenderDropDownButton::update_content_padding() {
    if (!m_btn) return;
    const bool icon_only = m_btn->text().empty() && !m_btn->child_box();
    if (!m_style) {
        m_style = StyleRegistry::create<IDropDownButtonStyle, FluentDropDownButtonStyle>();
    }
    m_btn->set_custom_padding(m_style->content_padding(icon_only));
}

void RenderDropDownButton::set_props(std::string text, std::string svg_path, std::vector<MenuFlyoutItem> items, bool disabled) {
    m_items = std::move(items);
    m_disabled = disabled;
    if (disabled) m_popup.close();
    if (m_btn) {
        m_btn->set_text(std::move(text));
        m_btn->set_svg_path(std::move(svg_path));
        m_btn->set_disabled(disabled);
        update_content_padding();
    }
    mark_needs_layout();
}

void RenderDropDownButton::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IDropDownButtonStyle, FluentDropDownButtonStyle>();
    }
    if (m_btn) {
        update_content_padding();
        m_btn->layout(m_constraints, true);
        const bool icon_only = m_btn->text().empty() && !m_btn->child_box();
        const float min_w = m_style->min_width(icon_only);
        const float w = std::max(min_w, m_btn->size().x);
        const float h = m_btn->size().y;
        const Vec2 final_sz = m_constraints.constrain(Vec2{w, h});
        m_btn->layout(BoxConstraints::tight(final_sz), false);
        m_btn->set_offset(Vec2{0.0f, 0.0f});
        set_size(final_sz);
    } else {
        set_size(m_constraints.constrain(Vec2{64.0f, 32.0f}));
    }
}

void RenderDropDownButton::paint(PaintContext& ctx) {
    if (!m_btn) return;
    if (!m_style) {
        m_style = StyleRegistry::create<IDropDownButtonStyle, FluentDropDownButtonStyle>();
    }
    {
        PaintContext::OffsetScope scope(ctx, m_btn->offset());
        m_btn->paint(ctx);
    }
    const Color fg = m_btn->resolve_current_style().text;
    const bool icon_only = m_btn->text().empty() && !m_btn->child_box();
    m_style->paint_chevron(ctx, bounds(), fg, icon_only,
                           m_btn->state().is_pressed || m_menu_open,
                           ThemeContext::current());
}

void RenderDropDownButton::open_menu() {
    if (m_disabled) return;
    const auto now = std::chrono::steady_clock::now();
    if (m_last_dismiss.time_since_epoch().count() != 0 &&
        std::chrono::duration<float>(now - m_last_dismiss).count() < 0.06f) {
        return;
    }
    const std::vector<MenuFlyoutItem> active_items = m_items_builder ? m_items_builder() : m_items;
    if (active_items.empty()) return;
    if (Window* win = Window::for_node(this)) {
        Vec2 anchor = global_offset();
        anchor.y += win->window_origin_y_for_node(this) + size().y + 4.0f;
        m_menu_open = true;
        if (m_btn) m_btn->set_forced_pressed(true);
        const MountedBoxRef<RenderDropDownButton> self(this);
        const uint64_t id = MenuFlyout::show_at(active_items, anchor, [self]() {
            auto* btn = self.get();
            if (!btn) return;
            btn->m_popup.reset_tracking();
            btn->m_menu_open = false;
            btn->m_last_dismiss = std::chrono::steady_clock::now();
            if (btn->m_btn) btn->m_btn->set_forced_pressed(false);
            btn->mark_needs_paint();
        }, nullptr, nullptr, PopupPresentationMode::Auto, win);
        m_popup.attach_external(win, id);
    }
}

InputMessageResult RenderSplitButton::handle_input_message(const InputMessage& msg) {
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

void RenderSplitButton::set_props(std::string text, std::string svg_path, bool accent,
                                  std::vector<MenuFlyoutItem> items, bool disabled, Fn<void()> on_click) {
    m_accent = accent;
    m_items = std::move(items);
    m_disabled = disabled;
    if (disabled) m_popup.close();
    m_on_click = std::move(on_click);

    const ButtonVariant v = accent ? ButtonVariant::Accent : ButtonVariant::Standard;
    if (m_main_btn) {
        m_main_btn->set_text(std::move(text));
        m_main_btn->set_svg_path(std::move(svg_path));
        m_main_btn->set_variant(v);
        m_main_btn->set_disabled(disabled);
    }
    if (m_drop_btn) {
        m_drop_btn->set_variant(v);
        m_drop_btn->set_disabled(disabled);
    }
    mark_needs_layout();
}

void RenderSplitButton::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<ISplitButtonStyle, FluentSplitButtonStyle>();
    }
    const float drop_w = m_style->drop_width();
    float h = 32.0f;
    float main_w = 34.0f;
    if (m_main_btn) {
        const float max_main_w = std::isfinite(m_constraints.max_width)
            ? std::max(0.0f, m_constraints.max_width - drop_w)
            : 1000.0f;
        const float max_h = std::isfinite(m_constraints.max_height)
            ? m_constraints.max_height
            : 1000.0f;
        m_main_btn->layout(BoxConstraints::loose(Vec2{max_main_w, max_h}), true);
        main_w = std::max(34.0f, m_main_btn->size().x);
        h = m_main_btn->size().y;
    }
    const Vec2 total = m_constraints.constrain(Vec2{main_w + drop_w, h});
    set_size(total);

    const float left_w = std::max(0.0f, total.x - drop_w);
    if (m_main_btn) {
        m_main_btn->layout(BoxConstraints::tight(Vec2{left_w, total.y}), false);
        m_main_btn->set_offset(Vec2{0.0f, 0.0f});
    }
    if (m_drop_btn) {
        m_drop_btn->layout(BoxConstraints::tight(Vec2{drop_w, total.y}), false);
        m_drop_btn->set_offset(Vec2{left_w, 0.0f});
    }
}

void RenderSplitButton::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<ISplitButtonStyle, FluentSplitButtonStyle>();
    }
    const float drop_w = m_style->drop_width();
    const float split_x = std::round(std::max(0.0f, size().x - drop_w));

    if (m_main_btn) {
        PaintContext::OffsetScope scope(ctx, m_main_btn->offset());
        m_main_btn->paint(ctx);
    }
    if (m_drop_btn) {
        PaintContext::OffsetScope scope(ctx, m_drop_btn->offset());
        m_drop_btn->paint(ctx);
    }

    const auto main_style = m_main_btn ? m_main_btn->resolve_current_style() : ResolvedButtonStyle{};
    const Color drop_fg = m_drop_btn ? m_drop_btn->resolve_current_style().text : Color::white();
    const bool any_pressed = (m_main_btn && m_main_btn->state().is_pressed) ||
                             (m_drop_btn && m_drop_btn->state().is_pressed) || m_menu_open;
    const bool drop_pressed_or_open = (m_drop_btn && m_drop_btn->state().is_pressed) || m_menu_open;

    m_style->paint_chrome(ctx, bounds(), split_x, main_style, drop_fg,
                          m_accent, m_disabled, any_pressed, drop_pressed_or_open,
                          ThemeContext::current());
}

bool RenderSplitButton::hit_test_touch(HitTestResult& result, PointF position) {
    if (!touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
        return false;
    }
    const float dw = m_style ? m_style->drop_width() : 30.0f;
    const float drop_w = std::max(dw, touch::kMinTargetSize);
    const float split_x = std::max(0.0f, size().x - drop_w);
    auto& target = (position.x >= split_x) ? m_drop_btn : m_main_btn;
    if (target) {
        result.add(target.get(), position - target->offset());
    }
    result.add(this, position);
    return true;
}

void RenderSplitButton::set_visual_polish(std::optional<bool> pointer_reveal, bool tactile_press) {
    if (m_main_btn) {
        m_main_btn->set_pointer_reveal_enabled(pointer_reveal);
        m_main_btn->set_tactile_press(tactile_press);
    }
    if (m_drop_btn) {
        m_drop_btn->set_pointer_reveal_enabled(pointer_reveal);
        m_drop_btn->set_tactile_press(tactile_press);
    }
}

void RenderSplitButton::open_menu() {
    if (m_disabled) return;
    const auto now = std::chrono::steady_clock::now();
    if (m_last_dismiss.time_since_epoch().count() != 0 &&
        std::chrono::duration<float>(now - m_last_dismiss).count() < 0.06f) {
        return;
    }
    const std::vector<MenuFlyoutItem> active_items = m_items_builder ? m_items_builder() : m_items;
    if (active_items.empty()) return;
    if (Window* win = Window::for_node(this)) {
        Vec2 anchor = global_offset();
        anchor.y += win->window_origin_y_for_node(this) + size().y + 4.0f;
        m_menu_open = true;
        if (m_drop_btn) m_drop_btn->set_forced_pressed(true);
        const MountedBoxRef<RenderSplitButton> self(this);
        const uint64_t id = MenuFlyout::show_at(active_items, anchor, [self]() {
            auto* btn = self.get();
            if (!btn) return;
            btn->m_popup.reset_tracking();
            btn->m_menu_open = false;
            btn->m_last_dismiss = std::chrono::steady_clock::now();
            if (btn->m_drop_btn) btn->m_drop_btn->set_forced_pressed(false);
            btn->mark_needs_paint();
        }, nullptr, nullptr, PopupPresentationMode::Auto, win);
        m_popup.attach_external(win, id);
    }
}

} // namespace ktui
