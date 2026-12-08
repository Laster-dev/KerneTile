#include <ktui/widgets/scroll_view/scroll_view_logic.hpp>

namespace ktui {

IScrollViewStyle& RenderScrollView::active_style() const {
    if (!m_style) {
        m_style = StyleRegistry::create<IScrollViewStyle, FluentScrollViewStyle>();
    }
    return *m_style;
}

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
    float child_w = target_w;
    if (auto* child = (first_child() ? first_child()->as_render_box() : nullptr)) {
        BoxConstraints child_c;
        child_c.min_width = target_w;
        child_c.max_width = m_horizontal_scroll ? std::numeric_limits<float>::infinity() : target_w;
        child_c.min_height = 0.0f;
        child_c.max_height = std::numeric_limits<float>::infinity();
        child->layout(child_c);
        child->set_offset(Vec2{0.0f, 0.0f});
        child_w = child->size().x;
        child_h = child->size().y;
    }
    m_content_width = child_w;
    m_content_height = child_h;

    float desired_h = m_height > 0.0f ? m_height : child_h;
    if (m_max_height > 0.0f) {
        desired_h = std::min(desired_h, m_max_height);
    }
    float final_h = m_constraints.constrain_height(desired_h);
    set_size(Vec2{target_w, final_h});
    m_scroll.physics().set_viewport_extent(final_h);
    m_scroll.physics().set_max_scroll(std::max(0.0f, m_content_height - final_h));
    m_hscroll.set_viewport_extent(target_w);
    m_hscroll.set_max_scroll(std::max(0.0f, m_content_width - target_w));
    if (m_child_box) {
        m_child_box->set_offset(Vec2{-std::round(m_hscroll.offset()), -std::round(m_scroll.offset())});
    }
}

Rect RenderScrollView::hscroll_viewport() const noexcept {
    const bool has_v = (m_scroll.max_scroll() > 0.5f);
    const float right_reserve = has_v ? (WinUIScrollBar::kTrackWidth + 2.0f) : 0.0f;
    return Rect::from_xywh(0.0f, 0.0f, std::max(0.0f, size().x - right_reserve), size().y);
}

bool RenderScrollView::hit_test(HitTestResult& result, PointF local_position) {
    if (local_position.x < 0.0f || local_position.y < 0.0f ||
        local_position.x > size().x || local_position.y > size().y) {
        return false;
    }

    // 若命中滚动条区域，直接由 ScrollView 自身捕获，避免误触底层子控件
    const auto hm = m_hbar.compute_metrics(hscroll_viewport(), m_content_width, m_hscroll.offset());
    if (m_scroll.hit_test_scrollbar(local_position, PointerDeviceKind::Mouse) ||
        m_hbar.hit_test(local_position, hm, PointerDeviceKind::Mouse) != WinUIScrollBar::HitPart::None) {
        result.add(this, local_position);
        return true;
    }

    // 否则转换到滚动后坐标命中测试子节点（与 paint 使用一致的 std::round 像素对齐偏移）
    if (m_child_box) {
        PointF child_pos{local_position.x + std::round(m_hscroll.offset()),
                         local_position.y + std::round(m_scroll.offset())};
        m_child_box->hit_test(result, child_pos);
    }
    result.add(this, local_position);
    return true;
}

bool RenderScrollView::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    const auto hm = m_hbar.compute_metrics(hscroll_viewport(), m_content_width, m_hscroll.offset());
    if (m_scroll.hit_test_scrollbar(local_position, PointerDeviceKind::Touch) ||
        m_hbar.hit_test(local_position, hm, PointerDeviceKind::Touch) != WinUIScrollBar::HitPart::None) {
        result.add(this, local_position);
        return true;
    }
    if (m_child_box) {
        PointF child_pos{local_position.x + std::round(m_hscroll.offset()),
                         local_position.y + std::round(m_scroll.offset())};
        m_child_box->hit_test_touch(result, child_pos);
    }
    result.add(this, local_position);
    return true;
}

