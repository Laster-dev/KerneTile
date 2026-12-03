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
    bool rebuild = (m_item_count != item_count || std::abs(m_item_height - item_height) > 0.001f);
    m_item_count = item_count;
    m_item_height = std::max(16.0f, item_height);
    m_width = width;
    m_height = height;
    m_overscan = overscan;
    m_item_builder = std::move(item_builder);
    if (rebuild) clear_pool();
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

    float total_h = static_cast<float>(m_item_count) * m_item_height;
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
    for (const auto& kv : m_pool) {
        const auto& child = kv.second;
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
    for (const auto& kv : m_pool) {
        const auto& child = kv.second;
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

    if (m_scroll_hairline && m_scroll.offset() > 0.25f) {
        const float t = std::clamp(m_scroll.offset() / std::max(1.0f, m_hairline_fade_range), 0.0f, 1.0f);
        const Color hl = theme.is_dark
            ? Color{1.0f, 1.0f, 1.0f, 0.14f * t}
            : Color{0.0f, 0.0f, 0.0f, 0.12f * t};
        ctx.draw_rect(Rect::from_xywh(inner_vp.min_x, inner_vp.min_y, inner_vp.width(), 1.0f), hl, 0.0f, 0.0f);
    }

    ctx.push_clip(inner_vp, 5.0f);
    m_scroll.paint_scrollbar(ctx, theme);
    ctx.pop_clip();
}

void RenderVirtualList::clear_pool() {
    for (auto& kv : m_pool) {
        if (kv.second && kv.second->parent() == this) {
            remove_child(kv.second.get());
        }
    }
    m_pool.clear();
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
    size_t first = static_cast<size_t>(std::max(0.0f, std::floor(scroll_y / m_item_height)));
    size_t vis_count = static_cast<size_t>(std::ceil(size().y / m_item_height)) + 1;
    size_t start = (first > m_overscan) ? (first - m_overscan) : 0;
    size_t end = std::min(m_item_count, first + vis_count + m_overscan);

    m_first_visible = start;
    m_last_visible = end;

    // 1. 回收滑出视口的节点
    for (size_t i = 0; i < m_pool.size(); ) {
        if (m_pool[i].first < start || m_pool[i].first >= end) {
            if (m_pool[i].second && m_pool[i].second->parent() == this) {
                remove_child(m_pool[i].second.get());
            }
            m_pool[i] = std::move(m_pool.back());
            m_pool.pop_back();
        } else {
            ++i;
        }
    }

    // 2. 按需构建并定位当前可见窗口内的节点
    float row_w = std::max(1.0f, size().x - 14.0f);
    BoxConstraints row_c = BoxConstraints::tight(Vec2{row_w, m_item_height});
    for (size_t idx = start; idx < end; ++idx) {
        RenderBox* node = find_in_pool(idx);
        if (!node) {
            WidgetPtr w = m_item_builder(idx);
            if (!w) continue;
            auto created = w->create_render_node();
            if (!created) continue;
            append_child(created.get());
            node = created.get();
            m_pool.emplace_back(idx, std::move(created));
        }
        node->layout(row_c, false);
        node->set_offset(Vec2{2.0f, static_cast<float>(idx) * m_item_height - scroll_y});
    }
}

void RenderVirtualList::setup_behavior() {
    m_scroll.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() { return Rect::from_xywh(0.0f, 0.0f, size().x, size().y); },
        .get_content_height = [this]() { return static_cast<float>(m_item_count) * m_item_height; },
        .on_scroll_changed = [this]() { sync_visible_window(); },
        .line_step = 32.0f,
        .enable_touch_drag = true
    });
    m_scroll.bind_standard_handlers(*this, false);
}

} // namespace ktui
