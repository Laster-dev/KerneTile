#include <ktui/widgets/auto_suggest_box/auto_suggest_box_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderAutoSuggestPopup::handle_input_message(const InputMessage& msg) {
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

void RenderAutoSuggestPopup::set_suggestions(std::vector<std::string> suggestions) {
    m_suggestions = std::move(suggestions);
    if (m_highlighted >= static_cast<int>(m_suggestions.size())) {
        m_highlighted = m_suggestions.empty() ? -1 : static_cast<int>(m_suggestions.size()) - 1;
    }
    m_hovered = -1;
    m_scroll.jump_to(0.0f);
    set_size(compute_ideal_size());
    mark_needs_paint();
}

void RenderAutoSuggestPopup::paint(PaintContext& ctx) {
    if (m_scroll.update_frame()) mark_needs_paint();
    const Theme& theme = ThemeContext::current();
    if (m_style) {
        AutoSuggestPopupState st{};
        st.hovered_index = m_hovered;
        st.highlighted_index = m_highlighted;
        st.scroll_offset = m_scroll.offset();
        m_style->paint_popup(ctx, size(), m_suggestions, st, theme, *this);
    }
    if (!m_suggestions.empty()) {
        m_scroll.paint_scrollbar(ctx, theme);
    }
}

void RenderAutoSuggestPopup::setup_behavior() {
    m_scroll.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() {
            return Rect::from_xywh(1.0f, 4.0f, std::max(0.0f, size().x - 2.0f), std::max(0.0f, size().y - 8.0f));
        },
        .get_content_height = [this]() { return static_cast<float>(m_suggestions.size()) * item_height(); },
        .on_scroll_changed = nullptr,
        .can_start_touch_drag = [this](const PointerEvent& e) {
            return e.local_position.y >= 4.0f && e.local_position.y <= size().y - 4.0f;
        },
        .line_step = 32.0f,
        .enable_touch_drag = true,
        .allow_touch_drag_without_overflow = false
    });

    m_row_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (e.button != PointerButton::Primary) return false;
        if (m_scroll.hit_test_scrollbar(e.local_position, e.device_kind)) return false;
        return hit_row(e.local_position) >= 0;
    };
    m_row_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        m_touch_down_row = hit_row(e.local_position);
    };
    m_row_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        int down_row = m_touch_down_row;
        m_touch_down_row = -1;
        if (e.is_touch()) m_hovered = -1;
        int row = hit_row(e.local_position);
        if (row >= 0 && row == down_row && row < static_cast<int>(m_suggestions.size())) {
            if (m_on_pick) m_on_pick(m_suggestions[static_cast<size_t>(row)]);
        }
    };
    m_row_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        m_touch_down_row = -1;
    };
    add_recognizer(&m_row_tap);

    on_pointer_scroll = [this](PointerEvent& e) {
        m_scroll.handle_pointer_wheel(e);
    };
    on_pointer_hover = [this](PointerEvent& e) {
        bool sb_consumed = false;
        m_scroll.handle_pointer_hover(e, &sb_consumed);
        if (sb_consumed) return;
        int idx = hit_row(e.local_position);
        cursor_shape = (idx >= 0) ? CursorShape::PointingHand : CursorShape::Arrow;
        if (idx != m_hovered) { m_hovered = idx; mark_needs_paint(); }
    };
    on_pointer_move = [this](PointerEvent& e) {
        m_scroll.handle_pointer_move(e);
    };
    on_pointer_exit = [this](PointerEvent&) {
        m_scroll.handle_pointer_exit();
        if (m_hovered != -1) { m_hovered = -1; mark_needs_paint(); }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (e.button != PointerButton::Primary) return;
        if (m_scroll.handle_pointer_down(e)) return;
        if (m_arena_tap_active) return;
        int idx = hit_row(e.local_position);
        if (idx >= 0 && idx < static_cast<int>(m_suggestions.size())) {
            if (m_on_pick) m_on_pick(m_suggestions[static_cast<size_t>(idx)]);
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        m_scroll.handle_pointer_up(e, false);
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_touch_down_row = -1;
        m_scroll.handle_pointer_cancel();
        if (m_hovered != -1) { m_hovered = -1; mark_needs_paint(); }
    };
}

