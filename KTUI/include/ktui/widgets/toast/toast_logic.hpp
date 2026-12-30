#pragma once

#include "toast_data.hpp"
#include "toast_style.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/render_box.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 / Windows 11 悬浮通知吐司 (RenderToast - Pure Logic Layer)
class RenderToast : public RenderBox, public StyleHost {
public:
    RenderToast(ToastDesc desc, Fn<void()> on_finish_close)
        : m_desc(std::move(desc)),
          m_on_finish_close(std::move(on_finish_close)),
          m_style(StyleRegistry::create<IToastStyle, FluentToastStyle>()) {
        m_last_tick = std::chrono::steady_clock::now();
        m_open_start = m_last_tick;
        setup_behavior();
    }

    ~RenderToast() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IToastStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IToastStyle, FluentToastStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IToastStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] const ToastDesc& desc() const noexcept { return m_desc; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] Vec2 compute_size() const {
        const Theme& theme = ThemeContext::current();
        if (m_style) {
            return m_style->measure(m_desc, theme);
        }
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

    void set_os_popup_mode(bool is_os) noexcept { m_is_os_popup = is_os; }
    void set_host_window(Window* win) noexcept { m_host_window = WindowRef(win); }

    void perform_layout() override {
        Vec2 sz = compute_size();
        set_size(sz);
        if (m_style) {
            m_hits = m_style->compute_hit_regions(sz, m_desc, ThemeContext::current());
        }
    }

    void paint(PaintContext& ctx) override;

private:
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
    WindowRef m_host_window;
    uint64_t m_overlay_id{0};
    float m_current_x{0.0f};
    float m_current_y{0.0f};
    float m_target_y{0.0f};
    bool m_pos_animating{false};
    ToastHitRegions m_hits{};
    bool m_hovered{false};
    bool m_close_hovered{false};
    bool m_action_hovered{false};
    bool m_closing{false};
    bool m_close_dispatched{false};
    bool m_is_os_popup{false};
    bool m_has_pushed_pos{false};
    float m_last_pushed_x{0.0f};
    float m_last_pushed_y{0.0f};
    float m_elapsed_life{0.0f};
    std::chrono::steady_clock::time_point m_open_start{};
    std::chrono::steady_clock::time_point m_close_start{};
    std::chrono::steady_clock::time_point m_last_tick{};
    std::unique_ptr<IToastStyle> m_style;
};

// 链式 / 静态便捷弹出器 (Toast("消息").title(...).show() 或 Toast::show(desc))
struct Toast {
    ToastDesc desc;
    std::function<std::unique_ptr<IToastStyle>()> style_factory;

    Toast() = default;
    explicit Toast(std::string message) { desc.message = std::move(message); }

    KTUI_FLUENT_PROP(Toast, desc.title, title, std::string) ///< 主标题文案
    KTUI_FLUENT_PROP(Toast, desc.message, message, std::string) ///< 提示横幅或通知的主体消息内容
    KTUI_FLUENT_PROP_NOEXCEPT(Toast, desc.severity, severity, ToastSeverity) ///< 语义严重程度级别（信息 / 成功 / 警告 / 错误）
    KTUI_FLUENT_PROP_NOEXCEPT(Toast, desc.placement, placement, ToastPlacement) ///< 弹出浮层或图标的放置方位
    KTUI_FLUENT_PROP_NOEXCEPT(Toast, desc.duration_sec, duration_sec, float) ///< 通知或动画持续时间（秒）
    KTUI_FLUENT_PROP_NOEXCEPT(Toast, desc.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Toast, desc.directional_rim, directional_rim, bool) ///< 是否开启光源方向性高光边框
    KTUI_FLUENT_PROP_NOEXCEPT(Toast, desc.acrylic_grain, acrylic_grain, bool) ///< 是否启用亚克力微颗粒噪点质感
    KTUI_FLUENT_PROP(Toast, desc.action_text, action_text, std::string) ///< 内嵌操作按钮文本
    KTUI_FLUENT_PROP(Toast, desc.on_action, on_action, Fn<void()>) ///< 点击操作按钮时触发的回调
    KTUI_FLUENT_PROP(Toast, desc.on_close, on_close, Fn<void()>) ///< 点击关闭按钮时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(Toast, desc.popup_mode, popup_mode, PopupPresentationMode) ///< 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口）

