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

    auto* child = (first_child() ? first_child()->as_render_box() : nullptr);
    auto layout_child = [&](float avail_w) -> Vec2 {
        if (!child) return Vec2{avail_w, 0.0f};
        BoxConstraints child_c;
        child_c.min_width = avail_w;
        child_c.max_width = m_horizontal_scroll ? std::numeric_limits<float>::infinity() : avail_w;
        child_c.min_height = 0.0f;
        child_c.max_height = std::numeric_limits<float>::infinity();
        child->layout(child_c);
        child->set_offset(Vec2{0.0f, 0.0f});
        return child->size();
    };

    Vec2 csz = layout_child(target_w);
    float child_w = csz.x;
    float child_h = csz.y;

    float desired_h = m_height > 0.0f ? m_height : child_h;
    if (m_max_height > 0.0f) {
        desired_h = std::min(desired_h, m_max_height);
    }
    float final_h = m_constraints.constrain_height(desired_h);

    m_reserved_right = 0.0f;
    m_reserved_bottom = 0.0f;
    if (m_scrollbar_mode == ScrollBarLayoutMode::ReserveSpace) {
        constexpr float kGutter = WinUIScrollBar::kTrackWidth + WinUIScrollBar::kRightMargin + 2.0f;
        bool need_v = (child_h > final_h + 0.5f);
        bool need_h = m_horizontal_scroll && (child_w > target_w + 0.5f);
        if (need_h && !need_v && (child_h > std::max(0.0f, final_h - kGutter) + 0.5f)) {
            need_v = true;
        }
        m_reserved_right = need_v ? kGutter : 0.0f;
        m_reserved_bottom = need_h ? kGutter : 0.0f;
        if (need_v && !m_horizontal_scroll && child) {
            const float content_w = std::max(0.0f, target_w - m_reserved_right);
            csz = layout_child(content_w);
            child_w = csz.x;
            child_h = csz.y;
            desired_h = m_height > 0.0f ? m_height : child_h;
            if (m_max_height > 0.0f) {
                desired_h = std::min(desired_h, m_max_height);
            }
            final_h = m_constraints.constrain_height(desired_h);
        }
    }

    m_content_width = child_w;
    m_content_height = child_h;

    set_size(Vec2{target_w, final_h});
    const float vp_w = std::max(0.0f, target_w - m_reserved_right);
    const float vp_h = std::max(0.0f, final_h - m_reserved_bottom);
    m_scroll.physics().set_viewport_extent(vp_h);
    m_scroll.physics().set_max_scroll(std::max(0.0f, m_content_height - vp_h));
    m_hscroll.set_viewport_extent(vp_w);
    m_hscroll.set_max_scroll(std::max(0.0f, m_content_width - vp_w));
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
    Rect content_vp = Rect::from_xywh(
        0.0f, 0.0f,
        std::max(0.0f, size().x - m_reserved_right),
        std::max(0.0f, size().y - m_reserved_bottom));
    ScrollViewData data{
        m_content_height,
        content_vp.height(),
        m_scroll.offset(),
        m_scroll.max_scroll(),
        m_edge_feather,
        m_feather_size,
        m_hscroll.offset(),
        m_hscroll.max_scroll()
    };

    const size_t pre_prim_count = ctx.renderer() ? ctx.renderer()->recorded_primitive_count() : 0u;
    IScrollViewStyle& st = active_style();
    st.push_content_clip(ctx, content_vp, data, m_scroll.physics());
    bool eligible_direct_scroll = false;
    if (m_child_box) {
        // 物理像素整数对齐滚动平移：确保内容与文字随滚动整物理像素同步移动，杜绝子像素抖动并支持 Scroll-Blit 零误差搬移
        const float rs = std::max(0.5f, ctx.render_scale());
        const int32_t phys_x = static_cast<int32_t>(std::lround(m_hscroll.offset() * rs));
        const int32_t phys_y = static_cast<int32_t>(std::lround(m_scroll.offset() * rs));
        const float snapped_x = static_cast<float>(phys_x) / rs;
        const float snapped_y = static_cast<float>(phys_y) / rs;

        if (layout_stable_for_scroll_blit(rs)) {
            const int32_t dpx = phys_x - m_last_paint_phys_x;
            const int32_t dpy = phys_y - m_last_paint_phys_y;
            if (dpx == 0 && dpy != 0 && m_hscroll.max_scroll() <= 0.5f) {
                const float sb_reserve = (m_scroll.max_scroll() > 0.5f) ? (WinUIScrollBar::kTrackWidth + 6.0f) : 0.0f;
                const float top_pad = (m_edge_feather && m_scroll.offset() > 0.5f) ? (m_feather_size + 2.0f) : 0.0f;
                const float bot_pad = (m_edge_feather && m_scroll.offset() < m_scroll.max_scroll() - 0.5f) ? (m_feather_size + 2.0f) : 0.0f;
                Rect safe_vp{
                    vp.min_x,
                    vp.min_y + top_pad,
                    std::max(vp.min_x, vp.max_x - sb_reserve),
                    std::max(vp.min_y + top_pad, vp.max_y - bot_pad)
                };
                ctx.report_scroll_blit(safe_vp, -dpy);
                eligible_direct_scroll = v_anim && !h_anim;
            }
        }
        m_last_paint_phys_x = phys_x;
        m_last_paint_phys_y = phys_y;
        record_paint_layout_state(rs);

        m_child_box->set_offset(Vec2{-snapped_x, -snapped_y});
        PaintContext::OffsetScope scroll_scope(ctx, m_child_box->offset());
        m_child_box->paint(ctx);
        // 子树在绘制期间又触发了重排（折叠动画末帧进度变化等），本帧非纯滚动平移，
        // 禁止位图搬移与跳过脏瓦片重绘，避免旧宽度/旧位置像素残留造成花屏。
        if (m_child_box->needs_layout() || m_child_box->child_needs_layout()) {
            ctx.disable_scroll_blit();
            eligible_direct_scroll = false;
        }
    }
    st.pop_content_clip(ctx);

    const Theme& theme = ThemeContext::current();
    st.paint_overlay(ctx, vp, data, m_scroll, theme, *this);

    if (m_hscroll.max_scroll() > 0.5f && m_content_width > 1.0f) {
        m_hbar.paint(ctx, hscroll_viewport(), m_content_width, m_hscroll.offset(), theme);
    }

    if (eligible_direct_scroll && !ctx.scroll_blit_hint().blocked && !ctx.direct_repaint_candidate().valid) {
        ctx.register_direct_repaint_candidate(this, vp, true, pre_prim_count);
    }
}