InputMessageResult RenderAutoSuggestBox::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:
            return m_input ? m_input->handle_input_message(msg) : route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack:
            if (msg.back_phase == SystemBackPhase::Commit && is_popup_open()) {
                close_popup();
                return InputMessageResult::Handled;
            }
            return route_system_back_input(msg);
        case InputMessageKind::DragDrop:
            return m_input ? m_input->handle_input_message(msg) : route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderAutoSuggestBox::set_properties(const std::string& text,
                        const std::string& placeholder,
                        const std::string& header,
                        std::vector<std::string> items,
                        float width,
                        bool disabled,
                        Fn<void(const std::string&)> on_text_changed,
                        Fn<void(const std::string&)> on_suggestion_chosen,
                        Fn<void(const std::string&)> on_query_submitted) {
    bool text_changed = (m_text != text);
    if (text_changed) {
        m_text = text;
        rebuild_filtered();
    }
    if (m_placeholder != placeholder) m_placeholder = placeholder;
    if (m_header != header) { m_header = header; mark_needs_layout(); }
    if (m_items != items) {
        m_items = std::move(items);
        rebuild_filtered();
        if (m_popup) m_popup->set_suggestions(m_filtered);
    }
    if (std::abs(m_width - width) > 0.001f) { m_width = width; mark_needs_layout(); }
    if (m_disabled != disabled) {
        m_disabled = disabled;
        if (disabled) close_popup();
    }
    m_on_text_changed = std::move(on_text_changed);
    m_on_suggestion_chosen = std::move(on_suggestion_chosen);
    m_on_query_submitted = std::move(on_query_submitted);

    sync_input_properties();
    mark_needs_paint();
}

void RenderAutoSuggestBox::set_text_value(const std::string& v) {
    if (m_text != v) {
        m_text = v;
        m_input->set_text(m_text);
        update_input_padding();
        rebuild_filtered();
        if (m_popup) m_popup->set_suggestions(m_filtered);
        mark_needs_paint();
    }
}

void RenderAutoSuggestBox::perform_layout() {
    const Theme& theme = ThemeContext::current();
    AutoSuggestBoxData d{m_text, m_placeholder, m_header, m_width, m_disabled};
    if (m_style) {
        m_metrics = m_style->layout(d, m_constraints, theme);
        set_size(m_metrics.size);
    } else {
        float header_h = m_header.empty() ? 0.0f : 22.0f;
        float w = (m_width > 0.0f) ? m_width : (std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 280.0f);
        Vec2 sz = m_constraints.constrain(Vec2{w, header_h + 32.0f});
        m_metrics.size = sz;
        m_metrics.header_height = header_h;
        m_metrics.input_height = std::max(32.0f, sz.y - header_h);
        m_metrics.box_rect = Rect::from_xywh(0.0f, header_h, sz.x, m_metrics.input_height);
        m_metrics.search_btn_rect = Rect::from_xywh(m_metrics.box_rect.max_x - 30.0f, m_metrics.box_rect.min_y + 3.0f, 26.0f, std::max(0.0f, m_metrics.box_rect.height() - 6.0f));
        m_metrics.clear_btn_rect = Rect::from_xywh(m_metrics.search_btn_rect.min_x - 26.0f, m_metrics.search_btn_rect.min_y, 24.0f, m_metrics.search_btn_rect.height());
        set_size(sz);
    }

    if (m_input) {
        m_input->layout(BoxConstraints::tight(Vec2{size().x, m_metrics.input_height}), false);
        m_input->set_offset(Vec2{0.0f, m_metrics.header_height});
    }
}

void RenderAutoSuggestBox::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    AutoSuggestBoxData d{m_text, m_placeholder, m_header, m_width, m_disabled};
    AutoSuggestBoxInteractiveState st{};
    st.is_disabled = m_disabled;
    st.show_clear = (!m_text.empty() && !m_disabled);
    st.hover_clear = m_hover_clear;
    st.hover_search = m_hover_search;

    if (m_style) {
        m_style->paint_header(ctx, size(), d, st, theme);
    }

    if (m_input) {
        PaintContext::OffsetScope scope(ctx, m_input->offset());
        m_input->paint(ctx);
    }

    if (m_style) {
        m_style->paint_action_buttons(ctx, m_metrics, d, st, theme);
    }
}

void RenderAutoSuggestBox::sync_input_properties() {
    if (!m_input) return;
    const WeakBoxRef<RenderAutoSuggestBox> self(this);
    m_input->set_properties(
        m_text, m_placeholder,
        32.0f, 4.0f,
        EdgeInsets{6.0f, (!m_text.empty() && !m_disabled) ? 58.0f : 32.0f, 6.0f, 10.0f},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1},
        Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, 13.5f,
        [self](const std::string& updated) {
            auto* box = self.get();
            if (!box) return;
            box->m_text = updated;
            box->update_input_padding();
            box->notify_text_edited();
        },
        [self](const std::string& submitted) {
            auto* box = self.get();
            if (!box) return;
            box->m_text = submitted;
            if (box->m_popup && box->m_popup->highlighted() >= 0 &&
                box->m_popup->highlighted() < static_cast<int>(box->m_filtered.size())) {
                box->apply_chosen_suggestion(box->m_filtered[static_cast<size_t>(box->m_popup->highlighted())]);
            } else {
                box->close_popup();
                if (auto* cur = self.get(); cur && cur->m_on_query_submitted) cur->m_on_query_submitted(cur->m_text);
            }
        });
    m_input->set_disabled(m_disabled);
    TextInputConfiguration cfg;
    cfg.input_type = TextInputType::Text;
    cfg.input_action = TextInputAction::Search;
    m_input->set_text_input_configuration(cfg);
}

