#include <ktui/widgets/tree_view/tree_view_logic.hpp>

namespace ktui {

InputMessageResult RenderTreeView::handle_input_message(const InputMessage& msg) {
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

bool RenderTreeView::toggle_expand_by_id(const std::string& id) {
    if (TreeViewNode* n = find_node(m_nodes, id)) {
        if (!n->children().empty()) {
            n->is_expanded(!n->is_expanded());
            m_expand_anim_active = true;
            m_last_expand_time = std::chrono::steady_clock::now();
            rebuild_flat_rows();
            mark_needs_layout();
            return true;
        }
    }
    return false;
}

bool RenderTreeView::toggle_check_by_id(const std::string& id) {
    if (TreeViewNode* n = find_node(m_nodes, id)) {
        const CheckState st = compute_check_state(*n);
        set_subtree_checked(*n, st != CheckState::Checked);
        rebuild_flat_rows(true);
        mark_needs_paint();
        if (m_on_checked_changed) m_on_checked_changed(checked_ids());
        return true;
    }
    return false;
}

void RenderTreeView::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<ITreeViewStyle, FluentTreeViewStyle>();
    }
    set_size(m_style->measure(m_style_config, total_rows_height(), !m_columns.empty(), m_constraints, ThemeContext::current()));
    if (!m_user_resized) compute_column_widths();
    clamp_scroll();
}

void RenderTreeView::paint(PaintContext& ctx) {
    if (!is_repaint_boundary()) {
        set_repaint_boundary(true);
    }
    const size_t pre_prims = ctx.recorded_primitive_count();
    if (!m_style) {
        m_style = StyleRegistry::create<ITreeViewStyle, FluentTreeViewStyle>();
    }

    const bool anim_exp_changed = step_expand_animations();
    if (anim_exp_changed) {
        rebuild_flat_rows();
        if (m_style_config.height <= 0.0f) {
            mark_needs_layout();
        }
    }
    const bool anim_scroll_or_bar = m_scroll.update_frame();
    if (m_expand_anim_active || anim_scroll_or_bar) {
        mark_needs_paint();
    }

    TreeViewPaintState ps;
    ps.columns = &m_columns;
    ps.col_widths = &m_col_widths;
    ps.rows = &m_rows;
    ps.selection_mode = m_selection_mode;
    ps.selected_id = &m_selected_id;
    ps.interactive = m_state;
    ps.body_rect = body_rect();
    ps.total_rows_height = total_rows_height();
    ps.expand_anim_active = m_expand_anim_active;
    ps.expand_anim_changed = anim_exp_changed;
    ps.scroll = &m_scroll;
    ps.find_checkbox = [this](const std::string& id) -> RenderCheckbox* { return find_checkbox(id); };

    m_style->paint(ctx, bounds(), ps, m_style_config, ThemeContext::current(), *this);
    ctx.register_local_widget_repaint(this, bounds(), pre_prims, ctx.recorded_primitive_count());
}

void RenderTreeView::compute_column_widths() {
    m_col_widths.assign(m_columns.size(), 120.0f);
    if (m_columns.empty()) return;
    const float avail = std::max(60.0f, size().x - 18.0f);
    float fixed_sum = 0.0f;
    int flex_cnt = 0;
    for (size_t i = 0; i < m_columns.size(); ++i) {
        if (m_columns[i].width() > 0.0f) {
            m_col_widths[i] = m_columns[i].width();
            fixed_sum += m_columns[i].width();
        } else {
            ++flex_cnt;
        }
    }
    if (flex_cnt > 0) {
        const float flex_w = std::max(80.0f, (avail - fixed_sum) / static_cast<float>(flex_cnt));
        for (size_t i = 0; i < m_columns.size(); ++i) {
            if (m_columns[i].width() <= 0.0f) m_col_widths[i] = flex_w;
        }
    }
}