    // 方式 1: 按样式类型直接替换 (例如 Toast("已保存").style<MaterialToastStyle>().show())
    template<typename StyleT>
        requires std::derived_from<StyleT, IToastStyle>
    Toast& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        style_factory = []() -> std::unique_ptr<IToastStyle> {
            return std::make_unique<StyleT>();
        };
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, IToastStyle>
    Toast&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IToastStyle>
    Toast& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        style_factory = [shared_proto]() -> std::unique_ptr<IToastStyle> {
            return shared_proto->clone();
        };
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IToastStyle>
    Toast&& style(StyleT&& proto) && {
        return std::move(style(std::forward<StyleT>(proto)));
    }

    uint64_t show() const {
        return show(desc, style_factory ? style_factory() : nullptr);
    }

    static void dismiss(uint64_t id) {
        if (id == 0) return;
        std::shared_ptr<RenderToast> target;
        for (const auto& s : live_slots()) {
            if (s.overlay_id == id && s.host_win) {
                target = s.node.lock();
                break;
            }
        }
        if (target) {
            target->begin_dismiss();
        }
    }

    static void dismiss_all() {
        std::vector<std::shared_ptr<RenderToast>> targets;
        for (const auto& s : live_slots()) {
            if (auto n = s.node.lock(); n && s.host_win) targets.push_back(std::move(n));
        }
        for (auto& n : targets) {
            n->begin_dismiss();
        }
    }

    static void reflow_placement(ToastPlacement placement, bool is_os_popup = false, Window* preferred_win = nullptr) {
        Window* win = preferred_win ? preferred_win : Window::active_window();
        if (!WindowRef(win)) return;
        const float margin = 16.0f;
        const Rect bounds = is_os_popup
            ? win->monitor_work_area_in_window_coords()
            : Rect::from_xywh(0.0f, win->titlebar_height(), win->size().x, std::max(0.0f, win->size().y - win->titlebar_height()));
        auto& slots = live_slots();
        std::erase_if(slots, [](const Slot& s) { return !s.host_win || s.node.expired(); });
        float accumulated_h = 0.0f;
        for (const auto& s : slots) {
            if (s.placement != placement || s.is_os_popup != is_os_popup || s.closing) continue;
            if (s.host_win.get() != win) continue;
            if (auto node = s.node.lock()) {
                float target_y = (placement == ToastPlacement::TopRight)
                    ? (bounds.min_y + margin + accumulated_h)
                    : std::max(bounds.min_y + margin, bounds.max_y - s.height - margin - accumulated_h);
                node->set_target_y(std::round(target_y));
                accumulated_h += s.height + 10.0f;
            }
        }
    }

