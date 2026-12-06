#include <ktui/widgets/tab_view/tab_view_logic.hpp>

namespace ktui {

InputMessageResult RenderTabView::handle_input_message(const InputMessage& msg) {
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

void RenderTabView::set_properties(std::vector<TabViewItem> tabs,
                                   int selected_index,
                                   bool show_add_button,
                                   float height,
                                   Fn<WidgetPtr(const std::string&)> content_builder,
                                   Fn<void(int)> on_selection_changed,
                                   Fn<void(int)> on_tab_close,
                                   Fn<void()> on_add_tab) {
    bool tabs_changed = (m_tabs != tabs);
    m_tabs = std::move(tabs);
    m_style_config.show_add_button = show_add_button;
    m_style_config.height = height;
    m_content_builder = std::move(content_builder);
    m_on_selection_changed = std::move(on_selection_changed);
    m_on_tab_close = std::move(on_tab_close);
    m_on_add_tab = std::move(on_add_tab);

    int clamped = m_tabs.empty() ? -1 : std::clamp(selected_index, 0, static_cast<int>(m_tabs.size()) - 1);
    bool sel_changed = (clamped != m_selected_index);
    m_selected_index = clamped;

    if (tabs_changed || sel_changed || !m_active_content_box) {
        rebuild_active_content();
    }
    mark_needs_layout();
}

void RenderTabView::set_tabs_value(const std::vector<TabViewItem>& tabs) {
    if (m_tabs == tabs) return;
    m_tabs = tabs;
    if (m_tabs.empty()) m_selected_index = -1;
    else m_selected_index = std::clamp(m_selected_index, 0, static_cast<int>(m_tabs.size()) - 1);
    m_hovered_tab = -1;
    m_hovered_close = -1;
    rebuild_active_content();
    mark_needs_layout();
}

void RenderTabView::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<ITabViewStyle, FluentTabViewStyle>();
    }
    float w = std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 640.0f;
    w = m_constraints.constrain_width(w);
    m_strip = m_style->layout_strip(w, m_tabs, m_style_config);

    float min_h_with_strip = m_strip.strip_height + (m_active_content_box ? 100.0f : 0.0f);
    float h = (m_style_config.height > 0.0f)
        ? std::max(m_style_config.height, min_h_with_strip)
        : (std::isfinite(m_constraints.max_height) ? m_constraints.max_height : std::max(260.0f, min_h_with_strip));
    h = m_constraints.constrain_height(h);
    set_size(Vec2{w, h});

    if (m_active_content_box) {
        float body_w = std::max(0.0f, w - 2.0f);
        float body_h = std::max(0.0f, h - m_strip.strip_height - 2.0f);
        m_active_content_box->layout(BoxConstraints::tight(Vec2{body_w, body_h}), true);
        m_active_content_box->set_offset(Vec2{1.0f, m_strip.strip_height + 1.0f});
    }
}