void RenderTreeView::set_columns(std::vector<TreeListColumn> cols) {
    const bool had_cols = !m_columns.empty();
    const bool same_count = (cols.size() == m_columns.size());
    m_columns = std::move(cols);
    if (!same_count) {
        m_user_resized = false;
        compute_column_widths();
    } else if (!m_user_resized) {
        compute_column_widths();
    }
    if (had_cols != !m_columns.empty() || !same_count) {
        clamp_scroll();
        mark_needs_layout();
    }
    mark_needs_paint();
}

bool RenderTreeView::update_column(size_t col_idx, const TreeListColumn& col) {
    if (col_idx >= m_columns.size()) return false;
    const float prev_w = m_columns[col_idx].width();
    m_columns[col_idx] = col;
    if (!m_user_resized && std::abs(prev_w - col.width()) > 0.01f) {
        compute_column_widths();
    }
    mark_needs_paint();
    return true;
}

bool RenderTreeView::set_column_title(size_t col_idx, std::string title) {
    if (col_idx >= m_columns.size()) return false;
    m_columns[col_idx].set_title(std::move(title));
    mark_needs_paint();
    return true;
}

bool RenderTreeView::set_column_icon(size_t col_idx, std::string icon_svg, std::optional<Color> tint) {
    if (col_idx >= m_columns.size()) return false;
    m_columns[col_idx].set_icon_svg(std::move(icon_svg));
    m_columns[col_idx].set_icon_tint(tint);
    mark_needs_paint();
    return true;
}

bool RenderTreeView::set_column_width(size_t col_idx, float width) {
    if (col_idx >= m_columns.size()) return false;
    m_columns[col_idx].set_width(width);
    if (col_idx < m_col_widths.size()) {
        if (width > 0.0f) {
            m_col_widths[col_idx] = std::max(40.0f, width);
            m_user_resized = true;
        } else if (!m_user_resized) {
            compute_column_widths();
        }
    }
    mark_needs_paint();
    return true;
}

void RenderTreeView::insert_column(size_t index, TreeListColumn col) {
    if (index > m_columns.size()) index = m_columns.size();
    const bool had_cols = !m_columns.empty();
    m_columns.insert(m_columns.begin() + static_cast<std::ptrdiff_t>(index), std::move(col));
    if (!m_user_resized) {
        compute_column_widths();
    } else {
        m_col_widths.insert(m_col_widths.begin() + static_cast<std::ptrdiff_t>(index),
                            m_columns[index].width() > 0.0f ? m_columns[index].width() : 120.0f);
    }
    if (!had_cols) {
        clamp_scroll();
        mark_needs_layout();
    }
    mark_needs_paint();
}

bool RenderTreeView::erase_column(size_t index) {
    if (index >= m_columns.size()) return false;
    m_columns.erase(m_columns.begin() + static_cast<std::ptrdiff_t>(index));
    if (index < m_col_widths.size()) {
        m_col_widths.erase(m_col_widths.begin() + static_cast<std::ptrdiff_t>(index));
    }
    if (!m_user_resized) compute_column_widths();
    if (m_columns.empty()) {
        clamp_scroll();
        mark_needs_layout();
    }
    mark_needs_paint();
    return true;
}

bool RenderTreeView::step_expand_recursive(const std::vector<TreeViewNode>& list, float k, bool& changed) {
    bool moving = false;
    for (const auto& n : list) {
        if (!n.children().empty()) {
            const float target = n.is_expanded() ? 1.0f : 0.0f;
            const float cur = get_expand_anim(n.id(), n.is_expanded());
            if (std::abs(cur - target) > 0.008f) {
                set_expand_anim(n.id(), (k >= 0.999f) ? target : (cur + (target - cur) * k));
                if (k < 0.999f) moving = true;
                changed = true;
            } else if (cur != target) {
                set_expand_anim(n.id(), target);
                changed = true;
            }
            if (step_expand_recursive(n.children(), k, changed)) moving = true;
        }
    }
    return moving;
}

