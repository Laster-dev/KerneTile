#pragma once

#include "toast_data.hpp"
#include "toast_style.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace ktui {

// WinUI 3 / Windows 11 悬浮通知吐司 (RenderToast)
// 具备原生高斯软阴影、滑入/滑出动效、底部倒计时进度条 (悬停自动暂停)、操作按钮与多条自动堆叠
class RenderToast : public RenderBox {
public:
    RenderToast(ToastDesc desc, Fn<void()> on_finish_close)
        : m_desc(std::move(desc)), m_on_finish_close(std::move(on_finish_close)) {
        m_last_tick = std::chrono::steady_clock::now();
        m_open_start = m_last_tick;
        setup_behavior();
    }

    ~RenderToast() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] Vec2 compute_size() const {
        float w = std::clamp(m_desc.width > 0.0f ? m_desc.width : 340.0f, 260.0f, 460.0f);
        bool has_both = !m_desc.title.empty() && !m_desc.message.empty();
        float h = has_both ? 70.0f : 52.0f;
        if (!m_desc.action_text.empty()) h += 30.0f;
        return Vec2{w, h};
    }

    void set_overlay_tracking(uint64_t overlay_id, Vec2 initial_pos, Fn<void()> on_begin_dismiss) {
        m_overlay_id = overlay_id;
        m_current_x = initial_pos.x;
        m_current_y = initial_pos.y;
        m_target_y = initial_pos.y;
        m_on_begin_dismiss = std::move(on_begin_dismiss);
    }

    void set_target_y(float target_y) noexcept {
        if (std::abs(m_target_y - target_y) > 0.25f) {
            m_target_y = target_y;
            m_pos_animating = true;
            mark_needs_paint();
        }
    }

    void begin_dismiss() {
        if (m_closing) return;
        m_closing = true;
        m_close_start = std::chrono::steady_clock::now();
        if (auto cb = std::move(m_on_begin_dismiss)) {
            cb();
        }
        mark_needs_paint();
    }

    void perform_layout() override {
        set_size(compute_size());
    }

    void paint(PaintContext& ctx) override;

private:
    [[nodiscard]] Color severity_color(bool is_dark) const noexcept;

    void paint_severity_glyph(PaintContext& ctx, Rect r, Color col) const;

    void setup_behavior();

    TapGestureRecognizer m_tap{nullptr};
    HorizontalDragGestureRecognizer m_h_swipe{nullptr};
    VerticalDragGestureRecognizer m_v_swipe{nullptr};
    bool m_arena_tap_active{false};
    bool m_arena_swipe_active{false};
    ToastDesc m_desc;
    bool m_touch_swiping{false};
    PointF m_touch_start{};
    float m_touch_dx{0.0f};
    float m_touch_dy{0.0f};
    Fn<void()> m_on_finish_close;
    Fn<void()> m_on_begin_dismiss;
    uint64_t m_overlay_id{0};
    float m_current_x{0.0f};
    float m_current_y{0.0f};
    float m_target_y{0.0f};
    bool m_pos_animating{false};
    Rect m_close_rect;
    Rect m_action_rect;
    bool m_hovered{false};
    bool m_close_hovered{false};
    bool m_action_hovered{false};
    bool m_closing{false};
    bool m_close_dispatched{false};
    float m_elapsed_life{0.0f};
    std::chrono::steady_clock::time_point m_open_start{};
    std::chrono::steady_clock::time_point m_close_start{};
    std::chrono::steady_clock::time_point m_last_tick{};
};