void RenderScrollView::paint(PaintContext& ctx) {
    const float prev_offset = m_scroll.offset();
    const bool v_anim = m_scroll.update_frame();
    const bool h_anim = m_hscroll.update();
    const bool hbar_anim = m_hbar.update_animations(m_scroll.is_viewport_hovered());
    if (v_anim || h_anim || hbar_anim) {
        mark_needs_paint();
    }
    if (m_on_scroll && std::abs(m_scroll.offset() - prev_offset) > 0.01f) {
        m_on_scroll(m_scroll.offset(), m_scroll.physics().velocity());
    }

    Rect vp = Rect::from_xywh(0.0f, 0.0f, size().x, size().y);
    ScrollViewData data{
        m_content_height,
        size().y,
        m_scroll.offset(),
        m_scroll.max_scroll(),
        m_edge_feather,
        m_feather_size
    };

    IScrollViewStyle& st = active_style();
    st.push_content_clip(ctx, vp, data, m_scroll.physics());
    if (m_child_box) {
        // 物理像素整数对齐滚动平移：确保内容与文字随滚动整物理像素同步移动，杜绝子像素抖动并支持 Scroll-Blit 零误差搬移
        const float rs = std::max(0.5f, ctx.render_scale());
        const int32_t phys_x = static_cast<int32_t>(std::lround(m_hscroll.offset() * rs));
        const int32_t phys_y = static_cast<int32_t>(std::lround(m_scroll.offset() * rs));
        const float snapped_x = static_cast<float>(phys_x) / rs;
        const float snapped_y = static_cast<float>(phys_y) / rs;

        if (m_has_last_paint_pos && std::abs(m_last_paint_scale - rs) < 0.001f) {
            const int32_t dpx = phys_x - m_last_paint_phys_x;
            const int32_t dpy = phys_y - m_last_paint_phys_y;
            if (dpx == 0 && dpy != 0 && m_hscroll.max_scroll() <= 0.5f) {
                const float sb_reserve = (m_scroll.max_scroll() > 0.5f) ? (WinUIScrollBar::kTrackWidth + 6.0f) : 0.0f;
                const float top_pad = (m_edge_feather && m_scroll.offset() > 0.5f) ? (m_feather_size + 2.0f) : 0.0f;
                const float bot_pad = (m_edge_feather && m_scroll.offset() < m_scroll.max_scroll() - 0.5f) ? (m_feather_size + 2.0f) : 0.0f;
                // 仅当起止帧都不处于边缘羽化区域突变时才搬移安全内区
                Rect safe_vp{
                    vp.min_x,
                    vp.min_y + top_pad,
                    std::max(vp.min_x, vp.max_x - sb_reserve),
                    std::max(vp.min_y + top_pad, vp.max_y - bot_pad)
                };
                // offset 增大 => 内容向上移动 => dy_px = -dpy
                ctx.report_scroll_blit(safe_vp, -dpy);
            }
        }
        m_last_paint_phys_x = phys_x;
        m_last_paint_phys_y = phys_y;
        m_last_paint_scale = rs;
        m_has_last_paint_pos = true;

        m_child_box->set_offset(Vec2{-snapped_x, -snapped_y});
        PaintContext::OffsetScope scroll_scope(ctx, m_child_box->offset());
        m_child_box->paint(ctx);
    }
    st.pop_content_clip(ctx);

    const Theme& theme = ThemeContext::current();
    st.paint_overlay(ctx, vp, data, m_scroll, theme, *this);

    if (m_hscroll.max_scroll() > 0.5f && m_content_width > 1.0f) {
        m_hbar.paint(ctx, hscroll_viewport(), m_content_width, m_hscroll.offset(), theme);
    }
}

void RenderScrollView::setup_behavior() {
    m_hbar.set_horizontal(true);
    m_scroll.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() { return Rect::from_xywh(0.0f, 0.0f, size().x, size().y); },
        .get_content_height = [this]() { return m_content_height; },
        .on_scroll_changed = [this]() {
            if (auto* content = m_child_box ? m_child_box.get() : (first_child() ? first_child()->as_render_box() : nullptr)) {
                content->set_offset(Vec2{-std::round(m_hscroll.offset()), -std::round(m_scroll.offset())});
            }
        },
        .line_step = 32.0f,
        .enable_touch_drag = true
    });
    m_scroll.bind_standard_handlers(*this, true);

    auto prev_scroll = std::move(on_pointer_scroll);
    on_pointer_scroll = [this, prev_scroll = std::move(prev_scroll)](PointerEvent& e) {
        const bool horiz_intent = (std::abs(e.delta.x) > 0.01f) ||
                                  (e.modifiers.shift && std::abs(e.delta.y) > 0.01f);
        if (horiz_intent && m_hscroll.max_scroll() > 0.5f) {
            const float delta = (std::abs(e.delta.x) > 0.01f) ? e.delta.x : e.delta.y;
            m_hscroll.add_wheel_delta(delta);
            m_hbar.notify_activity();
            mark_needs_paint();
            e.stop_propagation();
            return;
        }
        if (prev_scroll) prev_scroll(e);
    };
    auto prev_hover = std::move(on_pointer_hover);
    on_pointer_hover = [this, prev_hover = std::move(prev_hover)](PointerEvent& e) {
        bool h_consumed = false;
        if (m_hbar.handle_pointer_hover(e.local_position, hscroll_viewport(), m_content_width, m_hscroll.offset(), h_consumed)) {
            mark_needs_paint();
        }
        if (h_consumed) return;
        if (prev_hover) prev_hover(e);
    };
    auto prev_down = std::move(on_pointer_down);
    on_pointer_down = [this, prev_down = std::move(prev_down)](PointerEvent& e) {
        if (e.button == PointerButton::Primary &&
            m_hbar.handle_pointer_down(e.local_position, hscroll_viewport(), m_content_width, m_hscroll, 48.0f, e.device_kind)) {
            mark_needs_paint();
            e.stop_propagation();
            return;
        }
        if (prev_down) prev_down(e);
    };
    auto prev_move = std::move(on_pointer_move);
    on_pointer_move = [this, prev_move = std::move(prev_move)](PointerEvent& e) {
        if (m_hbar.is_dragging()) {
            bool h_consumed = false;
            if (m_hbar.handle_pointer_move(e.local_position, hscroll_viewport(), m_content_width, m_hscroll, h_consumed)) {
                mark_needs_paint();
            }
            return;
        }
        if (prev_move) prev_move(e);
    };
    auto prev_up = std::move(on_pointer_up);
    on_pointer_up = [this, prev_up = std::move(prev_up)](PointerEvent& e) {
        if (m_hbar.handle_pointer_up()) {
            mark_needs_paint();
            return;
        }
        if (prev_up) prev_up(e);
    };
    auto prev_exit = std::move(on_pointer_exit);
    on_pointer_exit = [this, prev_exit = std::move(prev_exit)](PointerEvent& e) {
        m_hbar.handle_pointer_exit();
        if (prev_exit) prev_exit(e);
    };
    auto prev_cancel = std::move(on_pointer_cancel);
    on_pointer_cancel = [this, prev_cancel = std::move(prev_cancel)](PointerEvent& e) {
        m_hbar.handle_pointer_up();
        m_hbar.handle_pointer_exit();
        if (prev_cancel) prev_cancel(e);
    };
}

} // namespace ktui