bool RenderTreeView::step_expand_animations() {
    if (!m_expand_anim_active) return false;
    const auto now = std::chrono::steady_clock::now();
    const float dt = std::clamp(std::chrono::duration<float>(now - m_last_expand_time).count(), 0.001f, 0.05f);
    m_last_expand_time = now;
    const float k = MotionSettings::animations_enabled() ? (1.0f - std::exp(-dt * 18.0f)) : 1.0f;
    bool changed = false;
    const bool moving = step_expand_recursive(m_nodes, k, changed);
    m_expand_anim_active = moving;
    return changed;
}

CheckState RenderTreeView::compute_check_state(const TreeViewNode& node) {
    if (node.children().empty()) return node.is_checked() ? CheckState::Checked : CheckState::Unchecked;
    bool all_checked = true;
    bool any_checked = false;
    for (const auto& c : node.children()) {
        const CheckState cs = compute_check_state(c);
        if (cs != CheckState::Checked) all_checked = false;
        if (cs != CheckState::Unchecked) any_checked = true;
    }
    if (all_checked) return CheckState::Checked;
    if (any_checked) return CheckState::Indeterminate;
    return CheckState::Unchecked;
}

void RenderTreeView::collect_checked(const std::vector<TreeViewNode>& list, std::vector<std::string>& out) {
    for (const auto& n : list) {
        if (n.children().empty()) {
            if (n.is_checked()) out.push_back(n.id());
        } else {
            if (compute_check_state(n) == CheckState::Checked) out.push_back(n.id());
            collect_checked(n.children(), out);
        }
    }
}

void RenderTreeView::sync_checkbox_node(const std::string& id, CheckState cs, bool animate) {
    auto* existing = find_checkbox(id);
    if (!existing) {
        auto cb = make_render_node<RenderCheckbox>();
        cb->set_three_state(true);
        cb->layout(BoxConstraints::tight(Vec2{18.0f, 18.0f}));
        cb->set_state(cs);
        m_checkboxes.emplace_back(id, std::move(cb));
    } else if (existing->state() != cs) {
        (void)animate;
        existing->set_state(cs);
    }
}

void RenderTreeView::flatten_recursive(std::vector<TreeViewNode>& list, int depth, bool animate_cb, float parent_scale, bool parent_collapsing) {
    for (auto& n : list) {
        const CheckState cs = (m_selection_mode == TreeViewSelectionMode::Multiple)
            ? compute_check_state(n) : CheckState::Unchecked;
        if (m_selection_mode == TreeViewSelectionMode::Multiple) {
            sync_checkbox_node(n.id(), cs, animate_cb);
        }
        const float anim = !n.children().empty() ? get_expand_anim(n.id(), n.is_expanded()) : 0.0f;
        m_rows.push_back(TreeViewFlatRow{&n, depth, cs, parent_scale, anim, parent_collapsing});
        if (!n.children().empty()) {
            if (n.is_expanded() || anim > 0.01f) {
                const float child_scale = parent_scale * (n.is_expanded() ? std::max(0.02f, anim) : anim);
                flatten_recursive(n.children(), depth + 1, animate_cb, child_scale, parent_collapsing || !n.is_expanded());
            }
        }
    }
}

int RenderTreeView::hit_row(Vec2 local) const noexcept {
    const Rect vp = body_rect();
    if (!vp.contains(local)) return -1;
    const float target_y = local.y - vp.min_y - 4.0f + m_scroll.offset();
    if (target_y < 0.0f) return -1;
    const float rh_base = row_height();
    float acc = 0.0f;
    for (size_t i = 0; i < m_rows.size(); ++i) {
        const float rh = rh_base * m_rows[i].height_scale;
        if (target_y >= acc && target_y < acc + rh) return static_cast<int>(i);
        acc += rh;
    }
    return -1;
}

