#pragma once

#include "scrollbar.hpp"
#include "smooth_scroll_physics.hpp"
#include <ktui/core/fn.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/event/gesture_recognizer.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme.hpp>
#include <ktui/tree/render_box.hpp>

#include <algorithm>
#include <cmath>

namespace ktui {

// 通用垂直滚动行为控制器：统一封装物理引擎、WinUI 滚动条、触控竞技场拖拽手势、滚轮与边缘羽化裁切
class ScrollableController {
public:
    struct Config {
        Fn<Rect()> get_viewport;
        Fn<float()> get_content_height;
        Fn<void()> on_scroll_changed;
        Fn<bool(const PointerEvent&)> can_start_touch_drag;
        float line_step{32.0f};
        bool enable_touch_drag{true};
        bool allow_touch_drag_without_overflow{true};
    };

    ScrollableController() = default;
    ~ScrollableController() { detach(); }

    ScrollableController(const ScrollableController&) = delete;
    ScrollableController& operator=(const ScrollableController&) = delete;

    void detach() noexcept {
        if (auto* host = m_host.get(); host && m_touch_attached) {
            host->remove_recognizer(&m_touch_drag);
            host->remove_recognizer(&m_scrollbar_claim);
        }
        m_touch_attached = false;
        m_host = {};
        m_cfg = {};
    }

    void attach(RenderBox& host, Config cfg) {
        if (m_host.get() != &host || (!cfg.enable_touch_drag && m_touch_attached)) {
            detach();
        }
        m_host = WeakBoxRef(&host);
        assert(m_host && "Cannot attach a scroll controller to a destroyed host");
        m_cfg = std::move(cfg);

        if (m_cfg.enable_touch_drag && !m_touch_attached) {
            m_touch_attached = true;
            m_touch_drag.touch_only = true;
            m_touch_drag.allow_pointer_predicate = [this](const PointerEvent& e) -> bool {
                if (!has_valid_geometry()) return false;
                if (m_cfg.can_start_touch_drag && !m_cfg.can_start_touch_drag(e)) {
                    return false;
                }
                if (hit_test_scrollbar(e.local_position, e.device_kind)) {
                    return false;
                }
                if (m_physics.max_scroll() > 0.0f) {
                    return true;
                }
                return m_cfg.allow_touch_drag_without_overflow && m_physics.is_rubber_band_enabled();
            };
            m_touch_drag.should_eager_accept_on_down = [this](const PointerEvent&) -> bool {
                const bool braked = (std::abs(m_physics.velocity()) > 45.0f) ||
                                    m_physics.is_bouncing() ||
                                    (std::abs(m_physics.overscroll_amount()) > 0.5f);
                if (braked) {
                    m_was_braked_on_down = true;
                    m_suppress_next_up_tap = true;
                }
                return braked;
            };
            m_touch_drag.on_start = [this](const DragStartDetails&) {
                m_touch_dragging = true;
                if (m_was_braked_on_down) {
                    m_suppress_next_up_tap = true;
                }
                m_physics.begin_touch_drag();
                m_scrollbar.notify_activity();
                mark_host_paint();
            };
            m_touch_drag.on_update = [this](const DragUpdateDetails& d) {
                if (!m_touch_dragging) return;
                if (std::abs(d.primary_delta) > 0.5f) {
                    m_suppress_next_up_tap = true;
                }
                m_physics.apply_touch_drag(d.primary_delta);
                m_scrollbar.notify_activity();
                notify_scroll_changed();
                mark_host_paint();
            };
            m_touch_drag.on_end = [this](const DragEndDetails&) {
                if (!m_touch_dragging) return;
                m_touch_dragging = false;
                m_was_braked_on_down = false;
                m_physics.end_touch_drag();
                m_scrollbar.notify_activity();
                notify_scroll_changed();
                mark_host_paint();
            };
            m_touch_drag.on_cancel = [this]() {
                if (m_touch_dragging) {
                    m_touch_dragging = false;
                    m_was_braked_on_down = false;
                    m_physics.end_touch_drag();
                    notify_scroll_changed();
                    mark_host_paint();
                }
            };
            host.add_recognizer(&m_touch_drag);

            // 命中内层滚动条时立即抢占手势竞技场，防止拖动内层滚动条时带动外层 ScrollView 滚动
            m_scrollbar_claim.allow_pointer_predicate = [this](const PointerEvent& e) -> bool {
                return has_valid_geometry() && hit_test_scrollbar(e.local_position, e.device_kind);
            };
            m_scrollbar_claim.should_eager_accept_on_down = [](const PointerEvent&) { return true; };
            m_scrollbar_claim.on_start = [](const DragStartDetails&) {};
            host.add_recognizer(&m_scrollbar_claim);
        }
    }