    static uint64_t show(const ToastDesc& desc, std::unique_ptr<IToastStyle> custom_style = nullptr) {
        Window* win = Window::active_window();
        if (!win) return 0;

        const auto host = win->ref();
        auto overlay_id = std::make_shared<uint64_t>(0);
        auto on_close = desc.on_close;
        const ToastPlacement placement = desc.placement;
        const bool use_os = win->should_use_os_popup(desc.popup_mode);
        auto& active_slots = live_slots();
        std::erase_if(active_slots, [](const Slot& s) { return !s.host_win || s.node.expired(); });

        // 按同方位且同呈现模式未关闭 Toast 的实际高度逐条累加偏移，彻底避免不同高度堆叠重叠
        float accumulated_h = 0.0f;
        int same_place_cnt = 0;
        for (const auto& s : active_slots) {
            if (s.placement == placement && s.is_os_popup == use_os && !s.closing &&
                s.host_win.get() == win) {
                accumulated_h += s.height + 10.0f;
                ++same_place_cnt;
            }
        }
        if (same_place_cnt >= 5) {
            accumulated_h = std::min(accumulated_h, 420.0f);
        }

        auto toast = make_render_node<RenderToast>(
            desc,
            [host, overlay_id, on_close]() {
                const auto id = *overlay_id;
                auto* owner = host.get();
                if (!owner || !id) return;
                auto user_cb = on_close;
                owner->hide_overlay(id);
                if (user_cb) user_cb();
            });
        if (custom_style) {
            toast->set_style(std::move(custom_style));
        }
        toast->set_os_popup_mode(use_os);
        toast->set_host_window(win);

        Vec2 sz = toast->compute_size();
        const float margin = 16.0f;
        // 系统级 Toast 直接定位在桌面显示器工作区四角；窗口内绘制 Toast 定位在宿主窗口四角
        const Rect bounds = use_os
            ? win->monitor_work_area_in_window_coords()
            : Rect::from_xywh(0.0f, win->titlebar_height(), win->size().x, std::max(0.0f, win->size().y - win->titlebar_height()));
        float gx = bounds.min_x + margin;
        float gy = bounds.min_y + margin;

        switch (placement) {
            case ToastPlacement::TopRight:
                gx = std::max(bounds.min_x + margin, bounds.max_x - sz.x - margin);
                gy = bounds.min_y + margin + accumulated_h;
                break;
            case ToastPlacement::BottomCenter:
                gx = std::max(bounds.min_x + margin, bounds.min_x + std::round((bounds.width() - sz.x) * 0.5f));
                gy = std::max(bounds.min_y + margin, bounds.max_y - sz.y - margin - accumulated_h);
                break;
            case ToastPlacement::BottomRight:
            default:
                gx = std::max(bounds.min_x + margin, bounds.max_x - sz.x - margin);
                gy = std::max(bounds.min_y + margin, bounds.max_y - sz.y - margin - accumulated_h);
                break;
        }

        Vec2 init_pos{std::round(gx), std::round(gy)};
        // 系统级 Toast 初始位置从屏幕边缘外滑入，不操作 WS_EX_LAYERED 以完全兼容 D3D12 Flip-Model 交换链
        Vec2 spawn_pos = init_pos;
        if (use_os) {
            if (placement == ToastPlacement::BottomCenter) {
                spawn_pos.y += sz.y + 24.0f;
            } else {
                spawn_pos.x += sz.x + 24.0f;
            }
        }
        OverlayEntry entry;
        entry.content = toast;
        entry.global_pos = spawn_pos;
        entry.size = sz;
        entry.dismiss_on_outside_click = false;
        entry.is_modal = false;
        entry.allow_os_popup = true;
        entry.presentation_mode = desc.popup_mode;

        // dismiss(id) spans windows, while ordinary overlay ids are window-local.
        static uint64_t next_toast_id = uint64_t{1} << 63;
        entry.id = next_toast_id++;
        entry.on_dismiss = [host, overlay_id, placement, use_os]() {
            const auto id = std::exchange(*overlay_id, 0);
            std::erase_if(live_slots(), [id](const Slot& s) { return s.overlay_id == id; });
            if (auto* owner = host.get()) reflow_placement(placement, use_os, owner);
        };
        if (!host) return 0;
        uint64_t id = win->show_overlay(std::move(entry));
        if (!id) return 0;
        *overlay_id = id;
        active_slots.push_back(Slot{id, placement, sz.y, toast, false, use_os, host});
        toast->set_overlay_tracking(id, init_pos, [overlay_id, placement, use_os, host]() {
            auto* owner = host.get();
            if (!owner || !*overlay_id) return;
            uint64_t id_now = *overlay_id;
            for (auto& s : live_slots()) {
                if (s.overlay_id == id_now) {
                    s.closing = true;
                    break;
                }
            }
            reflow_placement(placement, use_os, owner);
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
        bool is_os_popup{false};
        WindowRef host_win;
    };
    static std::vector<Slot>& live_slots() {
        static std::vector<Slot> s;
        return s;
    }
};

} // namespace ktui