bool RenderTabView::hit_test(HitTestResult& result, PointF local_position) {
    if (local_position.x < 0.0f || local_position.y < 0.0f ||
        local_position.x > size().x || local_position.y > size().y) {
        return false;
    }
    if (local_position.y >= m_strip.strip_height && m_active_content_box) {
        PointF cp = local_position - m_active_content_box->offset();
        if (m_active_content_box->hit_test(result, cp)) {
            result.add(this, local_position);
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

bool RenderTabView::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (local_position.x < 0.0f || local_position.y < 0.0f ||
        local_position.x > size().x || local_position.y > size().y) {
        return false;
    }
    if (local_position.y >= m_strip.strip_height && m_active_content_box) {
        PointF cp = local_position - m_active_content_box->offset();
        if (m_active_content_box->hit_test_touch(result, cp)) {
            result.add(this, local_position);
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

void RenderTabView::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<ITabViewStyle, FluentTabViewStyle>();
    }
    TabViewInteractiveState state{
        .hovered_tab = m_hovered_tab,
        .hovered_close = m_hovered_close,
        .add_hovered = m_add_hovered,
        .pointer_active = m_pointer_active,
        .pointer_local_pos = m_pointer_pos
    };
    m_style->paint(ctx, size(), m_tabs, m_selected_index, m_strip, state, m_style_config,
                   m_active_content_box.get(), ThemeContext::current(), *this);
}

void RenderTabView::rebuild_active_content() {
    if (m_active_content_box) {
        remove_child(m_active_content_box.get());
        m_active_content_box.reset();
        m_active_content_widget.reset();
    }
    if (m_selected_index >= 0 && m_selected_index < static_cast<int>(m_tabs.size()) && m_content_builder) {
        m_active_content_widget = m_content_builder(m_tabs[static_cast<size_t>(m_selected_index)].id());
        if (m_active_content_widget) {
            m_active_content_box = m_active_content_widget->create_render_node();
            if (m_active_content_box) {
                append_child(m_active_content_box.get());
            }
        }
    }
}

void RenderTabView::setup_behavior() {
    auto hit_strip_action = [this](const PointerEvent& e) -> bool {
        if (e.local_position.y > m_strip.strip_height) return false;
        Rect add_hit = e.is_touch()
            ? touch::expand_hit_rect(m_strip.add_btn_rect, touch::kCompactTargetSize)
            : m_strip.add_btn_rect;
        if (m_style_config.show_add_button && add_hit.contains(e.local_position)) return true;
        for (const auto& r : m_strip.tab_rects) {
            if (r.contains(e.local_position)) return true;
        }
        return false;
    };

    m_strip_tap.allow_pointer_predicate = [this, hit_strip_action](const PointerEvent& e) {
        return e.button == PointerButton::Primary && hit_strip_action(e);
    };
    m_strip_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
    };
    m_strip_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        if (e.is_touch()) {
            m_hovered_tab = -1;
            m_hovered_close = -1;
            m_add_hovered = false;
            m_pointer_active = false;
        }
        if (e.local_position.y > m_strip.strip_height) {
            mark_needs_paint();
            return;
        }
        Rect add_hit = e.is_touch()
            ? touch::expand_hit_rect(m_strip.add_btn_rect, touch::kCompactTargetSize)
            : m_strip.add_btn_rect;
        if (m_style_config.show_add_button && add_hit.contains(e.local_position)) {
            if (m_on_add_tab) m_on_add_tab();
            return;
        }
        for (size_t i = 0; i < m_strip.tab_rects.size(); ++i) {
            if (m_strip.tab_rects[i].contains(e.local_position)) {
                Rect close_r = close_rect_for(m_strip.tab_rects[i]);
                Rect close_hit = e.is_touch() ? touch::expand_hit_rect(close_r, touch::kCompactTargetSize) : close_r;
                if (i < m_tabs.size() && m_tabs[i].is_closable() && close_hit.contains(e.local_position)) {
                    if (m_on_tab_close) m_on_tab_close(static_cast<int>(i));
                } else if (static_cast<int>(i) != m_selected_index) {
                    if (m_style) m_style->on_tab_switched(m_selected_index, static_cast<int>(i), *this);
                    m_selected_index = static_cast<int>(i);
                    rebuild_active_content();
                    mark_needs_layout();
                    if (m_on_selection_changed) m_on_selection_changed(m_selected_index);
                }
                return;
            }
        }
        mark_needs_paint();
    };
    m_strip_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
    };
    add_recognizer(&m_strip_tap);

    on_pointer_hover = [this](PointerEvent& e) {
        int ht = -1;
        int hc = -1;
        bool ha = m_style_config.show_add_button && m_strip.add_btn_rect.contains(e.local_position);
        if (!ha && e.local_position.y <= m_strip.strip_height) {
            for (size_t i = 0; i < m_strip.tab_rects.size(); ++i) {
                if (m_strip.tab_rects[i].contains(e.local_position)) {
                    ht = static_cast<int>(i);
                    if (i < m_tabs.size() && m_tabs[i].is_closable() && close_rect_for(m_strip.tab_rects[i]).contains(e.local_position)) {
                        hc = static_cast<int>(i);
                    }
                    break;
                }
            }
        }
        bool need_paint = false;
        if ((ht >= 0 || ha) &&
            e.device_kind != PointerDeviceKind::Touch &&
            ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal)) {
            m_pointer_pos = e.local_position;
            m_pointer_active = true;
            need_paint = true;
        } else if (m_pointer_active) {
            m_pointer_active = false;
            need_paint = true;
        }
        if (ht != m_hovered_tab || hc != m_hovered_close || ha != m_add_hovered) {
            m_hovered_tab = ht;
            m_hovered_close = hc;
            m_add_hovered = ha;
            cursor_shape = (ht >= 0 || ha) ? CursorShape::PointingHand : CursorShape::Defer;
            need_paint = true;
        }
        if (need_paint) mark_needs_paint();
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_hovered_tab != -1 || m_hovered_close != -1 || m_add_hovered || m_pointer_active) {
            m_hovered_tab = -1;
            m_hovered_close = -1;
            m_add_hovered = false;
            m_pointer_active = false;
            cursor_shape = CursorShape::Arrow;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (e.button != PointerButton::Primary || e.local_position.y > m_strip.strip_height) return;
        Rect add_hit = e.is_touch()
            ? touch::expand_hit_rect(m_strip.add_btn_rect, touch::kCompactTargetSize)
            : m_strip.add_btn_rect;
        if (m_style_config.show_add_button && add_hit.contains(e.local_position)) {
            if (m_on_add_tab) m_on_add_tab();
            return;
        }
        for (size_t i = 0; i < m_strip.tab_rects.size(); ++i) {
            if (m_strip.tab_rects[i].contains(e.local_position)) {
                Rect close_r = close_rect_for(m_strip.tab_rects[i]);
                Rect close_hit = e.is_touch() ? touch::expand_hit_rect(close_r, touch::kCompactTargetSize) : close_r;
                if (i < m_tabs.size() && m_tabs[i].is_closable() && close_hit.contains(e.local_position)) {
                    if (m_on_tab_close) m_on_tab_close(static_cast<int>(i));
                } else if (static_cast<int>(i) != m_selected_index) {
                    if (m_style) m_style->on_tab_switched(m_selected_index, static_cast<int>(i), *this);
                    m_selected_index = static_cast<int>(i);
                    rebuild_active_content();
                    mark_needs_layout();
                    if (m_on_selection_changed) m_on_selection_changed(m_selected_index);
                }
                return;
            }
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_hovered_tab != -1 || m_hovered_close != -1 || m_add_hovered || m_pointer_active) {
            m_hovered_tab = -1;
            m_hovered_close = -1;
            m_add_hovered = false;
            m_pointer_active = false;
            cursor_shape = CursorShape::Arrow;
            mark_needs_paint();
        }
    };
}

} // namespace ktui
