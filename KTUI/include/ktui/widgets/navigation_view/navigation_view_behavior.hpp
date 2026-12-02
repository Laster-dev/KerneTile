#pragma once

namespace ktui {

inline RenderNavigationView::ChromeButton RenderNavigationView::hit_test_chrome(PointF p, NavigationPaneDisplayMode eff) const noexcept {
    if (eff == NavigationPaneDisplayMode::Top) {
        if (m_data.is_back_button_visible && Rect::from_xywh(6.0f, 4.0f, 38.0f, 36.0f).contains(p)) {
            return ChromeButton::Back;
        }
        return ChromeButton::None;
    }
    if (eff == NavigationPaneDisplayMode::LeftMinimal && m_pane_open_anim <= 0.02f) {
        float bx = 4.0f;
        if (m_data.is_back_button_visible) {
            if (Rect::from_xywh(bx, 4.0f, 40.0f, 36.0f).contains(p)) return ChromeButton::Back;
            bx += 42.0f;
        }
        if (m_data.is_pane_toggle_button_visible && Rect::from_xywh(bx, 4.0f, 40.0f, 36.0f).contains(p)) {
            return ChromeButton::Toggle;
        }
        return ChromeButton::None;
    }
    if (m_data.is_back_button_visible && m_data.is_pane_toggle_button_visible) {
        if (m_pane_open_anim > 0.35f && Rect::from_xywh(4.0f, 4.0f, 36.0f, 36.0f).contains(p)) {
            return ChromeButton::Back;
        }
        float tx = 4.0f + 38.0f * m_pane_open_anim;
        float tw = 40.0f - 4.0f * m_pane_open_anim;
        if (Rect::from_xywh(tx, 4.0f, tw, 36.0f).contains(p)) {
            return ChromeButton::Toggle;
        }
        return ChromeButton::None;
    }
    if (m_data.is_back_button_visible && Rect::from_xywh(4.0f, 4.0f, 40.0f, 36.0f).contains(p)) {
        return ChromeButton::Back;
    }
    if (m_data.is_pane_toggle_button_visible && Rect::from_xywh(4.0f, 4.0f, 40.0f, 36.0f).contains(p)) {
        return ChromeButton::Toggle;
    }
    return ChromeButton::None;
}

inline void RenderNavigationView::activate_item(const NavigationViewItem& item, NavigationPaneDisplayMode eff,
                       bool is_settings, PointF flyout_anchor, bool flyout_below) {
    if (item.disabled || item.kind != NavigationItemKind::Item) return;

    if (is_settings) {
        // WinUI 3 AnimatedSettingsVisualSource: 每次点击顺滑旋转 90° (π/2 rad)
        m_settings_spin_base += 1.5707963f;
        m_last_anim_time = std::chrono::steady_clock::now();
    }

    // 含子项时:
    // - Compact / Top 模式下直接弹出 WinUI 3 浮层子菜单，绝不强行展开侧边栏！
    // - Expanded 模式下在侧边栏内就地展开/折叠子项
    if (!item.children.empty()) {
        if (eff == NavigationPaneDisplayMode::Top || m_pane_open_anim < 0.5f) {
            auto now = std::chrono::steady_clock::now();
            if (m_last_submenu_dismiss.time_since_epoch().count() != 0 &&
                std::chrono::duration<float>(now - m_last_submenu_dismiss).count() < 0.06f) {
                return;
            }
            open_submenu_flyout(item, flyout_anchor, flyout_below);
            return;
        }
        for (auto& mi : m_data.menu_items) {
            if (mi.effective_id() == item.effective_id()) {
                mi.expanded = !mi.expanded;
                sync_expand_anims();
                m_last_anim_time = std::chrono::steady_clock::now();
                mark_needs_paint();
                return;
            }
        }
    }

    close_submenu_flyout();
    set_selected_id(item.effective_id(), true, true);
    if (is_overlay_pane(eff) && m_data.is_pane_open) {
        set_pane_open(false, true);
    }
}

inline void RenderNavigationView::setup_behavior() {
    // 1. 边缘右滑展开 / 侧栏左滑收起 (HorizontalDragGestureRecognizer)
    m_edge_swipe_drag.touch_only = true;
    m_edge_swipe_drag.slop_override = 20.0f;
    m_edge_swipe_drag.allow_pointer_predicate = [this](const PointerEvent& e) -> bool {
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        if (eff == NavigationPaneDisplayMode::Top) return false;
        const float pane_w = current_pane_width(eff);
        return (!m_data.is_pane_open && e.local_position.x <= 36.0f) ||
               (m_data.is_pane_open && e.local_position.x <= pane_w + 24.0f);
    };
    m_edge_swipe_drag.on_update = [this](const DragUpdateDetails& d) {
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        if (eff == NavigationPaneDisplayMode::Top) return;
        if (!m_data.is_pane_open && d.primary_delta > 0.0f) {
            set_pane_open(true, true);
        } else if (m_data.is_pane_open && d.primary_delta < 0.0f) {
            set_pane_open(false, true);
        }
    };
    add_recognizer(&m_edge_swipe_drag);

    m_nav_tap.allow_pointer_predicate = [this](const PointerEvent& e) -> bool {
        if (e.button != PointerButton::Primary) return false;
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        if (eff == NavigationPaneDisplayMode::Top) {
            if (hit_test_chrome(e.local_position, eff) != ChromeButton::None) return true;
            auto layouts = compute_top_layouts();
            for (const auto& tl : layouts) {
                if (tl.rect.contains(e.local_position)) return true;
            }
            return false;
        }
        const float pane_w = current_pane_width(eff);
        if (is_overlay_pane(eff) && m_data.is_pane_open && e.local_position.x > pane_w) return true;
        if (m_menu_scroll_ctrl.hit_test_scrollbar(e.local_position, e.device_kind)) return false;
        if (hit_test_chrome(e.local_position, eff) != ChromeButton::None) return true;
        int r_idx = -1;
        bool r_footer = false;
        hit_test_left_row(e.local_position, eff, r_idx, r_footer);
        return r_idx >= 0;
    };
    m_nav_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        if (eff == NavigationPaneDisplayMode::Top) {
            ChromeButton cb = hit_test_chrome(e.local_position, eff);
            if (cb != ChromeButton::None) {
                m_pressed_chrome = cb;
                mark_needs_paint();
                return;
            }
            auto layouts = compute_top_layouts();
            for (int i = 0; i < static_cast<int>(layouts.size()); ++i) {
                if (layouts[static_cast<size_t>(i)].rect.contains(e.local_position)) {
                    m_pressed_top = i;
                    mark_needs_paint();
                    return;
                }
            }
            return;
        }
        ChromeButton cb = hit_test_chrome(e.local_position, eff);
        if (cb != ChromeButton::None) {
            m_pressed_chrome = cb;
            mark_needs_paint();
            return;
        }
        int r_idx = -1;
        bool r_footer = false;
        hit_test_left_row(e.local_position, eff, r_idx, r_footer);
        if (r_idx >= 0) {
            m_pressed_row = r_idx;
            m_pressed_in_footer = r_footer;
            mark_needs_paint();
        }
    };
    m_nav_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        if (e.is_touch()) {
            m_hovered_chrome = ChromeButton::None;
            m_hovered_row = -1;
            m_hovered_top = -1;
            m_settings_hovered = false;
            m_has_reveal_cursor = false;
        }
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        const float pane_w = current_pane_width(eff);
        if (eff != NavigationPaneDisplayMode::Top && is_overlay_pane(eff) && m_data.is_pane_open &&
            e.local_position.x > pane_w && m_pressed_chrome == ChromeButton::None && m_pressed_row < 0) {
            set_pane_open(false, true);
            mark_needs_paint();
            return;
        }
        if (m_pressed_chrome != ChromeButton::None) {
            ChromeButton pressed = m_pressed_chrome;
            m_pressed_chrome = ChromeButton::None;
            if (hit_test_chrome(e.local_position, eff) == pressed) {
                if (pressed == ChromeButton::Back && can_go_back()) {
                    go_back();
                } else if (pressed == ChromeButton::Toggle) {
                    toggle_pane();
                }
            }
            mark_needs_paint();
            return;
        }
        if (eff == NavigationPaneDisplayMode::Top && m_pressed_top >= 0) {
            int pressed = m_pressed_top;
            m_pressed_top = -1;
            auto layouts = compute_top_layouts();
            if (pressed < static_cast<int>(layouts.size()) &&
                layouts[static_cast<size_t>(pressed)].rect.contains(e.local_position)) {
                const auto& tl = layouts[static_cast<size_t>(pressed)];
                activate_item(*tl.item, eff, tl.is_settings,
                              PointF{tl.rect.min_x, tl.rect.max_y + 4.0f}, true);
            }
            mark_needs_paint();
            return;
        }
        if (m_pressed_row >= 0) {
            int pr = m_pressed_row;
            bool pf = m_pressed_in_footer;
            m_pressed_row = -1;
            int hr = -1;
            bool hf = false;
            float row_y = 0.0f;
            hit_test_left_row(e.local_position, eff, hr, hf, &row_y);
            if (hr == pr && hf == pf) {
                const auto& list = pf ? m_footer_rows : m_main_rows;
                if (pr >= 0 && pr < static_cast<int>(list.size()) && list[static_cast<size_t>(pr)].item) {
                    const auto& row = list[static_cast<size_t>(pr)];
                    activate_item(*row.item, eff, row.is_settings,
                                  PointF{current_pane_width(eff) + 4.0f, row_y}, false);
                }
            }
            mark_needs_paint();
        }
    };
    m_nav_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed_chrome != ChromeButton::None || m_pressed_top != -1 || m_pressed_row != -1) {
            m_pressed_chrome = ChromeButton::None;
            m_pressed_top = -1;
            m_pressed_row = -1;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_nav_tap);

    // 2. 侧边栏菜单列表垂直滚动 (ScrollableController)
    m_menu_scroll_ctrl.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() {
            const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
            return compute_left_menu_viewport(size().y, current_pane_width(eff));
        },
        .get_content_height = [this]() { return compute_left_menu_total_height(); },
        .on_scroll_changed = nullptr,
        .can_start_touch_drag = [this](const PointerEvent& e) {
            const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
            if (eff == NavigationPaneDisplayMode::Top) return false;
            const Rect menu_vp = compute_left_menu_viewport(size().y, current_pane_width(eff));
            return menu_vp.contains(e.local_position);
        },
        .line_step = 36.0f,
        .enable_touch_drag = true,
        .allow_touch_drag_without_overflow = false
    });

    on_pointer_scroll = [this](PointerEvent& e) {
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        if (eff == NavigationPaneDisplayMode::Top) return;
        Rect menu_vp = compute_left_menu_viewport(size().y, current_pane_width(eff));
        m_menu_scroll_ctrl.physics().set_viewport_extent(menu_vp.height());
        m_menu_scroll_ctrl.physics().set_max_scroll(std::max(0.0f, compute_left_menu_total_height() - menu_vp.height()));
        if (menu_vp.contains(e.local_position) && m_menu_scroll_ctrl.max_scroll() > 0.0f) {
            m_menu_scroll_ctrl.handle_pointer_wheel(e);
        }
    };

    auto update_hover_and_reveal = [this](PointerEvent& e) {
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);

        if (eff == NavigationPaneDisplayMode::Top) {
            ChromeButton cb = hit_test_chrome(e.local_position, eff);
            int top_idx = -1;
            bool hov_settings = false;
            if (cb == ChromeButton::None) {
                auto layouts = compute_top_layouts();
                for (int i = 0; i < static_cast<int>(layouts.size()); ++i) {
                    if (layouts[static_cast<size_t>(i)].rect.contains(e.local_position)) {
                        top_idx = i;
                        hov_settings = layouts[static_cast<size_t>(i)].is_settings;
                        break;
                    }
                }
            }
            bool need_paint = (cb != m_hovered_chrome || top_idx != m_hovered_top || hov_settings != m_settings_hovered);
            if (need_paint) {
                m_hovered_chrome = cb;
                m_hovered_top = top_idx;
                m_settings_hovered = hov_settings;
                m_last_anim_time = std::chrono::steady_clock::now();
            }
            if (ThemeContext::current().resolve_pointer_reveal(m_data.enable_pointer_reveal) && !e.is_touch()) {
                const bool over_nav = (e.local_position.y <= 44.0f || cb != ChromeButton::None || top_idx >= 0);
                if (over_nav) {
                    if (!m_has_reveal_cursor ||
                        std::abs(m_reveal_cursor.x - e.local_position.x) > 0.01f ||
                        std::abs(m_reveal_cursor.y - e.local_position.y) > 0.01f) {
                        m_has_reveal_cursor = true;
                        m_reveal_cursor = e.local_position;
                        need_paint = true;
                    }
                } else if (m_has_reveal_cursor) {
                    m_has_reveal_cursor = false;
                    need_paint = true;
                }
            }
            if (need_paint) {
                mark_needs_paint();
            }
            return;
        }

        const float pane_w = current_pane_width(eff);
        bool sb_consumed = false;
        if (e.is_hover()) {
            m_menu_scroll_ctrl.handle_pointer_hover(e, &sb_consumed);
        } else {
            sb_consumed = m_menu_scroll_ctrl.handle_pointer_move(e);
        }
        if (sb_consumed) {
            if (m_has_reveal_cursor) {
                m_has_reveal_cursor = false;
                mark_needs_paint();
            }
            return;
        }

        ChromeButton cb = hit_test_chrome(e.local_position, eff);
        int r_idx = -1;
        bool r_footer = false;
        if (cb == ChromeButton::None) {
            hit_test_left_row(e.local_position, eff, r_idx, r_footer);
        }
        bool hov_settings = (r_footer && r_idx >= 0 && r_idx < static_cast<int>(m_footer_rows.size()) &&
                             m_footer_rows[static_cast<size_t>(r_idx)].is_settings);
        bool need_paint = (cb != m_hovered_chrome || r_idx != m_hovered_row ||
                           r_footer != m_hovered_in_footer || hov_settings != m_settings_hovered);
        if (need_paint) {
            m_hovered_chrome = cb;
            m_hovered_row = r_idx;
            m_hovered_in_footer = r_footer;
            m_settings_hovered = hov_settings;
            m_last_anim_time = std::chrono::steady_clock::now();
        }
        if (ThemeContext::current().resolve_pointer_reveal(m_data.enable_pointer_reveal) && !e.is_touch()) {
            const bool over_nav = (e.local_position.x <= pane_w || cb != ChromeButton::None || r_idx >= 0);
            if (over_nav) {
                if (!m_has_reveal_cursor ||
                    std::abs(m_reveal_cursor.x - e.local_position.x) > 0.01f ||
                    std::abs(m_reveal_cursor.y - e.local_position.y) > 0.01f) {
                    m_has_reveal_cursor = true;
                    m_reveal_cursor = e.local_position;
                    need_paint = true;
                }
            } else if (m_has_reveal_cursor) {
                m_has_reveal_cursor = false;
                need_paint = true;
            }
        }
        if (need_paint) {
            mark_needs_paint();
        }
    };

    on_pointer_hover = update_hover_and_reveal;

    on_pointer_move = [this, update_hover_and_reveal](PointerEvent& e) {
        if (e.is_touch()) {
            if (m_has_reveal_cursor) {
                m_has_reveal_cursor = false;
                mark_needs_paint();
            }
            return;
        }
        update_hover_and_reveal(e);
    };

    on_pointer_exit = [this](PointerEvent&) {
        m_menu_scroll_ctrl.handle_pointer_exit();
        const bool was_reveal = m_has_reveal_cursor;
        m_has_reveal_cursor = false;
        const bool was_hover = (m_hovered_chrome != ChromeButton::None || m_hovered_row != -1 || m_hovered_top != -1 || m_settings_hovered);
        if (was_hover) {
            m_hovered_chrome = ChromeButton::None;
            m_hovered_row = -1;
            m_hovered_top = -1;
            m_settings_hovered = false;
            m_last_anim_time = std::chrono::steady_clock::now();
        }
        if (was_hover || was_reveal) {
            mark_needs_paint();
        }
    };

    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);

        if (eff == NavigationPaneDisplayMode::Top) {
            ChromeButton cb = hit_test_chrome(e.local_position, eff);
            if (cb != ChromeButton::None) {
                m_pressed_chrome = cb;
                mark_needs_paint();
                return;
            }
            auto layouts = compute_top_layouts();
            for (int i = 0; i < static_cast<int>(layouts.size()); ++i) {
                if (layouts[static_cast<size_t>(i)].rect.contains(e.local_position)) {
                    m_pressed_top = i;
                    mark_needs_paint();
                    return;
                }
            }
            return;
        }

        const float pane_w = current_pane_width(eff);
        if (is_overlay_pane(eff) && m_data.is_pane_open && e.local_position.x > pane_w) {
            set_pane_open(false, true);
            return;
        }

        if (m_menu_scroll_ctrl.handle_pointer_down(e)) {
            return;
        }

        ChromeButton cb = hit_test_chrome(e.local_position, eff);
        if (cb != ChromeButton::None) {
            m_pressed_chrome = cb;
            mark_needs_paint();
            return;
        }

        int r_idx = -1;
        bool r_footer = false;
        hit_test_left_row(e.local_position, eff, r_idx, r_footer);
        if (r_idx >= 0) {
            m_pressed_row = r_idx;
            m_pressed_in_footer = r_footer;
            mark_needs_paint();
        }
    };

    on_pointer_up = [this](PointerEvent& e) {
        if (m_menu_scroll_ctrl.handle_pointer_up(e) || m_menu_scroll_ctrl.consume_touch_scroll_ended()) {
            m_pressed_row = -1;
            mark_needs_paint();
            return;
        }
        if (m_arena_tap_active) return;

        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);

        if (m_pressed_chrome != ChromeButton::None) {
            ChromeButton pressed = m_pressed_chrome;
            m_pressed_chrome = ChromeButton::None;
            if (hit_test_chrome(e.local_position, eff) == pressed) {
                if (pressed == ChromeButton::Back && can_go_back()) {
                    go_back();
                } else if (pressed == ChromeButton::Toggle) {
                    toggle_pane();
                }
            }
            mark_needs_paint();
            return;
        }

        if (eff == NavigationPaneDisplayMode::Top && m_pressed_top >= 0) {
            int pressed = m_pressed_top;
            m_pressed_top = -1;
            auto layouts = compute_top_layouts();
            if (pressed < static_cast<int>(layouts.size()) &&
                layouts[static_cast<size_t>(pressed)].rect.contains(e.local_position)) {
                const auto& tl = layouts[static_cast<size_t>(pressed)];
                activate_item(*tl.item, eff, tl.is_settings,
                              PointF{tl.rect.min_x, tl.rect.max_y + 4.0f}, true);
            }
            mark_needs_paint();
            return;
        }

        if (m_pressed_row >= 0) {
            int pr = m_pressed_row;
            bool pf = m_pressed_in_footer;
            m_pressed_row = -1;
            int hr = -1;
            bool hf = false;
            float row_y = 0.0f;
            hit_test_left_row(e.local_position, eff, hr, hf, &row_y);
            if (hr == pr && hf == pf) {
                const auto& list = pf ? m_footer_rows : m_main_rows;
                if (pr >= 0 && pr < static_cast<int>(list.size()) && list[static_cast<size_t>(pr)].item) {
                    const auto& row = list[static_cast<size_t>(pr)];
                    activate_item(*row.item, eff, row.is_settings,
                                  PointF{current_pane_width(eff) + 4.0f, row_y}, false);
                }
            }
            mark_needs_paint();
        }
    };

    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_menu_scroll_ctrl.handle_pointer_cancel();
        m_pressed_chrome = ChromeButton::None;
        m_pressed_top = -1;
        m_pressed_row = -1;
        m_hovered_chrome = ChromeButton::None;
        m_hovered_row = -1;
        m_hovered_top = -1;
        m_settings_hovered = false;
        m_has_reveal_cursor = false;
        mark_needs_paint();
    };

    on_focus = [this](FocusEvent& e) {
        m_kbd_focused = e.gained_focus;
        if (e.gained_focus) {
            const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
            auto targets = collect_kbd_targets(eff);
            if (!targets.empty()) {
                // 首次聚焦优先定位到当前已选中的菜单项，否则定位到第 0 项
                int found = 0;
                for (int i = 0; i < static_cast<int>(targets.size()); ++i) {
                    const auto& t = targets[static_cast<size_t>(i)];
                    if (t.kind == NavKbdTargetKind::MainRow &&
                        t.row_index >= 0 && t.row_index < static_cast<int>(m_main_rows.size()) &&
                        m_main_rows[static_cast<size_t>(t.row_index)].item &&
                        m_main_rows[static_cast<size_t>(t.row_index)].item->effective_id() == m_data.selected_id) {
                        found = i;
                        break;
                    }
                    if (t.kind == NavKbdTargetKind::FooterRow &&
                        t.row_index >= 0 && t.row_index < static_cast<int>(m_footer_rows.size()) &&
                        m_footer_rows[static_cast<size_t>(t.row_index)].item &&
                        m_footer_rows[static_cast<size_t>(t.row_index)].item->effective_id() == m_data.selected_id) {
                        found = i;
                        break;
                    }
                }
                m_kbd_focus_idx = found;
                scroll_kbd_target_into_view(targets[static_cast<size_t>(m_kbd_focus_idx)], eff);
            } else {
                m_kbd_focus_idx = -1;
            }
        } else {
            m_kbd_focus_idx = -1;
        }
        mark_needs_paint();
    };

    on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
        if (!e.is_down_or_repeat()) return KeyEventResult::Ignored;
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        const LogicalKeyboardKey lk = e.logical_key;
        if (lk == LogicalKey::escape) { // Esc 收起浮层面板
            if (is_overlay_pane(eff) && m_data.is_pane_open) {
                set_pane_open(false, true);
                return KeyEventResult::Handled;
            }
            return KeyEventResult::Ignored;
        }

        // 仅当焦点位于 NavigationView 自身时处理内部导航键，避免拦截右侧子控件冒泡上来的 Tab/Enter/Arrow
        if (!m_kbd_focused) return KeyEventResult::Ignored;

        auto targets = collect_kbd_targets(eff);
        if (targets.empty()) return KeyEventResult::Ignored;
        const int n = static_cast<int>(targets.size());
        if (m_kbd_focus_idx < 0 || m_kbd_focus_idx >= n) {
            m_kbd_focus_idx = 0;
        }

        if (lk == LogicalKey::tab) { // Tab / Shift+Tab 顺序遍历左侧全部按钮/菜单项/底部项
            if (e.modifiers.shift) {
                if (m_kbd_focus_idx > 0) {
                    --m_kbd_focus_idx;
                    scroll_kbd_target_into_view(targets[static_cast<size_t>(m_kbd_focus_idx)], eff);
                    mark_needs_paint();
                    return KeyEventResult::Handled;
                }
            } else {
                if (m_kbd_focus_idx + 1 < n) {
                    ++m_kbd_focus_idx;
                    scroll_kbd_target_into_view(targets[static_cast<size_t>(m_kbd_focus_idx)], eff);
                    mark_needs_paint();
                    return KeyEventResult::Handled;
                }
            }
            return KeyEventResult::Ignored;
        }

        if (lk == LogicalKey::arrow_down || lk == LogicalKey::arrow_up) { // Down / Up 循环移动菜单焦点
            m_kbd_focus_idx = (lk == LogicalKey::arrow_down)
                ? ((m_kbd_focus_idx + 1) % n)
                : ((m_kbd_focus_idx <= 0) ? (n - 1) : (m_kbd_focus_idx - 1));
            scroll_kbd_target_into_view(targets[static_cast<size_t>(m_kbd_focus_idx)], eff);
            mark_needs_paint();
            return KeyEventResult::Handled;
        }

        const auto& cur = targets[static_cast<size_t>(m_kbd_focus_idx)];
        if (lk == LogicalKey::enter || lk == LogicalKey::numpad_enter || lk == LogicalKey::space) { // Enter / Space 激活当前项
            if (cur.kind == NavKbdTargetKind::ChromeBack) {
                go_back();
            } else if (cur.kind == NavKbdTargetKind::ChromeToggle) {
                set_pane_open(!m_data.is_pane_open, true);
            } else if (cur.kind == NavKbdTargetKind::MainRow &&
                       cur.row_index >= 0 && cur.row_index < static_cast<int>(m_main_rows.size())) {
                const auto& row = m_main_rows[static_cast<size_t>(cur.row_index)];
                if (row.item) {
                    activate_item(*row.item, eff, row.is_settings,
                                  PointF{current_pane_width(eff) + 4.0f, cur.rect.min_y}, false);
                }
            } else if (cur.kind == NavKbdTargetKind::FooterRow &&
                       cur.row_index >= 0 && cur.row_index < static_cast<int>(m_footer_rows.size())) {
                const auto& row = m_footer_rows[static_cast<size_t>(cur.row_index)];
                if (row.item) {
                    activate_item(*row.item, eff, row.is_settings,
                                  PointF{current_pane_width(eff) + 4.0f, cur.rect.min_y}, false);
                }
            }
            mark_needs_paint();
            return KeyEventResult::Handled;
        }

        if ((lk == LogicalKey::arrow_right || lk == LogicalKey::arrow_left) &&
            cur.kind == NavKbdTargetKind::MainRow &&
            cur.row_index >= 0 && cur.row_index < static_cast<int>(m_main_rows.size())) {
            const auto& row = m_main_rows[static_cast<size_t>(cur.row_index)];
            if (row.item && !row.item->children.empty()) {
                bool want_expand = (lk == LogicalKey::arrow_right);
                for (auto& mi : m_data.menu_items) {
                    if (mi.effective_id() == row.item->effective_id()) {
                        mi.expanded = want_expand;
                        sync_expand_anims();
                        m_last_anim_time = std::chrono::steady_clock::now();
                        mark_needs_paint();
                        break;
                    }
                }
                return KeyEventResult::Handled;
            }
        }
        return KeyEventResult::Ignored;
    };
}

