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
    const bool has_text = !m_btn->text().empty();
    const bool has_child = (m_btn->child_box() != nullptr);
    if (!has_text && !has_child) {
        // 仅图标模式：紧凑左边距 + 为右侧下拉箭头留出 26px 空间
        m_btn->set_custom_padding(EdgeInsets{5.0f, 26.0f, 5.0f, 10.0f});
    } else {
        m_btn->set_custom_padding(EdgeInsets{5.0f, 28.0f, 5.0f, 12.0f});
    }
}

void RenderDropDownButton::set_props(std::string text, std::string svg_path, std::vector<MenuFlyoutItem> items, bool disabled) {
    m_items = std::move(items);
    m_disabled = disabled;
    if (m_btn) {
        m_btn->set_text(std::move(text));
        m_btn->set_svg_path(std::move(svg_path));
        m_btn->set_disabled(disabled);
        update_content_padding();
    }
    mark_needs_layout();
}

void RenderDropDownButton::perform_layout() {
    if (m_btn) {
        update_content_padding();
        m_btn->layout(m_constraints, true);
        const bool icon_only = m_btn->text().empty() && !m_btn->child_box();
        const float min_w = icon_only ? 48.0f : 64.0f;
        float w = std::max(min_w, m_btn->size().x);
        float h = m_btn->size().y;
        Vec2 final_sz = m_constraints.constrain(Vec2{w, h});
        m_btn->layout(BoxConstraints::tight(final_sz), false);
        m_btn->set_offset(Vec2{0.0f, 0.0f});
        set_size(final_sz);
    } else {
        set_size(m_constraints.constrain(Vec2{64.0f, 32.0f}));
    }
}

void RenderDropDownButton::paint(PaintContext& ctx) {
    if (!m_btn) return;
    {
        PaintContext::OffsetScope scope(ctx, m_btn->offset());
        m_btn->paint(ctx);
    }
    // 右侧精致 V 形下拉箭头 (颜色与 RenderButton 当前文本色完全同步)
    Color fg = m_btn->resolve_current_style().text;
    const bool icon_only = m_btn->text().empty() && !m_btn->child_box();
    float cx = std::round(size().x - (icon_only ? 13.5f : 14.5f));
    float cy = std::round(size().y * 0.5f) + ((m_btn->state().is_pressed || m_menu_open) ? 1.0f : 0.0f);
    ctx.draw_line(PointF{cx - 3.6f, cy - 1.8f}, PointF{cx, cy + 1.8f}, fg, 1.25f);
    ctx.draw_line(PointF{cx, cy + 1.8f}, PointF{cx + 3.6f, cy - 1.8f}, fg, 1.25f);
}

