#include <ktui/widgets/navigation_view/navigation_view_logic.hpp>

namespace ktui {

bool RenderNavigationView::take_local_dirty_rect_logical(Rect& out_local_rect) noexcept {
    if (!m_pane_local_dirty || m_submenu_popup.is_open()) {
        return false;
    }
    const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
    if (eff == NavigationPaneDisplayMode::Top || is_overlay_pane(eff)) {
        return false;
    }
    const float target_anim = m_data.is_pane_open ? 1.0f : 0.0f;
    if (std::abs(m_pane_open_anim - target_anim) > 0.001f || m_menu_scroll_ctrl.physics().is_animating()) {
        return false;
    }
    const float pane_w = std::ceil(current_pane_width(eff)) + 1.0f;
    m_painting_pane_only = true;
    if (m_pane_reveal_only_dirty && m_has_reveal_cursor && m_had_prev_reveal_y) {
        constexpr float kRevealPad = 112.0f;
        const float y0 = std::max(0.0f, std::floor(std::min(m_prev_reveal_y, m_reveal_cursor.y) - kRevealPad));
        const float y1 = std::min(size().y, std::ceil(std::max(m_prev_reveal_y, m_reveal_cursor.y) + kRevealPad));
        if (y1 > y0) {
            out_local_rect = Rect::from_xywh(0.0f, y0, pane_w, y1 - y0);
            return true;
        }
    }
    out_local_rect = Rect::from_xywh(0.0f, 0.0f, pane_w, size().y);
    return true;
}

void RenderNavigationView::paint(PaintContext& ctx) {
    const bool pane_only = m_painting_pane_only;
    m_painting_pane_only = false;
    m_pane_local_dirty = false;
    m_pane_reveal_only_dirty = false;
    if (m_has_reveal_cursor) {
        m_prev_reveal_y = m_reveal_cursor.y;
        m_had_prev_reveal_y = true;
    } else {
        m_had_prev_reveal_y = false;
    }

    m_has_painted_once = true;
    const float rscale = (ctx.render_scale() > 0.01f) ? ctx.render_scale() : 1.0f;
    if (std::abs(m_last_render_scale - rscale) > 0.001f) {
        m_last_render_scale = rscale;
        m_prev_content_left_px = -1;
        m_has_last_content_dirty_gen = false;
    }

    const uint64_t pre_content_gen = m_content_box ? m_content_box->dirty_gen() : 0u;
    const bool content_was_clean = m_content_box && m_has_last_content_dirty_gen &&
        (pre_content_gen == m_last_content_dirty_gen);

    update_animations();

    if (!m_style) {
        m_style = StyleRegistry::create<INavigationViewStyle, FluentNavigationViewStyle>();
    }

    const Theme& theme = ThemeContext::current();
    const ResolvedNavigationViewStyle tokens = m_style->resolve_tokens(theme);
    const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);

    const float pane_w = current_pane_width(eff);
    const Rect menu_vp = compute_left_menu_viewport(size().y, pane_w);
    const float total_menu_h = compute_left_menu_total_height();
    if (eff != NavigationPaneDisplayMode::Top) {
        m_menu_scroll_ctrl.physics().set_viewport_extent(menu_vp.height());
        m_menu_scroll_ctrl.physics().set_max_scroll(std::max(0.0f, total_menu_h - menu_vp.height()));
        if (m_restore_expanded_scroll && m_pane_open_anim >= 0.35f) {
            m_menu_scroll_ctrl.physics().jump_to(m_saved_expanded_scroll_y);
            m_pill_last_scroll_y = m_menu_scroll_ctrl.offset();
            m_style->reset_pill();
            m_restore_expanded_scroll = false;
        } else if (m_data.is_pane_open && m_pane_open_anim >= 0.99f) {
            m_saved_expanded_scroll_y = m_menu_scroll_ctrl.offset();
        }
    }

    NavigationViewPaintState state{
        .size = size(),
        .eff_mode = eff,
        .data = m_data,
        .main_rows = m_main_rows,
        .footer_rows = m_footer_rows,
        .expand_anims = m_expand_anims,
        .top_layouts = (eff == NavigationPaneDisplayMode::Top) ? compute_top_layouts() : std::vector<NavigationTopItemLayout>{},
        .content_surface_rect = compute_content_surface_rect(size().x, size().y, eff),
        .content_body_rect = compute_content_body_rect(size().x, size().y, eff),
        .content_box = m_content_box.get(),
        .search_box = m_search_box.get(),
        .left_search_top = compute_left_search_top(),
        .pane_width = pane_w,
        .pane_open_anim = m_pane_open_anim,
        .is_overlay_pane = is_overlay_pane(eff),
        .can_go_back = can_go_back(),
        .is_submenu_open = m_submenu_popup.is_open(),
        .left_menu_viewport = menu_vp,
        .left_menu_total_height = total_menu_h,
        .menu_scroll_ctrl = &m_menu_scroll_ctrl,
        .hovered_chrome = m_hovered_chrome,
        .pressed_chrome = m_pressed_chrome,
        .hovered_row = m_hovered_row,
        .hovered_in_footer = m_hovered_in_footer,
        .pressed_row = m_pressed_row,
        .pressed_in_footer = m_pressed_in_footer,
        .hovered_top = m_hovered_top,
        .pressed_top = m_pressed_top,
        .has_reveal_cursor = m_has_reveal_cursor,
        .reveal_cursor = m_reveal_cursor,
        .is_item_or_child_selected = [this](const NavigationViewItem& it, bool children_vis) {
            return is_item_or_child_selected(it, children_vis);
        }
    };