void RenderAutoSuggestBox::open_or_update_popup() {
    Window* win = m_popup_handle.is_open() ? m_popup_handle.host_window() : Window::for_node(this);
    if (!win || m_disabled) return;
    rebuild_filtered();
    if (m_filtered.empty()) {
        close_popup();
        return;
    }

    if (m_popup_handle.is_open() && m_popup) {
        m_popup->set_suggestions(m_filtered);
        Vec2 new_sz = m_popup->compute_ideal_size();
        win->set_overlay_size(m_popup_handle.id(), new_sz);
        win->set_overlay_position(
            m_popup_handle.id(),
            FluentPopupSurface::compute_anchored_pos(*win, global_offset(), box_rect(), new_sz, 4.0f, m_popup_mode, this));
        return;
    }

    const MountedBoxRef<RenderAutoSuggestBox> self(this);
    auto popup = make_render_node<RenderAutoSuggestPopup>(
        m_filtered, size().x,
        [self](const std::string& chosen) {
            if (auto* box = self.get()) box->apply_chosen_suggestion(chosen);
        },
        m_style ? m_style->clone() : nullptr);

    Vec2 sz = popup->compute_ideal_size();
    OverlayEntry entry;
    entry.content = popup;
    entry.global_pos = FluentPopupSurface::compute_anchored_pos(*win, global_offset(), box_rect(), sz, 4.0f, m_popup_mode, this);
    entry.size = sz;
    entry.dismiss_on_outside_click = true;
    entry.is_modal = false;
    entry.allow_os_popup = true;
    entry.presentation_mode = m_popup_mode;

    m_popup = popup;
    if (!m_popup_handle.open(*win, std::move(entry), [self]() {
            if (auto* box = self.get()) box->m_popup.reset();
        })) {
        m_popup.reset();
    }
}

void RenderAutoSuggestBox::apply_chosen_suggestion(const std::string& chosen) {
    m_text = chosen;
    if (m_input) {
        m_input->set_text(m_text);
        m_input->set_cursor_index(m_text.size());
    }
    update_input_padding();
    rebuild_filtered();
    close_popup();
    mark_needs_paint();
    if (m_on_text_changed) m_on_text_changed(m_text);
    if (m_on_suggestion_chosen) m_on_suggestion_chosen(m_text);
    if (m_on_query_submitted) m_on_query_submitted(m_text);
}