    // 供纯滚动容器（如 ScrollView / VirtualList）一键绑定标准指针回调
    void bind_standard_handlers(RenderBox& host, bool notify_bar_on_enter = false) {
        host.on_pointer_enter = [this, notify_bar_on_enter](PointerEvent&) {
            handle_pointer_enter(notify_bar_on_enter);
        };
        host.on_pointer_exit = [this](PointerEvent&) {
            handle_pointer_exit();
        };
        host.on_pointer_scroll = [this](PointerEvent& e) {
            handle_pointer_wheel(e);
        };
        host.on_pointer_hover = [this](PointerEvent& e) {
            handle_pointer_hover(e);
        };
        host.on_pointer_move = [this](PointerEvent& e) {
            handle_pointer_move(e);
        };
        host.on_pointer_down = [this](PointerEvent& e) {
            if (e.button == PointerButton::Primary) {
                handle_pointer_down(e);
            }
        };
        host.on_pointer_up = [this](PointerEvent& e) {
            handle_pointer_up(e);
        };
        host.on_pointer_cancel = [this](PointerEvent&) {
            handle_pointer_cancel();
        };
    }

    [[nodiscard]] SmoothScrollPhysics& physics() noexcept { return m_physics; }
    [[nodiscard]] const SmoothScrollPhysics& physics() const noexcept { return m_physics; }
    [[nodiscard]] WinUIScrollBar& scrollbar() noexcept { return m_scrollbar; }
    [[nodiscard]] const WinUIScrollBar& scrollbar() const noexcept { return m_scrollbar; }
    [[nodiscard]] VerticalDragGestureRecognizer& touch_recognizer() noexcept { return m_touch_drag; }

    [[nodiscard]] float offset() const noexcept { return m_physics.offset(); }
    [[nodiscard]] float max_scroll() const noexcept { return m_physics.max_scroll(); }
    [[nodiscard]] bool is_viewport_hovered() const noexcept { return m_viewport_hovered; }
    [[nodiscard]] bool is_touch_dragging() const noexcept { return m_touch_dragging; }
    [[nodiscard]] bool is_scrollbar_dragging() const noexcept { return m_scrollbar.is_dragging(); }
    [[nodiscard]] bool is_rubber_band_enabled() const noexcept { return m_physics.is_rubber_band_enabled(); }

    void set_rubber_band_enabled(bool enabled) noexcept {
        if (m_physics.is_rubber_band_enabled() != enabled) {
            m_physics.set_rubber_band_enabled(enabled);
            notify_scroll_changed();
            mark_host_paint();
        }
    }

    void scroll_to(float target_offset) {
        m_physics.scroll_to(target_offset);
        m_scrollbar.notify_activity();
        notify_scroll_changed();
        mark_host_paint();
    }

    void scroll_by(float delta_px) {
        m_physics.scroll_by(delta_px);
        m_scrollbar.notify_activity();
        notify_scroll_changed();
        mark_host_paint();
    }

    void jump_to(float target_offset) {
        m_physics.jump_to(target_offset);
        m_scrollbar.notify_activity();
        notify_scroll_changed();
        mark_host_paint();
    }

    [[nodiscard]] bool hit_test_scrollbar(PointF local_pos,
                                            PointerDeviceKind kind = PointerDeviceKind::Mouse) const noexcept {
        if (!has_valid_geometry()) return false;
        const Rect vp = m_cfg.get_viewport();
        const float total_h = m_cfg.get_content_height();
        const auto m = m_scrollbar.compute_metrics(vp, total_h, m_physics.offset());
        return m_scrollbar.hit_test(local_pos, m, kind) != WinUIScrollBar::HitPart::None;
    }