    if (!pane_only) {
        m_style->paint_content_area(ctx, state, tokens, theme);
        if (eff == NavigationPaneDisplayMode::Left && m_content_box && !m_submenu_popup.is_open()) {
            const Rect body = state.content_body_rect;
            const Rect body_px = ctx.chart_blit_rect_px(body);
            const int32_t cur_left_px = static_cast<int32_t>(std::lround(body_px.min_x));
            if (m_pane_slide_can_blit && content_was_clean && m_prev_content_left_px >= 0 &&
                ctx.chart_scroll_blit_hint().region_count == 0 && !ctx.chart_scroll_blit_hint().blocked &&
                !ctx.scroll_blit_hint().valid) {
                const int32_t dx_px = cur_left_px - m_prev_content_left_px;
                if (dx_px != 0) {
                    const float corner_pad = tokens.content_radius + 2.0f;
                    const float min_left_logical = std::min(
                        static_cast<float>(m_prev_content_left_px) / rscale - ctx.current_offset().x,
                        body.min_x) + corner_pad;
                    const float blit_x0 = std::max(0.0f, min_left_logical);
                    const float blit_y0 = body.min_y + 2.0f;
                    const float blit_x1 = body.max_x - 1.0f;
                    const float blit_y1 = body.max_y - 1.0f;
                    if (blit_x1 - blit_x0 > 64.0f && blit_y1 - blit_y0 > 32.0f) {
                        (void)ctx.report_chart_scroll_blit(
                            Rect::from_xywh(blit_x0, blit_y0, blit_x1 - blit_x0, blit_y1 - blit_y0),
                            dx_px);
                    }
                }
            }
            m_prev_content_left_px = m_pane_slide_active ? cur_left_px : -1;
            m_last_content_dirty_gen = m_content_box->dirty_gen();
            m_has_last_content_dirty_gen = true;
        } else {
            m_prev_content_left_px = -1;
            m_has_last_content_dirty_gen = false;
        }
    }

    const size_t pre_pane_prims = ctx.recorded_primitive_count();
    if (eff == NavigationPaneDisplayMode::Top) {
        m_style->paint_top_nav(ctx, state, tokens, theme, *this);
    } else {
        m_style->paint_left_pane(ctx, state, tokens, theme, *this);
        if (!pane_only && !is_overlay_pane(eff) && !m_submenu_popup.is_open()) {
            const float target_anim = m_data.is_pane_open ? 1.0f : 0.0f;
            if (std::abs(m_pane_open_anim - target_anim) <= 0.001f && !m_menu_scroll_ctrl.physics().is_animating()) {
                ctx.register_local_widget_repaint(
                    this,
                    Rect::from_xywh(0.0f, 0.0f, std::ceil(pane_w) + 1.0f, size().y),
                    pre_pane_prims,
                    ctx.recorded_primitive_count());
            }
        }
    }
}

} // namespace ktui

namespace ktui {

RenderNavigationView::ChromeButton RenderNavigationView::hit_test_chrome(PointF p, NavigationPaneDisplayMode eff) const noexcept {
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

void RenderNavigationView::activate_item(const NavigationViewItem& item, NavigationPaneDisplayMode eff,
                       bool is_settings, PointF flyout_anchor, bool flyout_below) {
    if (item.disabled() || item.kind() != NavigationItemKind::Item) return;

    if (is_settings) {
        if (m_style) m_style->on_settings_activated(*this);
        m_last_anim_time = std::chrono::steady_clock::now();
    }

    // 含子项时:
    // - Compact / Top 模式下直接弹出 WinUI 3 浮层子菜单，绝不强行展开侧边栏！
    // - Expanded 模式下在侧边栏内就地展开/折叠子项
    if (!item.children().empty()) {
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
                mi.expanded(!mi.expanded());
                sync_expand_anims();
                m_last_anim_time = std::chrono::steady_clock::now();
                mark_needs_paint();
                return;
            }
        }
    }

    close_submenu_flyout();
    if (item.on_click()) {
        auto cb = item.on_click();
        cb();
    }
    if (item.selects_on_invoked()) {
        set_selected_id(item.effective_id(), true, true);
    }
    if (is_overlay_pane(eff) && m_data.is_pane_open) {
        set_pane_open(false, true);
    }
}

