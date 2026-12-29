#include <ktui/widgets/virtual_list/virtual_list_logic.hpp>
#include <ktui/tree/deferred_unmount.hpp>

#include <limits>

namespace ktui {

InputMessageResult RenderVirtualList::handle_input_message(const InputMessage& msg) {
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

void RenderVirtualList::set_properties(size_t item_count,
                                       float item_height,
                                       float width,
                                       float height,
                                       size_t overscan,
                                       Fn<WidgetPtr(size_t)> item_builder) {
    const float clamped_h = std::max(16.0f, item_height);
    const bool rebuild = (m_data.item_count != item_count || std::abs(m_style_config.item_height - clamped_h) > 0.001f);
    m_data.item_count = item_count;
    m_style_config.item_height = clamped_h;
    m_style_config.width = width;
    m_style_config.height = height;
    m_data.overscan = overscan;
    m_data.item_builder = std::move(item_builder);
    if (rebuild || !m_data.item_builder) {
        clear_pool();
    } else {
        m_pool_dirty = true;
    }
    mark_needs_layout();
}

void RenderVirtualList::apply_list_change(const ListChangeEvent& ev, size_t new_count) {
    m_data.item_count = new_count;

    const double total_hd = static_cast<double>(m_data.item_count) * static_cast<double>(m_style_config.item_height);
    const float total_h = static_cast<float>(std::min<double>(total_hd, 1e9));
    m_scroll.physics().set_max_scroll(std::max(0.0f, total_h - size().y));

    const size_t count = std::max<size_t>(1, ev.count);
    if (ev.type == ListChangeType::Updated) {
        if (ev.index >= m_last_visible || (ev.index < m_first_visible && m_first_visible - ev.index >= count)) return;
        for (auto& entry : m_pool) {
            if (entry.index >= ev.index && entry.index - ev.index < count) entry.needs_update = true;
        }
    } else if (ev.type == ListChangeType::Reset) {
        clear_pool();
    } else {
        // Retain the node for each surviving item, but rebuild index-dependent
        // labels and handlers whenever an insertion or removal moves the item.
        if (ev.type == ListChangeType::Removed) {
            std::erase_if(m_pool, [&](const PoolEntry& entry) {
                if (entry.index < ev.index || entry.index - ev.index >= count) return false;
                detach_row(entry);
                return true;
            });
        }
        for (auto& entry : m_pool) {
            if (entry.index < ev.index) continue;
            if (ev.type == ListChangeType::Added) entry.index += count;
            else entry.index -= count;
            entry.needs_update = true;
        }
    }
    sync_visible_window(&ev);
    mark_needs_paint();
}

void RenderVirtualList::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IVirtualListStyle, FluentVirtualListStyle>();
    }
    set_size(m_style->measure(m_style_config, m_constraints, ThemeContext::current()));

    const double total_hd = static_cast<double>(m_data.item_count) * static_cast<double>(m_style_config.item_height);
    const float total_h = static_cast<float>(std::min<double>(total_hd, 1e9));
    m_scroll.physics().set_viewport_extent(size().y);
    m_scroll.physics().set_max_scroll(std::max(0.0f, total_h - size().y));
    sync_visible_window();
}

bool RenderVirtualList::hit_test(HitTestResult& result, PointF position) {
    if (!bounds().contains(position)) return false;

    if (m_scroll.hit_test_scrollbar(position, PointerDeviceKind::Mouse)) {
        result.add(this, position);
        return true;
    }

    for (const auto& entry : m_pool) {
        const auto& child = entry.node;
        if (!child) continue;
        const PointF local{position.x - child->offset().x, position.y - child->offset().y};
        if (child->hit_test(result, local)) {
            result.add(this, position);
            return true;
        }
    }
    result.add(this, position);
    return true;
}

bool RenderVirtualList::hit_test_touch(HitTestResult& result, PointF position) {
    if (!bounds().contains(position)) return false;
    if (m_scroll.hit_test_scrollbar(position, PointerDeviceKind::Touch)) {
        result.add(this, position);
        return true;
    }
    for (const auto& entry : m_pool) {
        const auto& child = entry.node;
        if (!child) continue;
        const PointF local{position.x - child->offset().x, position.y - child->offset().y};
        if (child->hit_test_touch(result, local)) {
            result.add(this, position);
            return true;
        }
    }
    result.add(this, position);
    return true;
}