    // 推进每帧滚动物理与滚动条展开/收起动画；若需要重绘则返回 true
    [[nodiscard]] bool update_frame() {
        return update_frame(m_viewport_hovered);
    }

    [[nodiscard]] bool update_frame(bool hovered) {
        const float prev = m_physics.offset();
        const bool anim_scroll = m_physics.update();
        const bool anim_bar = m_scrollbar.update_animations(hovered);
        if (std::abs(m_physics.offset() - prev) > 1e-5f) {
            notify_scroll_changed();
        }
        return anim_scroll || anim_bar;
    }

    void paint_scrollbar(PaintContext& ctx, const Theme& theme) {
        if (!has_valid_geometry()) return;
        paint_scrollbar(ctx, m_cfg.get_viewport(), m_cfg.get_content_height(), theme);
    }

    void paint_scrollbar(PaintContext& ctx, Rect viewport_rect, float content_height, const Theme& theme) {
        m_scrollbar.paint(ctx, viewport_rect, content_height, m_physics.offset(), theme);
    }

    static void push_feathered_clip(PaintContext& ctx,
                                    Rect vp,
                                    float corner_radius,
                                    const SmoothScrollPhysics& physics,
                                    bool enabled,
                                    float feather_size,
                                    const SmoothScrollPhysics* h_physics = nullptr) {
        float top_f = 0.0f;
        float bot_f = 0.0f;
        float left_f = 0.0f;
        float right_f = 0.0f;
        if (enabled && feather_size > 0.5f) {
            if (vp.height() > 8.0f) {
                const float cap = std::min(feather_size, vp.height() * 0.35f);
                const float off = physics.offset();
                top_f = std::clamp(off, 0.0f, cap);
                const float rem = std::max(0.0f, physics.max_scroll() - off);
                bot_f = std::clamp(rem, 0.0f, cap);
            }
            if (h_physics && h_physics->max_scroll() > 0.5f && vp.width() > 8.0f) {
                const float hcap = std::min(feather_size, vp.width() * 0.25f);
                const float hoff = h_physics->offset();
                left_f = std::clamp(hoff, 0.0f, hcap);
                const float hrem = std::max(0.0f, h_physics->max_scroll() - hoff);
                right_f = std::clamp(hrem, 0.0f, hcap);
            }
        }
        ctx.push_feathered_clip(vp, corner_radius, top_f, bot_f, left_f, right_f);
    }

    static void push_feathered_clip_2d(PaintContext& ctx,
                                       Rect vp,
                                       float corner_radius,
                                       const SmoothScrollPhysics& v_physics,
                                       float h_offset,
                                       float h_max_scroll,
                                       bool enabled,
                                       float feather_size) {
        float top_f = 0.0f;
        float bot_f = 0.0f;
        float left_f = 0.0f;
        float right_f = 0.0f;
        if (enabled && feather_size > 0.5f) {
            if (vp.height() > 8.0f) {
                const float cap = std::min(feather_size, vp.height() * 0.35f);
                const float off = v_physics.offset();
                top_f = std::clamp(off, 0.0f, cap);
                const float rem = std::max(0.0f, v_physics.max_scroll() - off);
                bot_f = std::clamp(rem, 0.0f, cap);
            }
            if (h_max_scroll > 0.5f && vp.width() > 8.0f) {
                const float hcap = std::min(feather_size, vp.width() * 0.25f);
                left_f = std::clamp(h_offset, 0.0f, hcap);
                const float hrem = std::max(0.0f, h_max_scroll - h_offset);
                right_f = std::clamp(hrem, 0.0f, hcap);
            }
        }
        ctx.push_feathered_clip(vp, corner_radius, top_f, bot_f, left_f, right_f);
    }

    bool handle_pointer_wheel(PointerEvent& e) {
        if (m_physics.max_scroll() > 0.0f) {
            m_physics.add_wheel_delta(e.delta.y);
            m_scrollbar.notify_activity();
            notify_scroll_changed();
            mark_host_paint();
            e.stop_propagation();
            return true;
        }
        return false;
    }