bool RenderScrollView::try_direct_cpu_scroll_repaint(
    kernetile::KerneTileRenderer* renderer,
    uint8_t* dst_bgra, uint32_t fb_w, uint32_t fb_h,
    float render_scale, bool pixel_snapping,
    Vec2 world_origin_logical,
    const Rect& clip_px,
    std::span<const kernetile::core::UiPrimitive> backdrop_prims,
    uint32_t& out_dirty_x, uint32_t& out_dirty_y,
    uint32_t& out_dirty_w, uint32_t& out_dirty_h)
{
    out_dirty_x = out_dirty_y = out_dirty_w = out_dirty_h = 0u;
    if (!renderer || !dst_bgra || !m_child_box || fb_w == 0 || fb_h == 0) return false;
    if (m_hscroll.max_scroll() > 0.5f || !m_has_last_paint_pos) return false;

    const float rs = std::max(0.5f, render_scale);
    if (!layout_stable_for_scroll_blit(rs)) return false;
    if (m_child_box->needs_layout() || m_child_box->child_needs_layout()) return false;

    const float prev_offset = m_scroll.offset();
    const bool v_anim = m_scroll.update_frame();
    const bool h_anim = m_hscroll.update();
    const bool hbar_anim = m_hbar.update_animations(m_scroll.is_viewport_hovered());
    if (h_anim || hbar_anim) return false;
    if (m_on_scroll && std::abs(m_scroll.offset() - prev_offset) > 0.01f) {
        m_on_scroll(m_scroll.offset(), m_scroll.physics().velocity());
    }

    const int32_t phys_y = static_cast<int32_t>(std::lround(m_scroll.offset() * rs));
    const int32_t dpy = phys_y - m_last_paint_phys_y;
    const float snapped_y = static_cast<float>(phys_y) / rs;
    const float snapped_x = static_cast<float>(m_last_paint_phys_x) / rs;
    m_child_box->set_offset(Vec2{-snapped_x, -snapped_y});

    if (dpy == 0) {
        if (v_anim) mark_needs_paint();
        return true; // 亚像素尾速未满 1 物理像素：0 光栅、0 BitBlt
    }

    const Rect vp = Rect::from_xywh(0.0f, 0.0f, size().x, size().y);
    const float sb_reserve = (m_scroll.max_scroll() > 0.5f) ? (WinUIScrollBar::kTrackWidth + 6.0f) : 0.0f;
    const float top_pad = m_edge_feather ? (m_feather_size + 2.0f) : 0.0f;
    const float bot_pad = m_edge_feather ? (m_feather_size + 2.0f) : 0.0f;

    const int32_t vp_x0 = std::max<int32_t>(0, static_cast<int32_t>(std::ceil(std::max(clip_px.min_x, world_origin_logical.x * rs))));
    const int32_t vp_y0 = std::max<int32_t>(0, static_cast<int32_t>(std::ceil(std::max(clip_px.min_y, world_origin_logical.y * rs))));
    const int32_t vp_x1 = std::min<int32_t>(static_cast<int32_t>(fb_w), static_cast<int32_t>(std::floor(std::min(clip_px.max_x, (world_origin_logical.x + vp.max_x) * rs))));
    const int32_t vp_y1 = std::min<int32_t>(static_cast<int32_t>(fb_h), static_cast<int32_t>(std::floor(std::min(clip_px.max_y, (world_origin_logical.y + vp.max_y) * rs))));
    if (vp_x1 - vp_x0 < 64 || vp_y1 - vp_y0 < 64) return false;

    const int32_t safe_x0 = vp_x0;
    const int32_t safe_x1 = std::max(safe_x0, vp_x1 - static_cast<int32_t>(std::ceil(sb_reserve * rs)));
    const int32_t safe_y0 = std::min(vp_y1, vp_y0 + static_cast<int32_t>(std::ceil(top_pad * rs)));
    const int32_t safe_y1 = std::max(safe_y0, vp_y1 - static_cast<int32_t>(std::ceil(bot_pad * rs)));
    const int32_t safe_w = safe_x1 - safe_x0;
    const int32_t safe_h = safe_y1 - safe_y0;
    const int32_t shift = std::abs(dpy);
    if (safe_w < 64 || safe_h < 64 || shift >= safe_h / 2) return false;

    // 1. 直接在目标 BGRA8 DIB 上垂直 memcpy 搬移安全视口内容 (耗时 ~0.10 ms)
    const size_t row_bytes = static_cast<size_t>(safe_w) * 4u;
    const size_t stride_bytes = static_cast<size_t>(fb_w) * 4u;
    const size_t x_off_bytes = static_cast<size_t>(safe_x0) * 4u;
    const int32_t dy = -dpy; // offset 增大 => 内容向上搬移 => dy < 0
    int32_t dirty_strip_y0 = 0, dirty_strip_y1 = 0;
    if (dy < 0) {
        for (int32_t y = safe_y0; y < safe_y1 - shift; ++y) {
            std::memcpy(dst_bgra + static_cast<size_t>(y) * stride_bytes + x_off_bytes,
                        dst_bgra + static_cast<size_t>(y + shift) * stride_bytes + x_off_bytes,
                        row_bytes);
        }
        dirty_strip_y0 = std::max(vp_y0, safe_y1 - shift - 2);
        dirty_strip_y1 = vp_y1;
    } else {
        for (int32_t y = safe_y1 - 1; y >= safe_y0 + shift; --y) {
            std::memcpy(dst_bgra + static_cast<size_t>(y) * stride_bytes + x_off_bytes,
                        dst_bgra + static_cast<size_t>(y - shift) * stride_bytes + x_off_bytes,
                        row_bytes);
        }
        dirty_strip_y0 = vp_y0;
        dirty_strip_y1 = std::min(vp_y1, safe_y0 + shift + 2);
    }

    // 2. 仅录制并光栅化新露出窄条 + 羽化边 + 右侧滚动条
    // 关键：16x16 瓦片光栅器整块写回 [tx0*16..tx1*16+16) x [ty0*16..ty1*16+16)，
    // 先把外扩到 16px 瓦片边界的边框像素备份，渲染完毕后再精准还原 [rx0..rx1) x [ry0..ry1) 外的像素，
    // 确保 0 横向切条、0 侵入左侧导航栏/顶栏！
    const Theme& theme = ThemeContext::current();
    IScrollViewStyle& st = active_style();
    ScrollViewData data{
        m_content_height, size().y, m_scroll.offset(), m_scroll.max_scroll(), m_edge_feather, m_feather_size,
        m_hscroll.offset(), m_hscroll.max_scroll()
    };

    thread_local std::vector<uint8_t> tl_guard_top;
    thread_local std::vector<uint8_t> tl_guard_bot;
    thread_local std::vector<uint8_t> tl_guard_left;
    thread_local std::vector<uint8_t> tl_guard_right;

    auto paint_strip_region = [&](int32_t rx0, int32_t ry0, int32_t rx1, int32_t ry1, bool include_overlay) {
        if (rx1 <= rx0 || ry1 <= ry0) return;
        const int32_t ax0 = rx0 & ~15;
        const int32_t ay0 = ry0 & ~15;
        const int32_t ax1 = std::min<int32_t>(static_cast<int32_t>(fb_w), (rx1 + 15) & ~15);
        const int32_t ay1 = std::min<int32_t>(static_cast<int32_t>(fb_h), (ry1 + 15) & ~15);
        const int32_t aw = ax1 - ax0;
        const int32_t top_h = ry0 - ay0;
        const int32_t bot_h = ay1 - ry1;
        const int32_t left_w = rx0 - ax0;
        const int32_t right_w = ax1 - rx1;
        const int32_t mid_h = ry1 - ry0;

        if (top_h > 0) {
            tl_guard_top.resize(static_cast<size_t>(top_h) * aw * 4u);
            for (int32_t y = 0; y < top_h; ++y) {
                std::memcpy(tl_guard_top.data() + static_cast<size_t>(y) * aw * 4u,
                            dst_bgra + (static_cast<size_t>(ay0 + y) * fb_w + ax0) * 4u,
                            static_cast<size_t>(aw) * 4u);
            }
        }
        if (bot_h > 0) {
            tl_guard_bot.resize(static_cast<size_t>(bot_h) * aw * 4u);
            for (int32_t y = 0; y < bot_h; ++y) {
                std::memcpy(tl_guard_bot.data() + static_cast<size_t>(y) * aw * 4u,
                            dst_bgra + (static_cast<size_t>(ry1 + y) * fb_w + ax0) * 4u,
                            static_cast<size_t>(aw) * 4u);
            }
        }
        if (left_w > 0 && mid_h > 0) {
            tl_guard_left.resize(static_cast<size_t>(mid_h) * left_w * 4u);
            for (int32_t y = 0; y < mid_h; ++y) {
                std::memcpy(tl_guard_left.data() + static_cast<size_t>(y) * left_w * 4u,
                            dst_bgra + (static_cast<size_t>(ry0 + y) * fb_w + ax0) * 4u,
                            static_cast<size_t>(left_w) * 4u);
            }
        }
        if (right_w > 0 && mid_h > 0) {
            tl_guard_right.resize(static_cast<size_t>(mid_h) * right_w * 4u);
            for (int32_t y = 0; y < mid_h; ++y) {
                std::memcpy(tl_guard_right.data() + static_cast<size_t>(y) * right_w * 4u,
                            dst_bgra + (static_cast<size_t>(ry0 + y) * fb_w + rx1) * 4u,
                            static_cast<size_t>(right_w) * 4u);
            }
        }

        renderer->begin_frame();
        if (!backdrop_prims.empty()) {
            renderer->push_raw_primitives(backdrop_prims);
        }
        PaintContext ctx(renderer, rs, pixel_snapping);
        const Rect strip_world_log{
            static_cast<float>(rx0) / rs, static_cast<float>(ry0) / rs,
            static_cast<float>(rx1) / rs, static_cast<float>(ry1) / rs
        };
        ctx.push_clip(strip_world_log, 0.0f);
        {
            PaintContext::OffsetScope origin_scope(ctx, world_origin_logical);
            st.push_content_clip(ctx, vp, data, m_scroll.physics());
            {
                PaintContext::OffsetScope scroll_scope(ctx, m_child_box->offset());
                m_child_box->paint(ctx);
            }
            st.pop_content_clip(ctx);
            if (include_overlay) {
                st.paint_overlay(ctx, vp, data, m_scroll, theme, *this);
            }
        }
        ctx.pop_clip();
        renderer->render_region_to_bgra8(
            dst_bgra,
            static_cast<uint32_t>(rx0), static_cast<uint32_t>(ry0),
            static_cast<uint32_t>(rx1 - rx0), static_cast<uint32_t>(ry1 - ry0));

        // 精准恢复跨 16px 瓦片边界但位于 [rx0..rx1) x [ry0..ry1) 之外的像素
        if (top_h > 0) {
            for (int32_t y = 0; y < top_h; ++y) {
                std::memcpy(dst_bgra + (static_cast<size_t>(ay0 + y) * fb_w + ax0) * 4u,
                            tl_guard_top.data() + static_cast<size_t>(y) * aw * 4u,
                            static_cast<size_t>(aw) * 4u);
            }
        }
        if (bot_h > 0) {
            for (int32_t y = 0; y < bot_h; ++y) {
                std::memcpy(dst_bgra + (static_cast<size_t>(ry1 + y) * fb_w + ax0) * 4u,
                            tl_guard_bot.data() + static_cast<size_t>(y) * aw * 4u,
                            static_cast<size_t>(aw) * 4u);
            }
        }
        if (left_w > 0 && mid_h > 0) {
            for (int32_t y = 0; y < mid_h; ++y) {
                std::memcpy(dst_bgra + (static_cast<size_t>(ry0 + y) * fb_w + ax0) * 4u,
                            tl_guard_left.data() + static_cast<size_t>(y) * left_w * 4u,
                            static_cast<size_t>(left_w) * 4u);
            }
        }
        if (right_w > 0 && mid_h > 0) {
            for (int32_t y = 0; y < mid_h; ++y) {
                std::memcpy(dst_bgra + (static_cast<size_t>(ry0 + y) * fb_w + rx1) * 4u,
                            tl_guard_right.data() + static_cast<size_t>(y) * right_w * 4u,
                            static_cast<size_t>(right_w) * 4u);
            }
        }
    };

    paint_strip_region(safe_x0, dirty_strip_y0, safe_x1, dirty_strip_y1, false);
    if (m_edge_feather) {
        if (dy < 0 && safe_y0 > vp_y0) {
            paint_strip_region(safe_x0, vp_y0, safe_x1, safe_y0, false);
        } else if (dy > 0 && vp_y1 > safe_y1) {
            paint_strip_region(safe_x0, safe_y1, safe_x1, vp_y1, false);
        }
    }
    if (vp_x1 > safe_x1) {
        paint_strip_region(safe_x1, vp_y0, vp_x1, vp_y1, true);
    }

    m_last_paint_phys_y = phys_y;
    record_paint_layout_state(rs);
    if (v_anim) mark_needs_paint();
    out_dirty_x = static_cast<uint32_t>(vp_x0);
    out_dirty_y = static_cast<uint32_t>(vp_y0);
    out_dirty_w = static_cast<uint32_t>(vp_x1 - vp_x0);
    out_dirty_h = static_cast<uint32_t>(vp_y1 - vp_y0);
    return true;
}

void RenderScrollView::setup_behavior() {
    set_repaint_boundary(true); // 独立重绘边界：平滑惯性滚动不污染祖先 m_needs_paint，支持路线 1-B 直通窄条滚动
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