void RenderVirtualList::paint(PaintContext& ctx) {
    if (!is_repaint_boundary()) {
        set_repaint_boundary(true);
    }
    const size_t pre_prims = ctx.recorded_primitive_count();
    const bool animating = m_scroll.update_frame();
    if (std::abs(m_scroll.offset() - m_last_synced_offset) > 1e-5f) {
        sync_visible_window();
    }
    if (animating) mark_needs_paint();

    if (!m_style) {
        m_style = StyleRegistry::create<IVirtualListStyle, FluentVirtualListStyle>();
    }

    const Theme& theme = ThemeContext::current();
    const Rect b = bounds();
    m_style->paint_container(ctx, b, m_style_config, theme);

    const Rect inner_vp = m_style->inner_viewport(b);
    const float clip_r = m_style->clip_corner_radius();
    ScrollableController::push_feathered_clip(
        ctx, inner_vp, clip_r, m_scroll.physics(),
        m_style_config.edge_feather, m_style_config.feather_size);
    for (const auto& entry : m_pool) {
        PaintContext::OffsetScope scope(ctx, entry.node->offset());
        entry.node->paint(ctx);
    }
    ctx.pop_clip();

    ctx.push_clip(inner_vp, clip_r);
    m_scroll.paint_scrollbar(ctx, theme);
    ctx.pop_clip();
    ctx.register_local_widget_repaint(this, b, pre_prims, ctx.recorded_primitive_count());
}

void RenderVirtualList::detach_row(const PoolEntry& entry) {
    detach_owned_child(entry.node);
}

void RenderVirtualList::clear_pool() {
    for (const auto& entry : m_pool) detach_row(entry);
    m_pool.clear();
    m_pool_dirty = false;
    m_first_visible = 0;
    m_last_visible = 0;
}

void RenderVirtualList::sync_visible_window(const ListChangeEvent* change) {
    m_last_synced_offset = m_scroll.offset();
    if (m_data.item_count == 0 || !m_data.item_builder || size().y <= 0.0f) {
        clear_pool();
        return;
    }

    const float item_h = m_style_config.item_height;
    const float scroll_y = std::round(m_scroll.offset());
    size_t first = static_cast<size_t>(std::max(0.0, std::floor(static_cast<double>(scroll_y) / static_cast<double>(item_h))));
    first = std::min(first, m_data.item_count);
    const size_t vis_count = static_cast<size_t>(std::ceil(static_cast<double>(size().y) / static_cast<double>(item_h))) + 1;
    const size_t start = (first > m_data.overscan) ? (first - m_data.overscan) : 0;
    const size_t rem = m_data.item_count - first;
    const size_t after = (vis_count > (std::numeric_limits<size_t>::max)() - m_data.overscan)
        ? (std::numeric_limits<size_t>::max)()
        : (vis_count + m_data.overscan);
    const size_t end = first + std::min(rem, after);

    const size_t previous_start = m_first_visible;
    const size_t previous_end = m_last_visible;
    m_first_visible = start;
    m_last_visible = end;

    std::erase_if(m_pool, [&](const PoolEntry& entry) {
        if (entry.index >= start && entry.index < end) return false;
        detach_row(entry);
        return true;
    });

    const float reserve = m_style ? m_style->row_horizontal_reserve() : 14.0f;
    const float left_inset = m_style ? m_style->row_left_inset() : 2.0f;
    const float row_w = std::max(1.0f, size().x - reserve);
    const BoxConstraints row_c = BoxConstraints::tight(Vec2{row_w, item_h});
    // Keep both the pool and the sibling chain in display order, including
    // sparse builders that return null for some indices.
    auto it = m_pool.begin();
    for (size_t idx = start; idx < end; ++idx) {
        const bool exists = it != m_pool.end() && it->index == idx;
        // A hole inside the previous window already returned null. Retry only
        // when its item, its index, or the builder has changed.
        if (!exists && !m_pool_dirty && idx >= previous_start && idx < previous_end) {
            if (!change || idx < change->index) continue;
            if (change->type == ListChangeType::Updated &&
                idx - change->index >= std::max<size_t>(1, change->count)) continue;
        }
        if (!exists || m_pool_dirty || it->needs_update) {
            WidgetPtr widget = m_data.item_builder(idx);
            if (exists && widget && widget->can_update(*it->node)) {
                widget->set_render_node(it->node);
                widget->update_render_node(it->node);
                it->widget = std::move(widget);
                it->needs_update = false;
            } else {
                if (exists) {
                    detach_row(*it);
                    it = m_pool.erase(it);
                }
                if (!widget) continue;
                auto created = widget->create_render_node();
                if (!created) continue;
                widget->set_render_node(created);
                insert_before(created.get(), it == m_pool.end() ? nullptr : it->node.get());
                it = m_pool.insert(it, PoolEntry{idx, std::move(created), std::move(widget)});
            }
        }
        it->node->layout(row_c, false);
        it->node->set_offset(Vec2{left_inset, static_cast<float>(idx) * item_h - scroll_y});
        ++it;
    }
    m_pool_dirty = false;
}

void RenderVirtualList::setup_behavior() {
    m_scroll.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() { return Rect::from_xywh(0.0f, 0.0f, size().x, size().y); },
        .get_content_height = [this]() {
            const double total_hd = static_cast<double>(m_data.item_count) * static_cast<double>(m_style_config.item_height);
            return static_cast<float>(std::min<double>(total_hd, 1e9));
        },
        .on_scroll_changed = [this]() { sync_visible_window(); },
        .line_step = 32.0f,
        .enable_touch_drag = true
    });
    m_scroll.bind_standard_handlers(*this, false);
}

} // namespace ktui