    bool handle_pointer_hover(PointerEvent& e, bool* out_consumed = nullptr) {
        if (!has_valid_geometry()) {
            if (out_consumed) *out_consumed = false;
            return false;
        }
        bool consumed = false;
        const bool dirty = m_scrollbar.handle_pointer_hover(
            e.local_position, m_cfg.get_viewport(), m_cfg.get_content_height(), m_physics.offset(), consumed);
        if (out_consumed) *out_consumed = consumed;
        if (dirty) {
            mark_host_paint();
        }
        return dirty;
    }

    // 返回 true 表示本次 Move 已被触控滚动或滚动条拖拽消费，调用方无需再处理自身拖拽
    bool handle_pointer_move(PointerEvent& e) {
        if (m_touch_dragging && e.device_kind == PointerDeviceKind::Touch) {
            return true;
        }
        if (!has_valid_geometry()) return false;
        bool consumed = false;
        if (m_scrollbar.handle_pointer_move(
                e.local_position, m_cfg.get_viewport(), m_cfg.get_content_height(), m_physics, consumed)) {
            notify_scroll_changed();
            mark_host_paint();
        }
        if (consumed) {
            e.stop_propagation();
        }
        return consumed;
    }

    bool handle_pointer_down(PointerEvent& e) {
        if (!m_touch_dragging) {
            m_suppress_next_up_tap = false;
            m_was_braked_on_down = false;
        }
        if (!has_valid_geometry()) return false;
        if (m_scrollbar.handle_pointer_down(
                e.local_position, m_cfg.get_viewport(), m_cfg.get_content_height(),
                m_physics, m_cfg.line_step, e.device_kind)) {
            notify_scroll_changed();
            mark_host_paint();
            e.stop_propagation();
            return true;
        }
        return false;
    }

    bool handle_pointer_up(PointerEvent& e, bool stop_prop = true) {
        const bool sb_released = m_scrollbar.handle_pointer_up();
        if (sb_released) {
            mark_host_paint();
            if (stop_prop) e.stop_propagation();
        }
        return sb_released;
    }

    // 消费一次“刚结束触控拖拽或惯性点停”标记，用于在 PointerUp 时抑制子项/行点击误触发
    [[nodiscard]] bool consume_touch_scroll_ended() noexcept {
        const bool was_touch_scroll = m_suppress_next_up_tap;
        m_suppress_next_up_tap = false;
        return was_touch_scroll;
    }

    void handle_pointer_enter(bool notify_bar = false) {
        m_viewport_hovered = true;
        if (notify_bar) {
            m_scrollbar.notify_activity();
        }
        mark_host_paint();
    }

    void handle_pointer_exit() {
        m_viewport_hovered = false;
        m_scrollbar.handle_pointer_exit();
        mark_host_paint();
    }

    void handle_pointer_cancel() {
        const bool need_end = m_touch_dragging || (std::abs(m_physics.overscroll_amount()) > 0.05f);
        m_viewport_hovered = false;
        m_touch_dragging = false;
        m_suppress_next_up_tap = false;
        m_was_braked_on_down = false;
        if (need_end) {
            m_physics.end_touch_drag();
        }
        m_scrollbar.handle_pointer_up();
        m_scrollbar.handle_pointer_exit();
        notify_scroll_changed();
        mark_host_paint();
    }

private:
    [[nodiscard]] bool has_valid_geometry() const noexcept {
        return static_cast<bool>(m_cfg.get_viewport) && static_cast<bool>(m_cfg.get_content_height);
    }

    void notify_scroll_changed() {
        if (m_cfg.on_scroll_changed) {
            m_cfg.on_scroll_changed();
        }
    }

    void mark_host_paint() {
        if (auto* host = m_host.get()) {
            host->mark_needs_paint();
        }
    }

    WeakBoxRef<> m_host;
    Config m_cfg;
    SmoothScrollPhysics m_physics;
    WinUIScrollBar m_scrollbar;
    VerticalDragGestureRecognizer m_touch_drag;
    PanGestureRecognizer m_scrollbar_claim;
    bool m_touch_attached{false};
    bool m_viewport_hovered{false};
    bool m_touch_dragging{false};
    bool m_suppress_next_up_tap{false};
    bool m_was_braked_on_down{false};
};

} // namespace ktui