void RenderNavigationView::setup_behavior() {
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
                        std::abs(m_reveal_cursor.x - e.local_position.x) >= 1.5f ||
                        std::abs(m_reveal_cursor.y - e.local_position.y) >= 1.5f) {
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
        bool hover_changed = (cb != m_hovered_chrome || r_idx != m_hovered_row ||
                              r_footer != m_hovered_in_footer || hov_settings != m_settings_hovered);
        bool need_paint = hover_changed;
        if (hover_changed) {
            m_hovered_chrome = cb;
            m_hovered_row = r_idx;
            m_hovered_in_footer = r_footer;
            m_settings_hovered = hov_settings;
            m_last_anim_time = std::chrono::steady_clock::now();
        }
        bool reveal_changed = false;
        if (ThemeContext::current().resolve_pointer_reveal(m_data.enable_pointer_reveal) && !e.is_touch()) {
            const bool over_nav = (e.local_position.x <= pane_w || cb != ChromeButton::None || r_idx >= 0);
            if (over_nav) {
                if (!m_has_reveal_cursor ||
                    std::abs(m_reveal_cursor.x - e.local_position.x) >= 1.5f ||
                    std::abs(m_reveal_cursor.y - e.local_position.y) >= 1.5f) {
                    m_has_reveal_cursor = true;
                    m_reveal_cursor = e.local_position;
                    reveal_changed = true;
                    need_paint = true;
                }
            } else if (m_has_reveal_cursor) {
                m_has_reveal_cursor = false;
                reveal_changed = true;
                need_paint = true;
            }
        }
        if (need_paint) {
            m_pane_local_dirty = true;
            if (!hover_changed && reveal_changed && m_has_reveal_cursor) {
                m_pane_reveal_only_dirty = true;
            } else {
                m_pane_reveal_only_dirty = false;
            }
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
            m_pane_local_dirty = true;
            m_pane_reveal_only_dirty = false;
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
                if (e.keyboard_initiated) {
                    scroll_kbd_target_into_view(targets[static_cast<size_t>(m_kbd_focus_idx)], eff);
                }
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
            if (row.item && !row.item->children().empty()) {
                bool want_expand = (lk == LogicalKey::arrow_right);
                for (auto& mi : m_data.menu_items) {
                    if (mi.effective_id() == row.item->effective_id()) {
                        mi.expanded(want_expand);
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

void RenderNavigationView::update_animations() {
    auto now = std::chrono::steady_clock::now();
    if (m_last_anim_time.time_since_epoch().count() == 0) {
        m_last_anim_time = now;
    }
    float dt = std::clamp(std::chrono::duration<float>(now - m_last_anim_time).count(), 0.0f, 0.05f);
    m_last_anim_time = now;

    bool animating = false;

    // 1. 面板展开/收起动画 (200ms)
    m_pane_slide_can_blit = false;
    float target_open = m_data.is_pane_open ? 1.0f : 0.0f;
    if (!MotionSettings::animations_enabled()) {
        if (m_pane_open_anim != target_open) {
            m_pane_open_anim = target_open;
            m_pane_slide_active = false;
            m_prev_content_left_px = -1;
            NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
            if (eff == NavigationPaneDisplayMode::Left && m_content_box) {
                Rect body = compute_content_body_rect(size().x, size().y, eff);
                m_content_box->layout(BoxConstraints::tight(Vec2{std::max(0.0f, body.width()), std::max(0.0f, body.height())}));
                m_content_box->set_offset(Vec2{body.min_x, body.min_y});
            }
        }
    } else if (std::abs(m_pane_open_anim - target_open) > 0.004f) {
        m_pane_open_anim += (target_open - m_pane_open_anim) * std::min(1.0f, dt * 18.0f);
        const bool finished = (std::abs(m_pane_open_anim - target_open) <= 0.004f);
        if (finished) {
            m_pane_open_anim = target_open;
        }
        NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        if (eff == NavigationPaneDisplayMode::Left && m_content_box) {
            Rect body = compute_content_body_rect(size().x, size().y, eff);
            if (finished) {
                const bool width_matches = m_pane_slide_active &&
                    std::abs(m_pane_slide_locked_w - body.width()) <= 0.5f;
                m_pane_slide_active = false;
                if (width_matches) {
                    m_content_box->set_offset(Vec2{body.min_x, body.min_y});
                    m_pane_slide_can_blit = true;
                } else {
                    m_prev_content_left_px = -1;
                    m_content_box->layout(BoxConstraints::tight(Vec2{std::max(0.0f, body.width()), std::max(0.0f, body.height())}));
                    m_content_box->set_offset(Vec2{body.min_x, body.min_y});
                }
            } else {
                const float wide_w = std::max(0.0f, size().x - m_data.compact_pane_length);
                if (!m_pane_slide_active) {
                    m_pane_slide_active = true;
                    if (target_open < 0.5f && std::abs(m_content_box->size().x - wide_w) > 0.5f) {
                        // 折叠动画首帧：先按最终展开内容宽度排版一次，后续所有帧刚体左滑零重排 + GPU 水平 Blit
                        m_pane_slide_locked_w = wide_w;
                        m_prev_content_left_px = -1;
                        m_content_box->layout(BoxConstraints::tight(Vec2{wide_w, std::max(0.0f, body.height())}));
                    } else {
                        // 展开动画首帧：保持当前宽布局刚体右滑零重排 + GPU 水平 Blit，结束时一次性收窄排版
                        m_pane_slide_locked_w = m_content_box->size().x;
                        m_pane_slide_can_blit = true;
                    }
                } else {
                    m_pane_slide_can_blit = true;
                }
                m_content_box->set_offset(Vec2{body.min_x, body.min_y});
            }
        }
        animating = true;
    } else {
        m_pane_open_anim = target_open;
        m_pane_slide_active = false;
        m_prev_content_left_px = -1;
    }

    // 1.5 先推进菜单列表滚动并将滚动位移直接同步至小蓝条，确保滚动时零拖尾、零延迟
    if (m_menu_scroll_ctrl.update_frame(m_hovered_row >= 0)) animating = true;
    {
        float cur_scroll = m_menu_scroll_ctrl.offset();
        float dscroll = cur_scroll - m_pill_last_scroll_y;
        if (m_style) m_style->on_scroll_delta(dscroll);
        m_pill_last_scroll_y = cur_scroll;
    }

    // 2. 视觉动画推进委托给样式层 (弹性指示条 / 设置齿轮旋转 / 页面切换进场)
    if (m_style && m_style->tick_visual_animations(dt, m_settings_hovered)) {
        animating = true;
    }

    // 5. 左侧可折叠父级菜单手风琴展开/收起平滑动画 + 箭头 180° 旋转
    for (const auto& mi : m_data.menu_items) {
        if (mi.kind() != NavigationItemKind::Item || mi.children().empty()) continue;
        const std::string& id = mi.effective_id();
        float target = mi.expanded() ? 1.0f : 0.0f;
        bool found = false;
        for (auto& kv : m_expand_anims) {
            if (kv.first == id) {
                found = true;
                if (!MotionSettings::animations_enabled()) {
                    kv.second = target;
                } else if (std::abs(kv.second - target) > 0.004f) {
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

namespace ktui {

InputMessageResult RenderNavigationView::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack:
            if (msg.back_phase == SystemBackPhase::Commit) {
                if (is_submenu_open()) {
                    close_submenu_flyout();
                    return InputMessageResult::Handled;
                }
                if (m_data.is_pane_open &&
                    is_overlay_pane(effective_display_mode())) {
                    set_pane_open(false, true);
                    return InputMessageResult::Handled;
                }
            }
            return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderNavigationView::set_search_options(bool visible, std::string placeholder) {
    m_data.is_search_box_visible = visible;
    m_data.search_placeholder = std::move(placeholder);
    if (visible && !m_search_box) {
        m_search_box = make_render_node<RenderAutoSuggestBox>();
        append_child(m_search_box.get());
    } else if (!visible && m_search_box) {
        detach_owned_child(m_search_box);
        m_search_box.reset();
    }
    rebuild_search_items();
    mark_needs_layout();
}

void RenderNavigationView::set_menu_items(std::vector<NavigationViewItem> items) {
    m_data.menu_items = std::move(items);
    if (m_data.selected_id.empty()) {
        for (const auto& it : m_data.menu_items) {
            if (it.kind() == NavigationItemKind::Item && !it.disabled()) {
                m_data.selected_id = it.effective_id();
                m_history.clear();
                m_history.push_back(m_data.selected_id);
                break;
            }
        }
    }
    rebuild_flat_items();
    rebuild_search_items();
    mark_needs_layout();
}

void RenderNavigationView::set_selected_id(const std::string& id, bool notify, bool record_history) {
    if (id.empty() || m_data.selected_id == id) return;

    if (m_page_builder) {
        auto w = m_page_builder(id);
        if (!w) {
            if (notify && m_data.on_selection_changed) {
                m_data.on_selection_changed(id);
            }
            return;
        }
        m_data.selected_id = id;
        if (record_history) {
            if (m_history.empty() || m_history.back() != id) {
                m_history.push_back(id);
                if (m_history.size() > 32) m_history.erase(m_history.begin());
            }
        }
        if (m_style) m_style->on_selection_changed(*this);
        m_last_anim_time = std::chrono::steady_clock::now();
        set_content_widget(std::move(w));
    } else {
        m_data.selected_id = id;
        if (record_history) {
            if (m_history.empty() || m_history.back() != id) {
                m_history.push_back(id);
                if (m_history.size() > 32) m_history.erase(m_history.begin());
            }
        }
        if (m_style) m_style->on_selection_changed(*this);
        m_last_anim_time = std::chrono::steady_clock::now();
    }
    if (notify && m_data.on_selection_changed) {
        m_data.on_selection_changed(id);
    }
    mark_needs_paint();
}

bool RenderNavigationView::go_back() {
    if (m_data.on_back_requested) {
        m_data.on_back_requested();
        return true;
    }
    if (m_history.size() > 1) {
        m_history.pop_back();
        std::string prev = m_history.back();
        set_selected_id(prev, true, false);
        return true;
    }
    return false;
}

void RenderNavigationView::set_pane_display_mode(NavigationPaneDisplayMode mode) {
    if (m_data.pane_display_mode != mode) {
        close_submenu_flyout();
        m_has_reveal_cursor = false;
        m_data.pane_display_mode = mode;
        m_last_auto_mode = NavigationPaneDisplayMode::Auto;
        if (mode == NavigationPaneDisplayMode::LeftCompact || mode == NavigationPaneDisplayMode::LeftMinimal) {
            m_data.is_pane_open = false;
            m_pane_open_anim = 0.0f;
        } else if (mode == NavigationPaneDisplayMode::Left) {
            m_data.is_pane_open = true;
            m_pane_open_anim = 1.0f;
        }
        if (m_style) m_style->reset_pill();
        mark_needs_layout();
        mark_needs_paint();
    }
}

void RenderNavigationView::set_pane_open(bool open, bool notify) {
    if (m_data.is_pane_open != open) {
        close_submenu_flyout();
        m_has_reveal_cursor = false;
        if (!open) {
            m_saved_expanded_scroll_y = m_menu_scroll_ctrl.offset();
            m_restore_expanded_scroll = false;
            if (m_search_box) {
                m_search_box->close_popup();
                if (Window* win = Window::for_node(this)) {
                    RenderBox* focused = win->focus_manager().focused_node();
                    for (RenderNode* n = focused; n != nullptr; n = n->parent()) {
                        if (n == m_search_box.get()) {
                            win->focus_manager().clear_focus();
                            win->sync_ime_state();
                            break;
                        }
                    }
                }
            }
        } else {
            m_restore_expanded_scroll = true;
        }
        m_data.is_pane_open = open;
        if (!m_has_painted_once) {
            m_pane_open_anim = open ? 1.0f : 0.0f;
            m_pane_slide_active = false;
            m_pane_slide_can_blit = false;
            m_prev_content_left_px = -1;
        }
        m_last_anim_time = std::chrono::steady_clock::now();
        if (notify && m_data.on_pane_toggled) {
            m_data.on_pane_toggled(open);
        }
        mark_needs_layout();
    }
}

void RenderNavigationView::set_chrome_options(bool back_visible, bool back_enabled, bool toggle_visible,
                            bool settings_visible, std::string settings_label,
                            std::string pane_title, std::string header,
                            float open_len, float compact_len,
                            float compact_thresh, float expanded_thresh) {
    m_data.is_back_button_visible = back_visible;
    m_data.is_back_enabled = back_enabled;
    m_data.is_pane_toggle_button_visible = toggle_visible;
    m_data.is_settings_visible = settings_visible;
    m_data.settings_label = std::move(settings_label);
    m_data.pane_title = std::move(pane_title);
    m_data.header = std::move(header);
    if (open_len > 100.0f) m_data.open_pane_length = open_len;
    if (compact_len >= 36.0f) m_data.compact_pane_length = compact_len;
    if (compact_thresh > 0.0f) m_data.compact_mode_threshold_width = compact_thresh;
    if (expanded_thresh > 0.0f) m_data.expanded_mode_threshold_width = expanded_thresh;
    rebuild_flat_items();
    rebuild_search_items();
    mark_needs_layout();
}

void RenderNavigationView::set_content_box(std::shared_ptr<RenderBox> box) {
    if (m_content_box == box) return;
    m_pane_slide_active = false;
    m_pane_slide_can_blit = false;
    m_prev_content_left_px = -1;
    m_has_last_content_dirty_gen = false;
    replace_owned_child(m_content_box, std::move(box));
}

void RenderNavigationView::perform_layout() {
    m_pane_slide_active = false;
    m_pane_slide_can_blit = false;
    m_prev_content_left_px = -1;
    m_has_last_content_dirty_gen = false;
    float w = std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 800.0f;
    float h = std::isfinite(m_constraints.max_height) ? m_constraints.max_height : 600.0f;
    set_size(Vec2{w, h});

    NavigationPaneDisplayMode eff = compute_effective_mode(w);
    if (m_data.pane_display_mode == NavigationPaneDisplayMode::Auto && eff != m_last_auto_mode) {
        m_last_auto_mode = eff;
        bool should_open = (eff == NavigationPaneDisplayMode::Left);
        m_data.is_pane_open = should_open;
        m_pane_open_anim = should_open ? 1.0f : 0.0f;
    }

    if (eff != NavigationPaneDisplayMode::Top) {
        float pw = current_pane_width(eff);
        if (m_search_box && m_data.is_search_box_visible) {
            float sy = compute_left_search_top();
            m_search_box->layout(BoxConstraints::tight(Vec2{std::max(60.0f, pw - 20.0f), 32.0f}), false);
            m_search_box->set_offset(Vec2{10.0f, sy});
        }
        Rect menu_vp = compute_left_menu_viewport(h, pw);
        float total_menu_h = compute_left_menu_total_height();
        m_menu_scroll_ctrl.physics().set_viewport_extent(menu_vp.height());
        m_menu_scroll_ctrl.physics().set_max_scroll(std::max(0.0f, total_menu_h - menu_vp.height()));
    }

    Rect content_rect = compute_content_body_rect(w, h, eff);
    if (m_content_box) {
        BoxConstraints cc = BoxConstraints::tight(Vec2{
            std::max(0.0f, content_rect.width()),
            std::max(0.0f, content_rect.height())
        });
        m_content_box->layout(cc);
        m_content_box->set_offset(Vec2{content_rect.min_x, content_rect.min_y});
    }
}

bool RenderNavigationView::hit_test(HitTestResult& result, PointF local_position) {
    if (local_position.x < 0.0f || local_position.y < 0.0f ||
        local_position.x > size().x || local_position.y > size().y) {
        return false;
    }

    const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
    const bool overlay_active = is_overlay_pane(eff) && m_pane_open_anim > 0.05f;
    const float pane_w = current_pane_width(eff);

    if (eff == NavigationPaneDisplayMode::Top) {
        if (local_position.y <= 44.0f) {
            result.add(this, local_position);
            return true;
        }
    } else {
        if (m_search_box && m_data.is_search_box_visible && m_data.is_pane_open && m_pane_open_anim > 0.5f && local_position.x <= pane_w) {
            Vec2 soff = m_search_box->offset();
            PointF spos{local_position.x - soff.x, local_position.y - soff.y};
            if (m_search_box->hit_test(result, spos)) {
                return true;
            }
        }
        if (local_position.x <= pane_w || overlay_active) {
            result.add(this, local_position);
            return true;
        }
        if (eff == NavigationPaneDisplayMode::LeftMinimal && local_position.x <= 88.0f && local_position.y <= 44.0f) {
            result.add(this, local_position);
            return true;
        }
    }

    if (m_content_box) {
        Vec2 off = m_content_box->offset();
        PointF child_pos{local_position.x - off.x, local_position.y - off.y};
        if (m_content_box->hit_test(result, child_pos)) {
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

bool RenderNavigationView::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (local_position.x < 0.0f || local_position.y < 0.0f ||
        local_position.x > size().x || local_position.y > size().y) {
        return false;
    }

    const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
    const bool overlay_active = is_overlay_pane(eff) && m_pane_open_anim > 0.05f;
    const float pane_w = current_pane_width(eff);

    if (eff == NavigationPaneDisplayMode::Top) {
        if (local_position.y <= 44.0f) {
            result.add(this, local_position);
            return true;
        }
    } else {
        if (m_search_box && m_data.is_search_box_visible && m_data.is_pane_open && m_pane_open_anim > 0.5f && local_position.x <= pane_w) {
            Vec2 soff = m_search_box->offset();
            PointF spos{local_position.x - soff.x, local_position.y - soff.y};
            if (m_search_box->hit_test_touch(result, spos)) {
                return true;
            }
        }
        if (local_position.x <= pane_w || overlay_active) {
            result.add(this, local_position);
            return true;
        }
        if (eff == NavigationPaneDisplayMode::LeftMinimal && local_position.x <= 88.0f && local_position.y <= 44.0f) {
            result.add(this, local_position);
            return true;
        }
    }

    if (m_content_box) {
        Vec2 off = m_content_box->offset();
        PointF child_pos{local_position.x - off.x, local_position.y - off.y};
        if (m_content_box->hit_test_touch(result, child_pos)) {
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

void RenderNavigationView::sync_expand_anims() {
    m_expand_anims.erase(
        std::remove_if(m_expand_anims.begin(), m_expand_anims.end(),
                       [&](const auto& kv) {
                           for (const auto& item : m_data.menu_items) {
                               if (item.kind() == NavigationItemKind::Item && !item.children().empty() &&
                                   item.effective_id() == kv.first) {
                                   return false;
                               }
                           }
                           return true;
                       }),
        m_expand_anims.end());
    for (const auto& item : m_data.menu_items) {
        if (item.kind() == NavigationItemKind::Item && !item.children().empty()) {
            const std::string& id = item.effective_id();
            bool exists = false;
            for (const auto& kv : m_expand_anims) {
                if (kv.first == id) { exists = true; break; }
            }
            if (!exists) {
                m_expand_anims.emplace_back(id, item.expanded() ? 1.0f : 0.0f);
            }
        }
    }
}

NavigationPaneDisplayMode RenderNavigationView::compute_effective_mode(float total_w) const noexcept {
    if (m_data.pane_display_mode != NavigationPaneDisplayMode::Auto) {
        return m_data.pane_display_mode;
    }
    if (total_w >= m_data.expanded_mode_threshold_width) {
        return NavigationPaneDisplayMode::Left;
    }
    if (total_w >= m_data.compact_mode_threshold_width) {
        return NavigationPaneDisplayMode::LeftCompact;
    }
    return NavigationPaneDisplayMode::LeftMinimal;
}

bool RenderNavigationView::is_item_or_child_selected(const NavigationViewItem& item, bool children_visible) const noexcept {
    if (item.kind() != NavigationItemKind::Item) return false;
    if (item.effective_id() == m_data.selected_id) return true;
    if (!children_visible && !item.children().empty()) {
        for (const auto& c : item.children()) {
            if (c.effective_id() == m_data.selected_id) return true;
        }
    }
    return false;
}

void RenderNavigationView::rebuild_flat_items() {
    sync_expand_anims();
    m_main_rows.clear();
    m_footer_rows.clear();
    m_settings_item = NavigationViewItem(m_data.settings_id, m_data.settings_label, NavigationIcon::Settings)
        .icon_painter(m_data.settings_icon_painter);

    for (const auto& item : m_data.menu_items) {
        float rh = (item.kind() == NavigationItemKind::Separator) ? 13.0f
                 : (item.kind() == NavigationItemKind::Header ? 30.0f : 36.0f);
        m_main_rows.push_back(FlatRow{&item, nullptr, 0, false, false, rh});
        if (item.kind() == NavigationItemKind::Item && !item.children().empty()) {
            for (const auto& child : item.children()) {
                m_main_rows.push_back(FlatRow{&child, &item, 1, false, false, 34.0f});
            }
        }
    }

    for (const auto& item : m_data.footer_items) {
        float rh = (item.kind() == NavigationItemKind::Separator) ? 13.0f : 36.0f;
        m_footer_rows.push_back(FlatRow{&item, nullptr, 0, true, false, rh});
    }
    if (m_data.is_settings_visible) {
        m_footer_rows.push_back(FlatRow{&m_settings_item, nullptr, 0, true, true, 36.0f});
    }
}

void RenderNavigationView::collect_searchable(const std::vector<NavigationViewItem>& items,
                            std::vector<std::string>& labels,
                            std::vector<std::pair<std::string, std::string>>& pairs) const {
    for (const auto& it : items) {
        if (it.kind() == NavigationItemKind::Item && !it.disabled()) {
            if (it.children().empty()) {
                labels.push_back(it.label());
                pairs.emplace_back(it.label(), it.effective_id());
            } else {
                collect_searchable(it.children(), labels, pairs);
            }
        }
    }
}

void RenderNavigationView::rebuild_search_items() {
    if (!m_search_box || !m_data.is_search_box_visible) return;
    std::vector<std::string> labels;
    m_search_map.clear();
    collect_searchable(m_data.menu_items, labels, m_search_map);
    collect_searchable(m_data.footer_items, labels, m_search_map);

    const WeakBoxRef<RenderNavigationView> self(this);
    auto navigate_by_label = [self](const std::string& chosen) {
        auto* nav = self.get();
        if (!nav) return;
        std::string target_id;
        for (const auto& kv : nav->m_search_map) {
            if (kv.first == chosen) { target_id = kv.second; break; }
        }
        if (target_id.empty() && !chosen.empty()) {
            // 子串回退匹配首项
            std::string q = chosen;
            for (char& c : q) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            for (const auto& kv : nav->m_search_map) {
                std::string low = kv.first;
                for (char& c : low) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                if (low.find(q) != std::string::npos) { target_id = kv.second; break; }
            }
        }
        if (!target_id.empty()) {
            nav->set_selected_id(target_id, true, true);
            if (auto* cur = self.get(); cur && cur->m_search_box) cur->m_search_box->set_text_value("");
        }
    };

    m_search_box->set_properties(
        m_search_box->text(),
        m_data.search_placeholder,
        "",
        std::move(labels),
        std::max(80.0f, m_data.open_pane_length - 20.0f),
        false,
        nullptr,
        navigate_by_label,
        navigate_by_label);
}

float RenderNavigationView::compute_left_menu_total_height() const noexcept {
    float y = 2.0f;
    const bool compact_hide = (m_pane_open_anim < 0.35f);
    for (const auto& r : m_main_rows) {
        if (compact_hide && (r.depth > 0 || (r.item && r.item->kind() == NavigationItemKind::Header))) {
            continue;
        }
        if (r.depth > 0 && r.parent) {
            float ef = get_expand_anim(r.parent->effective_id(), r.parent->expanded());
            if (ef <= 0.004f) continue;
            y += (r.height + 2.0f) * ef;
        } else {
            y += r.height + 2.0f;
        }
    }
    return y + 4.0f;
}

void RenderNavigationView::close_submenu_flyout() {
    m_submenu_popup.close();
    m_submenu_parent_id.clear();
}

void RenderNavigationView::open_submenu_flyout(const NavigationViewItem& parent, PointF anchor_local, bool below_anchor) {
    if (parent.children().empty()) return;
    std::string pid = parent.effective_id();
    if (m_submenu_popup.is_open() && m_submenu_parent_id == pid) {
        close_submenu_flyout();
        return;
    }
    close_submenu_flyout();

    Window* win = Window::for_node(this);
    if (!win) return;

    const MountedBoxRef<RenderNavigationView> self(this);
    auto flyout = make_render_node<RenderNavigationSubmenuFlyout>(
        parent.children(),
        m_data.selected_id,
        [self](const std::string& chosen_id) {
            auto* nav = self.get();
            if (!nav) return;
            nav->set_selected_id(chosen_id, true, true);
            if (auto* cur = self.get()) cur->close_submenu_flyout();
        });

    Vec2 fsz = flyout->compute_ideal_size();
    Vec2 base = global_offset();
    base.y += win->window_origin_y_for_node(this);
    const bool use_os = win->should_use_os_popup(m_data.popup_mode);
    const Rect bounds = use_os
        ? win->monitor_work_area_in_window_coords()
        : Rect::from_xywh(0.0f, win->titlebar_height(), win->size().x, std::max(0.0f, win->size().y - win->titlebar_height()));

    float gx = base.x + anchor_local.x;
    float gy = base.y + anchor_local.y;
    gx = std::clamp(gx, bounds.min_x + 4.0f, std::max(bounds.min_x + 4.0f, bounds.max_x - fsz.x - 4.0f));
    gy = std::clamp(gy, bounds.min_y + 4.0f, std::max(bounds.min_y + 4.0f, bounds.max_y - fsz.y - 4.0f));

    OverlayEntry entry;
    entry.content = flyout;
    entry.global_pos = Vec2{std::round(gx), std::round(gy)};
    entry.size = fsz;
    entry.dismiss_on_outside_click = true;
    entry.is_modal = false;
    entry.allow_os_popup = true;
    entry.presentation_mode = m_data.popup_mode;

    m_submenu_parent_id = pid;
    if (!m_submenu_popup.open(*win, std::move(entry), [self]() {
            auto* nav = self.get();
            if (!nav) return;
            nav->m_submenu_parent_id.clear();
            nav->m_last_submenu_dismiss = std::chrono::steady_clock::now();
            nav->mark_needs_paint();
        })) {
        m_submenu_parent_id.clear();
    }
}

std::vector<RenderNavigationView::TopItemLayout> RenderNavigationView::compute_top_layouts() const {
    std::vector<TopItemLayout> out;
    float x = 8.0f;
    if (m_data.is_back_button_visible) x += 42.0f;

    for (const auto& item : m_data.menu_items) {
        if (item.kind() != NavigationItemKind::Item) continue;
        Vec2 ts = TextMeasure::measure(item.label(), 13.0f);
        float icon_w = (item.icon() != NavigationIcon::None || item.icon_painter()) ? 22.0f : 0.0f;
        float chev_w = !item.children().empty() ? 14.0f : 0.0f;
        float w = std::ceil(ts.x + icon_w + chev_w + 24.0f);
        out.push_back(TopItemLayout{&item, Rect::from_xywh(x, 4.0f, w, 36.0f), false});
        x += w + 4.0f;
    }

    float rx = size().x - 8.0f;
    if (m_data.is_settings_visible) {
        float w = 38.0f;
        rx -= w;
        out.push_back(TopItemLayout{&m_settings_item, Rect::from_xywh(rx, 4.0f, w, 36.0f), true});
        rx -= 4.0f;
    }
    return out;
}

void RenderNavigationView::hit_test_left_row(PointF p, NavigationPaneDisplayMode eff, int& out_idx, bool& out_footer, float* out_y) const noexcept {
    out_idx = -1;
    out_footer = false;
    const float pane_w = current_pane_width(eff);
    if (p.x < 0.0f || p.x > pane_w) return;

    Rect menu_vp = compute_left_menu_viewport(size().y, pane_w);
    const bool compact_hide = (m_pane_open_anim < 0.35f);

    if (menu_vp.contains(p)) {
        float y = menu_vp.min_y + 2.0f - m_menu_scroll_ctrl.offset();
        const int main_count = static_cast<int>(m_main_rows.size());
        for (int i = 0; i < main_count; ) {
            const auto& row = m_main_rows[static_cast<size_t>(i)];
            if (!row.item) { ++i; continue; }
            if (compact_hide && (row.depth > 0 || row.item->kind() == NavigationItemKind::Header)) { ++i; continue; }

            if (row.depth > 0 && row.parent) {
                const NavigationViewItem* grp_parent = row.parent;
                int j = i;
                float full_h = 0.0f;
                while (j < main_count && m_main_rows[static_cast<size_t>(j)].depth > 0 &&
                       m_main_rows[static_cast<size_t>(j)].parent == grp_parent) {
                    full_h += m_main_rows[static_cast<size_t>(j)].height + 2.0f;
                    ++j;
                }
                float ef = get_expand_anim(grp_parent->effective_id(), grp_parent->expanded());
                if (ef > 0.004f) {
                    float vis_h = full_h * ef;
                    if (p.y >= y && p.y < y + vis_h) {
                        float slide_up = (1.0f - ef) * std::min(16.0f, full_h * 0.25f);
                        float cy = y - slide_up;
                        for (int k = i; k < j; ++k) {
                            const auto& crow = m_main_rows[static_cast<size_t>(k)];
                            if (crow.item && p.y >= cy && p.y <= cy + crow.height) {
                                if (crow.item->kind() == NavigationItemKind::Item && ef > 0.5f) {
                                    out_idx = k;
                                    out_footer = false;
                                    if (out_y) *out_y = cy;
                                }
                                return;
                            }
                            cy += crow.height + 2.0f;
                        }
                        return;
                    }
                    y += vis_h;
                }
                i = j;
                continue;
            }

            if (p.y >= y && p.y <= y + row.height) {
                if (row.item->kind() == NavigationItemKind::Item) {
                    out_idx = i;
                    out_footer = false;
                    if (out_y) *out_y = y;
                }
                return;
            }
            y += row.height + 2.0f;
            ++i;
        }
        return;
    }

    if (!m_footer_rows.empty()) {
        float fy = menu_vp.max_y + 11.0f;
        for (int i = 0; i < static_cast<int>(m_footer_rows.size()); ++i) {
            const auto& row = m_footer_rows[static_cast<size_t>(i)];
            if (!row.item) continue;
            if (p.y >= fy && p.y <= fy + row.height) {
                if (row.item->kind() == NavigationItemKind::Item) {
                    out_idx = i;
                    out_footer = true;
                    if (out_y) *out_y = fy;
                }
                return;
            }
            fy += row.height + 2.0f;
        }
    }
}

std::vector<RenderNavigationView::NavKbdTarget> RenderNavigationView::collect_kbd_targets(NavigationPaneDisplayMode eff) const {
    std::vector<NavKbdTarget> out;
    if (eff == NavigationPaneDisplayMode::Top) {
        if (m_data.is_back_button_visible) {
            out.push_back({NavKbdTargetKind::ChromeBack, -1, Rect::from_xywh(6.0f, 4.0f, 38.0f, 36.0f), 0.0f, 36.0f});
        }
        return out;
    }
    const float pane_w = current_pane_width(eff);
    const bool compact_hide = (m_pane_open_anim < 0.35f);

    // 1. 顶部 Back / Toggle 按钮
    if (m_data.is_back_button_visible && m_data.is_pane_toggle_button_visible) {
        if (m_pane_open_anim > 0.35f) {
            out.push_back({NavKbdTargetKind::ChromeBack, -1, Rect::from_xywh(4.0f, 4.0f, 36.0f, 36.0f), 0.0f, 36.0f});
        }
        float tx = 4.0f + 38.0f * m_pane_open_anim;
        float tw = 40.0f - 4.0f * m_pane_open_anim;
        out.push_back({NavKbdTargetKind::ChromeToggle, -1, Rect::from_xywh(tx, 4.0f, tw, 36.0f), 0.0f, 36.0f});
    } else if (m_data.is_back_button_visible) {
        out.push_back({NavKbdTargetKind::ChromeBack, -1, Rect::from_xywh(4.0f, 4.0f, 40.0f, 36.0f), 0.0f, 36.0f});
    } else if (m_data.is_pane_toggle_button_visible) {
        out.push_back({NavKbdTargetKind::ChromeToggle, -1, Rect::from_xywh(4.0f, 4.0f, 40.0f, 36.0f), 0.0f, 36.0f});
    }

    // 2. 主菜单区可见项
    Rect menu_vp = compute_left_menu_viewport(size().y, pane_w);
    const float scroll_y = m_menu_scroll_ctrl.offset();
    float content_y = 2.0f;
    const int main_count = static_cast<int>(m_main_rows.size());
    for (int i = 0; i < main_count; ) {
        const auto& row = m_main_rows[static_cast<size_t>(i)];
        if (!row.item) { ++i; continue; }
        if (compact_hide && (row.depth > 0 || row.item->kind() == NavigationItemKind::Header)) { ++i; continue; }

        if (row.depth > 0 && row.parent) {
            const NavigationViewItem* grp_parent = row.parent;
            int j = i;
            float full_h = 0.0f;
            while (j < main_count && m_main_rows[static_cast<size_t>(j)].depth > 0 &&
                   m_main_rows[static_cast<size_t>(j)].parent == grp_parent) {
                full_h += m_main_rows[static_cast<size_t>(j)].height + 2.0f;
                ++j;
            }
            float ef = get_expand_anim(grp_parent->effective_id(), grp_parent->expanded());
            if (ef > 0.5f) {
                float cy = content_y;
                for (int k = i; k < j; ++k) {
                    const auto& crow = m_main_rows[static_cast<size_t>(k)];
                    if (crow.item && crow.item->kind() == NavigationItemKind::Item && !crow.item->disabled()) {
                        Rect r = Rect::from_xywh(4.0f, menu_vp.min_y + cy - scroll_y, std::max(1.0f, pane_w - 8.0f), crow.height);
                        out.push_back({NavKbdTargetKind::MainRow, k, r, cy, crow.height});
                    }
                    cy += crow.height + 2.0f;
                }
            }
            content_y += full_h * ef;
            i = j;
            continue;
        }

        if (row.item->kind() == NavigationItemKind::Item && !row.item->disabled()) {
            Rect r = Rect::from_xywh(4.0f, menu_vp.min_y + content_y - scroll_y, std::max(1.0f, pane_w - 8.0f), row.height);
            out.push_back({NavKbdTargetKind::MainRow, i, r, content_y, row.height});
        }
        content_y += row.height + 2.0f;
        ++i;
    }

    // 3. 底部 Footer 项（含 Settings）
    float footer_h = compute_left_footer_height();
    float fy = size().y - footer_h + 6.0f;
    for (int i = 0; i < static_cast<int>(m_footer_rows.size()); ++i) {
        const auto& row = m_footer_rows[static_cast<size_t>(i)];
        if (row.item && row.item->kind() == NavigationItemKind::Item && !row.item->disabled()) {
            Rect r = Rect::from_xywh(4.0f, fy, std::max(1.0f, pane_w - 8.0f), row.height);
            out.push_back({NavKbdTargetKind::FooterRow, i, r, 0.0f, row.height});
        }
        fy += row.height + 2.0f;
    }
    return out;
}

void RenderNavigationView::scroll_kbd_target_into_view(const RenderNavigationView::NavKbdTarget& target, NavigationPaneDisplayMode eff) {
    if (target.kind != NavKbdTargetKind::MainRow) return;
    const float pane_w = current_pane_width(eff);
    Rect menu_vp = compute_left_menu_viewport(size().y, pane_w);
    const float vp_h = menu_vp.height();
    if (vp_h <= 0.0f) return;
    const float total_h = compute_left_menu_total_height();
    const float max_s = std::max(0.0f, total_h - vp_h);
    m_menu_scroll_ctrl.physics().set_viewport_extent(vp_h);
    m_menu_scroll_ctrl.physics().set_max_scroll(max_s);
    if (max_s <= 0.0f) return;

    const float cur = m_menu_scroll_ctrl.offset();
    constexpr float kPad = 8.0f;
    float next = cur;
    if (target.content_y - kPad < cur) {
        next = target.content_y - kPad;
    } else if (target.content_y + target.height + kPad > cur + vp_h) {
        next = target.content_y + target.height + kPad - vp_h;
    } else {
        return;
    }
    next = std::clamp(next, 0.0f, max_s);
    m_menu_scroll_ctrl.jump_to(next);
}

Rect RenderNavigationView::focus_ring_local_rect() const noexcept {
    if (!m_kbd_focused) return Rect{};
    const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
    auto targets = collect_kbd_targets(eff);
    if (m_kbd_focus_idx < 0 || m_kbd_focus_idx >= static_cast<int>(targets.size())) {
        return Rect{};
    }
    Rect r = targets[static_cast<size_t>(m_kbd_focus_idx)].rect;
    if (targets[static_cast<size_t>(m_kbd_focus_idx)].kind == NavKbdTargetKind::MainRow) {
        Rect vp = compute_left_menu_viewport(size().y, current_pane_width(eff));
        r.min_y = std::max(r.min_y, vp.min_y);
        r.max_y = std::min(r.max_y, vp.max_y);
        if (r.max_y <= r.min_y) return Rect{};
    }
    return r;
}

} // namespace ktui
