#include <ktui/widgets/virtual_list/virtual_list_logic.hpp>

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
    bool rebuild = (m_item_count != item_count || std::abs(m_item_height - clamped_h) > 0.001f);
    m_item_count = item_count;
    m_item_height = clamped_h;
    m_width = width;
    m_height = height;
    m_overscan = overscan;
    m_item_builder = std::move(item_builder);
    if (rebuild || !m_item_builder) {
        clear_pool();
    } else {
        m_pool_dirty = true;
    }
    mark_needs_layout();
}

void RenderVirtualList::perform_layout() {
    float w = (m_width > 0.0f)
        ? m_width
        : (std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 360.0f);
    float h = (m_height > 0.0f)
        ? m_height
        : (std::isfinite(m_constraints.max_height) ? m_constraints.max_height : 320.0f);
    set_size(m_constraints.constrain(Vec2{w, h}));

    double total_hd = static_cast<double>(m_item_count) * static_cast<double>(m_item_height);
    float total_h = static_cast<float>(std::min<double>(total_hd, 1e9));
    m_scroll.physics().set_viewport_extent(size().y);
    m_scroll.physics().set_max_scroll(std::max(0.0f, total_h - size().y));
    sync_visible_window();
}

bool RenderVirtualList::hit_test(HitTestResult& result, PointF position) {
    if (!bounds().contains(position)) return false;

    // 优先命中覆盖式滚动条区域，避免全宽可点击列表项拦截直接拖动
    if (m_scroll.hit_test_scrollbar(position, PointerDeviceKind::Mouse)) {
        result.add(this, position);
        return true;
    }

    // 否则优先命中虚拟池中的可见子项
    for (const auto& entry : m_pool) {
        const auto& child = entry.node;
        if (!child) continue;
        PointF local{position.x - child->offset().x, position.y - child->offset().y};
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
        PointF local{position.x - child->offset().x, position.y - child->offset().y};
        if (child->hit_test_touch(result, local)) {
            result.add(this, position);
            return true;
        }
    }
    result.add(this, position);
    return true;
}

void RenderVirtualList::paint(PaintContext& ctx) {
    bool animating = m_scroll.update_frame();
    if (std::abs(m_scroll.offset() - m_last_synced_offset) > 1e-5f) {
        sync_visible_window();
    }
    if (animating) mark_needs_paint();

    const Theme& theme = ThemeContext::current();
    Rect vp = Rect::from_xywh(0.0f, 0.0f, size().x, size().y);
    ctx.draw_rect(vp, theme.colors.card_surface, 6.0f, 0.0f);
    ctx.draw_rect(vp, theme.colors.card_stroke, 6.0f, 1.0f);

    const Rect inner_vp = Rect::from_xywh(1.0f, 1.0f, std::max(0.0f, size().x - 2.0f), std::max(0.0f, size().y - 2.0f));
    ScrollableController::push_feathered_clip(ctx, inner_vp, 5.0f, m_scroll.physics(), m_edge_feather, m_feather_size);
    for (size_t idx = m_first_visible; idx < m_last_visible; ++idx) {
        auto* node = find_in_pool(idx);
        if (!node) continue;
        PaintContext::OffsetScope scope(ctx, node->offset());
        node->paint(ctx);
    }
    ctx.pop_clip();

    ctx.push_clip(inner_vp, 5.0f);
    m_scroll.paint_scrollbar(ctx, theme);
    ctx.pop_clip();
}

void RenderVirtualList::clear_pool() {
    for (auto& entry : m_pool) {
        if (entry.node && entry.node->parent() == this) {
            remove_child(entry.node.get());
        }
    }
    m_pool.clear();
    m_pool_dirty = false;
    m_first_visible = 0;
    m_last_visible = 0;
}

void RenderVirtualList::sync_visible_window() {
    m_last_synced_offset = m_scroll.offset();
    if (m_item_count == 0 || !m_item_builder || size().y <= 0.0f) {
        clear_pool();
        return;
    }

    float scroll_y = std::round(m_scroll.offset());
    size_t first = static_cast<size_t>(std::max(0.0, std::floor(static_cast<double>(scroll_y) / static_cast<double>(m_item_height))));
    first = std::min(first, m_item_count);
    size_t vis_count = static_cast<size_t>(std::ceil(static_cast<double>(size().y) / static_cast<double>(m_item_height))) + 1;
    size_t start = (first > m_overscan) ? (first - m_overscan) : 0;
    size_t rem = m_item_count - first;
    size_t after = (vis_count > (std::numeric_limits<size_t>::max)() - m_overscan)
        ? (std::numeric_limits<size_t>::max)()
        : (vis_count + m_overscan);
    size_t end = first + std::min(rem, after);

    m_first_visible = start;
    m_last_visible = end;

    // 1. 回收滑出视口的节点
    for (size_t i = 0; i < m_pool.size(); ) {
        if (m_pool[i].index < start || m_pool[i].index >= end) {
            if (m_pool[i].node && m_pool[i].node->parent() == this) {
                remove_child(m_pool[i].node.get());
            }
            m_pool[i] = std::move(m_pool.back());
            m_pool.pop_back();
        } else {
            ++i;
        }
    }

    // 2. 按需构建或增量更新当前可见窗口内的节点，并保留 WidgetPtr 维持绑定生命周期
    float row_w = std::max(1.0f, size().x - 14.0f);
    BoxConstraints row_c = BoxConstraints::tight(Vec2{row_w, m_item_height});
    for (size_t idx = start; idx < end; ++idx) {
        PoolEntry* existing_entry = nullptr;
        for (auto& entry : m_pool) {
            if (entry.index == idx) { existing_entry = &entry; break; }
        }
        RenderBox* node = existing_entry ? existing_entry->node.get() : nullptr;
        if (!node) {
            WidgetPtr w = m_item_builder(idx);
            if (!w) continue;
            auto created = w->create_render_node();
            if (!created) continue;
            w->set_render_node(created);
            append_child(created.get());
            node = created.get();
            m_pool.push_back(PoolEntry{idx, std::move(created), std::move(w)});
        } else if (m_pool_dirty) {
            if (WidgetPtr w = m_item_builder(idx)) {
                w->update_render_node(existing_entry->node);
                w->set_render_node(existing_entry->node);
                existing_entry->widget = std::move(w);
            }
        }
        node->layout(row_c, false);
        node->set_offset(Vec2{2.0f, static_cast<float>(idx) * m_item_height - scroll_y});
    }
    m_pool_dirty = false;
}

void RenderVirtualList::setup_behavior() {
    m_scroll.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() { return Rect::from_xywh(0.0f, 0.0f, size().x, size().y); },
        .get_content_height = [this]() {
            double total_hd = static_cast<double>(m_item_count) * static_cast<double>(m_item_height);
            return static_cast<float>(std::min<double>(total_hd, 1e9));
        },
        .on_scroll_changed = [this]() { sync_visible_window(); },
        .line_step = 32.0f,
        .enable_touch_drag = true
    });
    m_scroll.bind_standard_handlers(*this, false);
}

} // namespace ktui