void RenderAutoSuggestBox::setup_input_bridge() {
    const WeakBoxRef<RenderAutoSuggestBox> self(this);
    auto orig_hover = m_input->on_pointer_hover;
    auto orig_exit = m_input->on_pointer_exit;
    auto orig_down = m_input->on_pointer_down;
    auto orig_cancel = m_input->on_pointer_cancel;
    auto orig_focus = m_input->on_focus;
    auto orig_key = m_input->on_key_event;

    m_input->on_pointer_hover = [self, orig_hover](PointerEvent& e) {
        auto* box = self.get();
        if (!box) return;
        if (!box->m_disabled && !e.is_touch()) {
            bool hc = !box->m_text.empty() && box->input_local_clear_rect().contains(e.local_position);
            bool hs = box->input_local_search_rect().contains(e.local_position);
            box->m_input->cursor_shape = (hc || hs) ? CursorShape::PointingHand : CursorShape::IBeam;
            if (hc != box->m_hover_clear || hs != box->m_hover_search) {
                box->m_hover_clear = hc;
                box->m_hover_search = hs;
                box->mark_needs_paint();
            }
        }
        if (orig_hover) orig_hover(e);
    };

    m_input->on_pointer_exit = [self, orig_exit](PointerEvent& e) {
        auto* box = self.get();
        if (!box) return;
        if (box->m_hover_clear || box->m_hover_search) {
            box->m_hover_clear = false;
            box->m_hover_search = false;
            box->mark_needs_paint();
        }
        if (orig_exit) orig_exit(e);
    };

    auto hit_action_btn = [self](const PointerEvent& e) -> int {
        auto* box = self.get();
        if (!box || box->m_disabled || e.button != PointerButton::Primary) return 0;
        Rect clear_hit = e.is_touch()
            ? touch::expand_hit_rect(box->input_local_clear_rect(), touch::kCompactTargetSize)
            : box->input_local_clear_rect();
        Rect search_hit = e.is_touch()
            ? touch::expand_hit_rect(box->input_local_search_rect(), touch::kCompactTargetSize)
            : box->input_local_search_rect();
        if (!box->m_text.empty() && clear_hit.contains(e.local_position)) return 1;
        if (search_hit.contains(e.local_position)) return 2;
        return 0;
    };

    m_input->set_touch_tap_exclude_predicate([hit_action_btn](const PointerEvent& e) {
        return hit_action_btn(e) != 0;
    });
    m_btn_tap.allow_pointer_predicate = [hit_action_btn](const PointerEvent& e) {
        return hit_action_btn(e) != 0;
    };
    m_btn_tap.on_tap_down = [self](const PointerEvent&) {
        if (auto* box = self.get()) box->m_arena_btn_active = true;
    };
    m_btn_tap.on_tap = [self, hit_action_btn](const PointerEvent& e) {
        auto* box = self.get();
        if (!box) return;
        box->m_arena_btn_active = false;
        int act = hit_action_btn(e);
        if (act == 1) {
            box->m_text.clear();
            box->m_input->set_text("");
            box->m_input->set_cursor_index(0);
            box->update_input_padding();
            box->notify_text_edited();
        } else if (act == 2) {
            box->close_popup();
            if (auto* cur = self.get(); cur && cur->m_on_query_submitted) cur->m_on_query_submitted(cur->m_text);
        }
    };
    m_btn_tap.on_tap_cancel = [self]() {
        if (auto* box = self.get()) box->m_arena_btn_active = false;
    };
    m_input->add_recognizer(&m_btn_tap);

    m_input->on_pointer_cancel = [self, orig_cancel](PointerEvent& e) {
        auto* box = self.get();
        if (!box) return;
        box->m_arena_btn_active = false;
        if (box->m_hover_clear || box->m_hover_search) {
            box->m_hover_clear = false;
            box->m_hover_search = false;
            box->mark_needs_paint();
        }
        if (orig_cancel) orig_cancel(e);
    };

    m_input->on_pointer_down = [self, orig_down, hit_action_btn](PointerEvent& e) {
        auto* box = self.get();
        if (!box || box->m_disabled || box->m_arena_btn_active) return;
        if (e.button == PointerButton::Primary) {
            if (!e.is_touch()) {
                int act = hit_action_btn(e);
                if (act == 1) {
                    box->m_text.clear();
                    box->m_input->set_text("");
                    box->m_input->set_cursor_index(0);
                    box->update_input_padding();
                    box->notify_text_edited();
                    return;
                }
                if (act == 2) {
                    box->close_popup();
                    if (auto* cur = self.get(); cur && cur->m_on_query_submitted) cur->m_on_query_submitted(cur->m_text);
                    return;
                }
            }
            if (orig_down) orig_down(e);
            if (!e.is_touch()) {
                if (auto* cur = self.get()) cur->open_or_update_popup();
            }
            return;
        }
        // 右键直接透传给内置 RenderTextBox 弹出 WinUI 3 标准文本上下文菜单
        if (orig_down) orig_down(e);
    };

    m_input->on_focus = [self, orig_focus](FocusEvent& e) {
        if (!self) return;
        if (orig_focus) orig_focus(e);
        auto* box = self.get();
        if (!box) return;
        if (!box->m_disabled && e.gained_focus) {
            box->open_or_update_popup();
        } else if (!e.gained_focus) {
            box->close_popup();
        }
        if (auto* cur = self.get()) cur->mark_needs_paint();
    };

    m_input->on_key_event = [self, orig_key](const KeyEvent& e) -> KeyEventResult {
        auto* box = self.get();
        if (!box || box->m_disabled) return KeyEventResult::Ignored;
        if (e.is_down_or_repeat()) {
            if (e.logical_key == LogicalKey::tab) { // Tab 切走焦点前主动收起下拉列表
                box->close_popup();
                return KeyEventResult::Ignored;
            }
            if (e.logical_key == LogicalKey::arrow_down) {
                if (!box->m_popup) box->open_or_update_popup();
                if (auto* cur = self.get(); cur && cur->m_popup && !cur->m_filtered.empty()) {
                    cur->m_popup->set_highlighted((cur->m_popup->highlighted() + 1) % static_cast<int>(cur->m_filtered.size()));
                }
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::arrow_up) {
                if (!box->m_popup) box->open_or_update_popup();
                if (auto* cur = self.get(); cur && cur->m_popup && !cur->m_filtered.empty()) {
                    int n = static_cast<int>(cur->m_filtered.size());
                    cur->m_popup->set_highlighted((cur->m_popup->highlighted() <= 0) ? (n - 1) : (cur->m_popup->highlighted() - 1));
                }
                return KeyEventResult::Handled;
            }
            if (e.logical_key == LogicalKey::escape) {
                box->close_popup();
                return KeyEventResult::Handled;
            }
        }
        return orig_key ? orig_key(e) : KeyEventResult::Ignored;
    };
}

} // namespace ktui