inline void RenderNavigationView::update_animations() {
    auto now = std::chrono::steady_clock::now();
    if (m_last_anim_time.time_since_epoch().count() == 0) {
        m_last_anim_time = now;
    }
    float dt = std::clamp(std::chrono::duration<float>(now - m_last_anim_time).count(), 0.0f, 0.05f);
    m_last_anim_time = now;

    bool animating = false;

    // 1. 面板展开/收起动画 (200ms)
    float target_open = m_data.is_pane_open ? 1.0f : 0.0f;
    if (std::abs(m_pane_open_anim - target_open) > 0.004f) {
        m_pane_open_anim += (target_open - m_pane_open_anim) * std::min(1.0f, dt * 18.0f);
        if (std::abs(m_pane_open_anim - target_open) <= 0.004f) {
            m_pane_open_anim = target_open;
        }
        NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        if (eff == NavigationPaneDisplayMode::Left && m_content_box) {
            Rect body = compute_content_body_rect(size().x, size().y, eff);
            m_content_box->layout(BoxConstraints::tight(Vec2{std::max(0.0f, body.width()), std::max(0.0f, body.height())}));
            m_content_box->set_offset(Vec2{body.min_x, body.min_y});
        }
        animating = true;
    } else {
        m_pane_open_anim = target_open;
    }

    // 1.5 先推进菜单列表滚动并将滚动位移直接同步至小蓝条，确保滚动时零拖尾、零延迟
    if (m_menu_scroll_ctrl.update_frame(m_hovered_row >= 0)) animating = true;
    {
        float cur_scroll = m_menu_scroll_ctrl.offset();
        float dscroll = cur_scroll - m_pill_last_scroll_y;
        if (m_pill_initialized && m_pill_in_menu && std::abs(dscroll) > 0.0001f) {
            m_pill_head -= dscroll;
            m_pill_tail -= dscroll;
            m_pill_target_pos -= dscroll;
        }
        m_pill_last_scroll_y = cur_scroll;
    }

    // 2. WinUI 3 弹性拉伸滑动强调条 (仅在切换选中项时生效: head 30x 先行、tail 15x 追赶)
    if (m_pill_initialized) {
        if (std::abs(m_pill_head - m_pill_target_pos) > 0.25f) {
            m_pill_head += (m_pill_target_pos - m_pill_head) * std::min(1.0f, dt * 30.0f);
            animating = true;
        } else {
            m_pill_head = m_pill_target_pos;
        }
        if (std::abs(m_pill_tail - m_pill_target_pos) > 0.25f) {
            m_pill_tail += (m_pill_target_pos - m_pill_tail) * std::min(1.0f, dt * 15.0f);
            animating = true;
        } else {
            m_pill_tail = m_pill_target_pos;
        }
        if (std::abs(m_pill_size - m_pill_target_size) > 0.25f) {
            m_pill_size += (m_pill_target_size - m_pill_size) * std::min(1.0f, dt * 22.0f);
            animating = true;
        } else {
            m_pill_size = m_pill_target_size;
        }
    }

    // 3. WinUI 3 设置齿轮旋转动效 (悬停微转 +18°, 点击顺滑旋转 +90°)
    float gear_target = m_settings_spin_base + (m_settings_hovered ? 0.314f : 0.0f);
    if (std::abs(m_settings_gear_angle - gear_target) > 0.005f) {
        m_settings_gear_angle += (gear_target - m_settings_gear_angle) * std::min(1.0f, dt * 12.0f);
        animating = true;
    } else {
        m_settings_gear_angle = gear_target;
    }

    // 4. 页面切换进场动画 (140ms)
    if (m_page_enter_progress < 1.0f) {
        m_page_enter_progress = std::min(1.0f, m_page_enter_progress + dt / 0.14f);
        animating = true;
    }

    // 5. 左侧可折叠父级菜单手风琴展开/收起平滑动画 + 箭头 180° 旋转
    for (const auto& mi : m_data.menu_items) {
        if (mi.kind != NavigationItemKind::Item || mi.children.empty()) continue;
        const std::string& id = mi.effective_id();
        float target = mi.expanded ? 1.0f : 0.0f;
        bool found = false;
        for (auto& kv : m_expand_anims) {
            if (kv.first == id) {
                found = true;
                if (std::abs(kv.second - target) > 0.004f) {
                    kv.second += (target - kv.second) * (1.0f - std::exp(-dt * 18.0f));
                    if (std::abs(kv.second - target) <= 0.004f) kv.second = target;
                    animating = true;
                } else {
                    kv.second = target;
                }
                break;
            }
        }
        if (!found) {
            m_expand_anims.emplace_back(id, target);
        }
    }

    if (animating) {
        mark_needs_paint();
    }
}

} // namespace ktui