void RenderTreeView::setup_behavior() {
    m_scroll.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() { return body_rect(); },
        .get_content_height = [this]() { return total_rows_height() + 8.0f; },
        .on_scroll_changed = nullptr,
        .can_start_touch_drag = [this](const PointerEvent& e) { return body_rect().contains(e.local_position); },
        .line_step = 68.0f,
        .enable_touch_drag = true
    });

    auto activate_row_at = [this](PointF local_pos, bool is_touch) {
        const int idx = hit_row(local_pos);
        if (idx < 0 || idx >= static_cast<int>(m_rows.size())) return;

        TreeViewFlatRow& row = m_rows[static_cast<size_t>(idx)];
        const float chev_x0 = 4.0f + 10.0f + static_cast<float>(row.depth) * indent_width();
        const float chev_x1 = chev_x0 + 22.0f;
        const float chev_pad_l = is_touch ? 12.0f : 4.0f;
        const float chev_pad_r = is_touch ? 14.0f : 0.0f;

        if (!row.node->children().empty() &&
            local_pos.x >= chev_x0 - chev_pad_l && local_pos.x <= chev_x1 + chev_pad_r) {
            row.node->is_expanded(!row.node->is_expanded());
            m_expand_anim_active = true;
            m_last_expand_time = std::chrono::steady_clock::now();
            rebuild_flat_rows();
            mark_needs_layout();
            return;
        }

        if (m_selection_mode == TreeViewSelectionMode::Multiple) {
            const CheckState st = compute_check_state(*row.node);
            set_subtree_checked(*row.node, st != CheckState::Checked);
            rebuild_flat_rows(true);
            mark_needs_paint();
            if (m_on_checked_changed) m_on_checked_changed(checked_ids());
            return;
        }

        if (m_selection_mode == TreeViewSelectionMode::Single) {
            if (m_selected_id != row.node->id()) {
                m_selected_id = row.node->id();
                if (m_style) m_style->on_selection_changed(*this);
            }
            mark_needs_paint();
            if (m_on_selection_changed) m_on_selection_changed(row.node->id(), row.node->label());
        }
    };

    m_col_resize_drag.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (e.button != PointerButton::Primary) return false;
        const int hdiv = hit_header_divider(e.local_position);
        return hdiv >= 0 && hdiv < static_cast<int>(m_col_widths.size());
    };
    m_col_resize_drag.should_eager_accept_on_down = [](const PointerEvent&) { return true; };
    m_col_resize_drag.on_start = [this](const DragStartDetails& d) {
        m_arena_resize_active = true;
        const int hdiv = hit_header_divider(d.local_position);
        if (hdiv >= 0 && hdiv < static_cast<int>(m_col_widths.size())) {
            m_state.resizing_col = hdiv;
            m_resize_start_x = d.local_position.x;
            m_resize_start_w = m_col_widths[static_cast<size_t>(hdiv)];
        }
    };
    m_col_resize_drag.on_update = [this](const DragUpdateDetails& d) {
        if (m_state.resizing_col >= 0 && m_state.resizing_col < static_cast<int>(m_col_widths.size())) {
            const float dx = d.local_position.x - m_resize_start_x;
            m_col_widths[static_cast<size_t>(m_state.resizing_col)] = std::max(64.0f, m_resize_start_w + dx);
            m_user_resized = true;
            mark_needs_paint();
        }
    };
    m_col_resize_drag.on_end = [this](const DragEndDetails&) {
        m_arena_resize_active = false;
        m_state.resizing_col = -1;
        mark_needs_paint();
    };
    m_col_resize_drag.on_cancel = [this]() {
        m_arena_resize_active = false;
        m_state.resizing_col = -1;
        mark_needs_paint();
    };
    add_recognizer(&m_col_resize_drag);

    m_item_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (e.button != PointerButton::Primary) return false;
        if (hit_header_divider(e.local_position) >= 0) return false;
        if (m_scroll.hit_test_scrollbar(e.local_position, e.device_kind)) return false;
        return hit_row(e.local_position) >= 0;
    };
    m_item_tap.on_tap_down = [this](const PointerEvent&) { m_arena_tap_active = true; };
    m_item_tap.on_tap = [this, activate_row_at](const PointerEvent& e) {
        if (e.is_touch() && m_state.hovered_row != -1) {
            update_checkbox_hover(m_state.hovered_row, false);
            m_state.hovered_row = -1;
        }
        activate_row_at(e.local_position, e.is_touch());
    };
    m_item_tap.on_tap_cancel = [this]() { m_arena_tap_active = false; };
    add_recognizer(&m_item_tap);

    on_pointer_enter = [this](PointerEvent&) { m_scroll.handle_pointer_enter(false); };
    on_pointer_scroll = [this](PointerEvent& e) { m_scroll.handle_pointer_wheel(e); };
    on_pointer_hover = [this](PointerEvent& e) {
        bool sb_consumed = false;
        m_scroll.handle_pointer_hover(e, &sb_consumed);
        if (sb_consumed) { e.stop_propagation(); return; }

        const int hdiv = hit_header_divider(e.local_position);
        const int idx = (hdiv >= 0) ? -1 : hit_row(e.local_position);
        cursor_shape = (hdiv >= 0) ? CursorShape::ResizeEW : ((idx >= 0) ? CursorShape::PointingHand : CursorShape::Defer);
        if (hdiv != m_state.hover_divider || idx != m_state.hovered_row) {
            m_state.hover_divider = hdiv;
            update_checkbox_hover(m_state.hovered_row, false);
            m_state.hovered_row = idx;
            update_checkbox_hover(m_state.hovered_row, true);
            mark_needs_paint();
        }
    };
    on_pointer_move = [this](PointerEvent& e) {
        if (m_arena_resize_active) return;
        if (m_state.resizing_col >= 0 && m_state.resizing_col < static_cast<int>(m_col_widths.size())) {
            const float dx = e.local_position.x - m_resize_start_x;
            m_col_widths[static_cast<size_t>(m_state.resizing_col)] = std::max(64.0f, m_resize_start_w + dx);
            m_user_resized = true;
            mark_needs_paint();
            return;
        }
        m_scroll.handle_pointer_move(e);
    };
    on_pointer_exit = [this](PointerEvent&) {
        m_state.hover_divider = -1;
        if (m_state.hovered_row != -1) {
            update_checkbox_hover(m_state.hovered_row, false);
            m_state.hovered_row = -1;
        }
        m_scroll.handle_pointer_exit();
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (e.button != PointerButton::Primary) return;
        if (m_arena_resize_active || m_arena_tap_active) {
            m_scroll.handle_pointer_down(e);
            return;
        }
        const int hdiv = hit_header_divider(e.local_position);
        if (hdiv >= 0 && hdiv < static_cast<int>(m_col_widths.size())) {
            m_state.resizing_col = hdiv;
            m_resize_start_x = e.local_position.x;
            m_resize_start_w = m_col_widths[static_cast<size_t>(hdiv)];
            return;
        }
        m_scroll.handle_pointer_down(e);
    };
    on_pointer_up = [this, activate_row_at](PointerEvent& e) {
        if (m_arena_resize_active) return;
        if (m_state.resizing_col >= 0) { m_state.resizing_col = -1; mark_needs_paint(); return; }
        const bool suppress_tap = m_scroll.consume_touch_scroll_ended();
        if (m_scroll.handle_pointer_up(e, false)) return;
        if (m_arena_tap_active) {
            m_arena_tap_active = false;
            return;
        }
        if (suppress_tap || e.button != PointerButton::Primary) return;
        activate_row_at(e.local_position, e.is_touch());
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_arena_resize_active = false;
        m_state.resizing_col = -1;
        m_state.hover_divider = -1;
        if (m_state.hovered_row != -1) {
            update_checkbox_hover(m_state.hovered_row, false);
            m_state.hovered_row = -1;
        }
        m_scroll.handle_pointer_cancel();
    };
}

} // namespace ktui