// 静态便捷弹出器 (Toast::show)，支持多条通知自动垂直错位堆叠与关闭后平滑沉降补位动画
struct Toast {
    static void reflow_placement(ToastPlacement placement) {
        Window* win = Window::active_window();
        if (!win) return;
        const Vec2 win_sz = win->size();
        const float margin = 16.0f;
        const float tb = win->titlebar_height();
        float accumulated_h = 0.0f;
        auto& slots = live_slots();
        for (const auto& s : slots) {
            if (s.placement != placement || s.closing) continue;
            if (auto node = s.node.lock()) {
                float target_y = (placement == ToastPlacement::TopRight)
                    ? (tb + margin + accumulated_h)
                    : std::max(tb + margin, win_sz.y - s.height - margin - accumulated_h);
                node->set_target_y(std::round(target_y));
                accumulated_h += s.height + 10.0f;
            }
        }
    }

    static uint64_t show(const ToastDesc& desc) {
        Window* win = Window::active_window();
        if (!win) return 0;

        auto overlay_id = std::make_shared<uint64_t>(0);
        auto on_close = desc.on_close;
        const ToastPlacement placement = desc.placement;
        auto& active_slots = live_slots();

        // 按同方位未关闭 Toast 的实际高度逐条累加偏移，彻底避免不同高度堆叠重叠
        float accumulated_h = 0.0f;
        int same_place_cnt = 0;
        for (const auto& s : active_slots) {
            if (s.placement == placement && !s.closing) {
                accumulated_h += s.height + 10.0f;
                ++same_place_cnt;
            }
        }
        if (same_place_cnt >= 5) {
            accumulated_h = std::min(accumulated_h, 420.0f);
        }

        auto toast = make_render_node<RenderToast>(
            desc,
            [overlay_id, on_close, placement]() {
                uint64_t id = *overlay_id;
                *overlay_id = 0;
                auto user_cb = on_close; // 先拷贝至栈上，防止 hide_overlay 销毁 RenderToast 与当前 lambda 后悬空
                auto& slots = live_slots();
                slots.erase(std::remove_if(slots.begin(), slots.end(),
                    [id](const Slot& s) { return s.overlay_id == id; }), slots.end());
                if (Window* w = Window::active_window(); w && id != 0) {
                    w->hide_overlay(id);
                }
                reflow_placement(placement);
                if (user_cb) user_cb();
            });

        Vec2 sz = toast->compute_size();
        Vec2 win_sz = win->size();
        const float margin = 16.0f;
        float gx = margin;
        float gy = margin;

        switch (placement) {
            case ToastPlacement::TopRight:
                gx = std::max(margin, win_sz.x - sz.x - margin);
                gy = win->titlebar_height() + margin + accumulated_h;
                break;
            case ToastPlacement::BottomCenter:
                gx = std::max(margin, std::round((win_sz.x - sz.x) * 0.5f));
                gy = std::max(win->titlebar_height() + margin, win_sz.y - sz.y - margin - accumulated_h);
                break;
            case ToastPlacement::BottomRight:
            default:
                gx = std::max(margin, win_sz.x - sz.x - margin);
                gy = std::max(win->titlebar_height() + margin, win_sz.y - sz.y - margin - accumulated_h);
                break;
        }

        Vec2 init_pos{std::round(gx), std::round(gy)};
        OverlayEntry entry;
        entry.content = toast;
        entry.global_pos = init_pos;
        entry.size = sz;
        entry.dismiss_on_outside_click = false;
        entry.is_modal = false;

        uint64_t id = win->show_overlay(std::move(entry));
        *overlay_id = id;
        active_slots.push_back(Slot{id, placement, sz.y, toast, false});
        toast->set_overlay_tracking(id, init_pos, [overlay_id, placement]() {
            uint64_t id_now = *overlay_id;
            for (auto& s : live_slots()) {
                if (s.overlay_id == id_now) {
                    s.closing = true;
                    break;
                }
            }
            reflow_placement(placement);
        });
        return id;
    }

private:
    struct Slot {
        uint64_t overlay_id{0};
        ToastPlacement placement{ToastPlacement::BottomRight};
        float height{72.0f};
        std::weak_ptr<RenderToast> node;
        bool closing{false};
    };
    static std::vector<Slot>& live_slots() {
        static std::vector<Slot> s;
        return s;
    }
};
} // namespace ktui
 // namespace ktui
