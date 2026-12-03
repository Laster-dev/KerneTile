#include <ktui/widgets/scroll_view/scroll_view_logic.hpp>

namespace ktui {

InputMessageResult RenderScrollView::handle_input_message(const InputMessage& msg) {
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

void RenderScrollView::set_child_box(std::shared_ptr<RenderBox> child) {
    if (m_child_box == child) return;
    if (m_child_box) {
        remove_child(m_child_box.get());
    }
    m_child_box = std::move(child);
    if (m_child_box) {
        append_child(m_child_box.get());
    }
    mark_needs_layout();
}

void RenderScrollView::scroll_child_into_view(RenderBox* descendant, float bottom_inset) {
    if (!descendant || m_size.y <= 0.0f || m_scroll.max_scroll() <= 0.0f) return;
    const float effective_h = std::max(24.0f, m_size.y - std::max(0.0f, bottom_inset));
    const float rel_top = descendant->global_offset().y - global_offset().y;
    const float rel_bot = rel_top + descendant->size().y;
    constexpr float kMargin = 16.0f;
    float target = m_scroll.offset();
    if (rel_top < kMargin) {
        target += (rel_top - kMargin);
    } else if (rel_bot > effective_h - kMargin) {
        target += (rel_bot - (effective_h - kMargin));
    } else {
        return;
    }
    m_scroll.jump_to(std::clamp(target, 0.0f, m_scroll.max_scroll()));
}

void RenderScrollView::perform_layout() {
    float target_w = m_width > 0.0f ? m_constraints.constrain_width(m_width)
                                    : (std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 240.0f);

    float child_h = 0.0f;
    if (auto* child = (first_child() ? first_child()->as_render_box() : nullptr)) {
        BoxConstraints child_c;
        child_c.min_width = target_w;
        child_c.max_width = target_w;
        child_c.min_height = 0.0f;
        child_c.max_height = std::numeric_limits<float>::infinity();
        child->layout(child_c);
        child->set_offset(Vec2{0.0f, 0.0f});
        child_h = child->size().y;
    }
    m_content_height = child_h;

    float desired_h = m_height > 0.0f ? m_height : child_h;
    if (m_max_height > 0.0f) {
        desired_h = std::min(desired_h, m_max_height);
    }
    float final_h = m_constraints.constrain_height(desired_h);
    set_size(Vec2{target_w, final_h});
    m_scroll.physics().set_viewport_extent(final_h);
    m_scroll.physics().set_max_scroll(std::max(0.0f, m_content_height - final_h));
    if (m_child_box) {
        m_child_box->set_offset(Vec2{0.0f, -m_scroll.offset()});
    }
}

bool RenderScrollView::hit_test(HitTestResult& result, PointF local_position) {
    if (local_position.x < 0.0f || local_position.y < 0.0f ||
        local_position.x > size().x || local_position.y > size().y) {
        return false;
    }

    // 若命中滚动条区域，直接由 ScrollView 自身捕获，避免误触底层子控件
    if (m_scroll.hit_test_scrollbar(local_position, PointerDeviceKind::Mouse)) {
        result.add(this, local_position);
        return true;
    }

    // 否则转换到滚动后坐标命中测试子节点
    if (m_child_box) {
        PointF child_pos{local_position.x, local_position.y + m_scroll.offset()};
        m_child_box->hit_test(result, child_pos);
    }
    result.add(this, local_position);
    return true;
}

bool RenderScrollView::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    if (m_scroll.hit_test_scrollbar(local_position, PointerDeviceKind::Touch)) {
        result.add(this, local_position);
        return true;
    }
    if (m_child_box) {
        PointF child_pos{local_position.x, local_position.y + m_scroll.offset()};
        m_child_box->hit_test_touch(result, child_pos);
    }
    result.add(this, local_position);
    return true;
}

void RenderScrollView::paint(PaintContext& ctx) {
    const float prev_offset = m_scroll.offset();
    if (m_scroll.update_frame()) {
        mark_needs_paint();
    }
    if (m_on_scroll && std::abs(m_scroll.offset() - prev_offset) > 0.01f) {
        m_on_scroll(m_scroll.offset(), m_scroll.physics().velocity());
    }

    Rect vp = Rect::from_xywh(0.0f, 0.0f, size().x, size().y);
    ScrollableController::push_feathered_clip(ctx, vp, 0.0f, m_scroll.physics(), m_edge_feather, m_feather_size);
    if (m_child_box) {
        // 像素对齐滚动平移 (std::round)，确保内容与文字随滚动整像素同步移动，杜绝子像素抖动
        const float snapped_scroll = std::round(m_scroll.offset());
        m_child_box->set_offset(Vec2{0.0f, -snapped_scroll});
        PaintContext::OffsetScope scroll_scope(ctx, m_child_box->offset());
        m_child_box->paint(ctx);
    }
    ctx.pop_clip();

    if (m_scroll_hairline && m_scroll.offset() > 0.25f) {
        const float t = std::clamp(m_scroll.offset() / std::max(1.0f, m_hairline_fade_range), 0.0f, 1.0f);
        const Theme& theme = ThemeContext::current();
        const Color hl = theme.is_dark
            ? Color{1.0f, 1.0f, 1.0f, 0.14f * t}
            : Color{0.0f, 0.0f, 0.0f, 0.12f * t};
        const Color sh = theme.is_dark
            ? Color{0.0f, 0.0f, 0.0f, 0.24f * t}
            : Color{0.0f, 0.0f, 0.0f, 0.07f * t};
        ctx.draw_rect(Rect::from_xywh(vp.min_x, vp.min_y, vp.width(), 1.0f), hl, 0.0f, 0.0f);
        ctx.draw_linear_gradient(
            Rect::from_xywh(vp.min_x, vp.min_y + 1.0f, vp.width(), 9.0f),
            sh, Color{0.0f, 0.0f, 0.0f, 0.0f},
            PointF{vp.min_x, vp.min_y + 1.0f}, PointF{vp.min_x, vp.min_y + 10.0f},
            0.0f, 0.0f, false);
    }

    ctx.push_clip(vp, 0.0f);
    m_scroll.paint_scrollbar(ctx, ThemeContext::current());
    ctx.pop_clip();
}

void RenderScrollView::setup_behavior() {
    m_scroll.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() { return Rect::from_xywh(0.0f, 0.0f, size().x, size().y); },
        .get_content_height = [this]() { return m_content_height; },
        .on_scroll_changed = [this]() {
            if (auto* content = m_child_box ? m_child_box.get() : (first_child() ? first_child()->as_render_box() : nullptr)) {
                content->set_offset(Vec2{0.0f, -m_scroll.offset()});
            }
        },
        .line_step = 32.0f,
        .enable_touch_drag = true
    });
    m_scroll.bind_standard_handlers(*this, true);
}

} // namespace ktui