void RenderDropDownButton::open_menu() {
    if (m_disabled) return;
    auto now = std::chrono::steady_clock::now();
    if (m_last_dismiss.time_since_epoch().count() != 0 &&
        std::chrono::duration<float>(now - m_last_dismiss).count() < 0.06f) {
        return;
    }
    std::vector<MenuFlyoutItem> active_items = m_items_builder ? m_items_builder() : m_items;
    if (active_items.empty()) return;
    if (Window* win = Window::active_window()) {
        Vec2 anchor = global_offset();
        anchor.y += win->titlebar_height() + size().y + 4.0f;
        m_menu_open = true;
        if (m_btn) m_btn->set_forced_pressed(true);
        auto alive = alive_token();
        uint64_t id = MenuFlyout::show_at(active_items, anchor, [this, alive]() {
            if (auto g = alive.lock(); !g || !*g) return;
            m_popup.reset_tracking();
            m_menu_open = false;
            m_last_dismiss = std::chrono::steady_clock::now();
            if (m_btn) m_btn->set_forced_pressed(false);
            mark_needs_paint();
        });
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
    m_on_click = std::move(on_click);

    ButtonVariant v = accent ? ButtonVariant::Accent : ButtonVariant::Standard;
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
    float h = 32.0f;
    float main_w = 34.0f;
    if (m_main_btn) {
        const float max_main_w = std::isfinite(m_constraints.max_width)
            ? std::max(0.0f, m_constraints.max_width - kDropW)
            : 1000.0f;
        const float max_h = std::isfinite(m_constraints.max_height)
            ? m_constraints.max_height
            : 1000.0f;
        m_main_btn->layout(BoxConstraints::loose(Vec2{max_main_w, max_h}), true);
        main_w = std::max(34.0f, m_main_btn->size().x);
        h = m_main_btn->size().y;
    }
    Vec2 total = m_constraints.constrain(Vec2{main_w + kDropW, h});
    set_size(total);

    float left_w = std::max(0.0f, total.x - kDropW);
    if (m_main_btn) {
        m_main_btn->layout(BoxConstraints::tight(Vec2{left_w, total.y}), false);
        m_main_btn->set_offset(Vec2{0.0f, 0.0f});
    }
    if (m_drop_btn) {
        m_drop_btn->layout(BoxConstraints::tight(Vec2{kDropW, total.y}), false);
        m_drop_btn->set_offset(Vec2{left_w, 0.0f});
    }
}

void RenderSplitButton::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    const float w = size().x;
    const float h = size().y;
    const float split_x = std::round(std::max(0.0f, w - kDropW));
    const Rect full_r = Rect::from_xywh(0.0f, 0.0f, w, h);

    // 1. 直接复用真实 RenderButton 渲染左右两区（完整保留独立 Hover/Press/点击涟漪/图标文字排版，无内部拼缝边框）
    if (m_main_btn) {
        PaintContext::OffsetScope scope(ctx, m_main_btn->offset());
        m_main_btn->paint(ctx);
    }
    if (m_drop_btn) {
        PaintContext::OffsetScope scope(ctx, m_drop_btn->offset());
        m_drop_btn->paint(ctx);
    }

    // 2. 统一一体化 1px 外描边 + WinUI 3 ControlElevationBorder
    auto main_style = m_main_btn ? m_main_btn->resolve_current_style() : ResolvedButtonStyle{};
    if (main_style.border.a > 0.001f) {
        ctx.draw_rect(full_r, main_style.border, 4.0f, 1.0f);
    }
    if (!m_disabled && main_style.elevation_edge.a > 0.001f) {
        bool any_pressed = (m_main_btn && m_main_btn->state().is_pressed) ||
                           (m_drop_btn && m_drop_btn->state().is_pressed) || m_menu_open;
        if (!any_pressed) {
            float ey = main_style.elevation_on_top ? 0.0f : (h - 1.0f);
            ctx.draw_rect(Rect::from_xywh(3.0f, ey, std::max(0.0f, w - 6.0f), 1.0f),
                          main_style.elevation_edge, 0.0f, 0.0f);
        }
    }

    // 3. 中间 1px 一体化竖分隔线（禁用态自动柔化）
    Color div = m_accent
        ? (theme.is_dark ? Color{0.0f, 0.0f, 0.0f, m_disabled ? 0.12f : 0.24f}
                         : Color{1.0f, 1.0f, 1.0f, m_disabled ? 0.16f : 0.30f})
        : (theme.is_dark ? Color{1.0f, 1.0f, 1.0f, m_disabled ? 0.05f : 0.11f}
                         : Color{0.0f, 0.0f, 0.0f, m_disabled ? 0.05f : 0.10f});
    ctx.draw_rect(Rect::from_xywh(split_x, 1.0f, 1.0f, std::max(0.0f, h - 2.0f)), div, 0.0f, 0.0f);

    // 4. 右侧 V 形下拉箭头（颜色与右按钮当前样式完全同步）
    if (m_drop_btn) {
        Color fg = m_drop_btn->resolve_current_style().text;
        float cx = std::round(split_x + (w - split_x) * 0.5f);
        float cy = std::round(h * 0.5f) + ((m_drop_btn->state().is_pressed || m_menu_open) ? 1.0f : 0.0f);
        ctx.draw_line(PointF{cx - 3.6f, cy - 1.8f}, PointF{cx, cy + 1.8f}, fg, 1.25f);
        ctx.draw_line(PointF{cx, cy + 1.8f}, PointF{cx + 3.6f, cy - 1.8f}, fg, 1.25f);
    }
}

bool RenderSplitButton::hit_test_touch(HitTestResult& result, PointF position) {
    if (!touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
        return false;
    }
    const float drop_w = std::max(kDropW, touch::kMinTargetSize);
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
    auto now = std::chrono::steady_clock::now();
    if (m_last_dismiss.time_since_epoch().count() != 0 &&
        std::chrono::duration<float>(now - m_last_dismiss).count() < 0.06f) {
        return;
    }
    std::vector<MenuFlyoutItem> active_items = m_items_builder ? m_items_builder() : m_items;
    if (active_items.empty()) return;
    if (Window* win = Window::active_window()) {
        Vec2 anchor = global_offset();
        anchor.y += win->titlebar_height() + size().y + 4.0f;
        m_menu_open = true;
        if (m_drop_btn) m_drop_btn->set_forced_pressed(true);
        auto alive = alive_token();
        uint64_t id = MenuFlyout::show_at(active_items, anchor, [this, alive]() {
            if (auto g = alive.lock(); !g || !*g) return;
            m_popup.reset_tracking();
            m_menu_open = false;
            m_last_dismiss = std::chrono::steady_clock::now();
            if (m_drop_btn) m_drop_btn->set_forced_pressed(false);
            mark_needs_paint();
        });
        m_popup.attach_external(win, id);
    }
}

} // namespace ktui
