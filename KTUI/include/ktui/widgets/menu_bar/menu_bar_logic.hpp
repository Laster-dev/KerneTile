#pragma once

#include "menu_bar_data.hpp"
#include "menu_bar_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace ktui {

// WinUI 3 MenuBar 顶部菜单栏渲染盒
// 严格对齐 Windows 11 Fluent 2 规范：
// - 32px 无边框透明横条，无下拉箭头，无外框描边
// - 柔和 4px 圆角 SubtleFill 悬停/激活滑块，带平滑水平滑动过渡动画
// - 展开任意菜单后，鼠标悬停切换相邻顶层项自动无缝切换下拉菜单 (WinUI 3 / Win32 Hot-Track)
class RenderMenuBar : public RenderBox {
public:
    RenderMenuBar() noexcept {
        cursor_shape = CursorShape::Arrow;
        setup_behavior();
    }

    ~RenderMenuBar() override {
        *m_alive = false;
        close_active_menu();
    }

    void on_unmounted() override {
        close_active_menu();
        RenderBox::on_unmounted();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_items(std::vector<MenuBarItem> items) {
        m_items = std::move(items);
        m_item_rects.clear();
        m_open_index = -1;
        m_hovered_index = -1;
        mark_needs_layout();
    }

    [[nodiscard]] int open_index() const noexcept { return m_open_index; }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

private:
    static constexpr float kBarH = 32.0f;
    static constexpr int64_t kAimDwellMs = 300;

    void clear_aim_cone() noexcept {
        m_aim_active = false;
        m_pending_open_idx = -1;
    }

    [[nodiscard]] bool is_in_dropdown_aim_cone(PointF cur_pos) const noexcept;

    int hit_item(PointF local) const noexcept {
        const size_t limit = std::min(m_item_rects.size(), m_items.size());
        for (size_t i = 0; i < limit; ++i) {
            if (m_item_rects[i].contains(local)) return static_cast<int>(i);
        }
        return -1;
    }

    void close_active_menu();

    void open_menu_at(int idx);

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    void setup_behavior();

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};

    std::vector<MenuBarItem> m_items;
    std::vector<Rect> m_item_rects;
    int m_hovered_index{-1};
    int m_open_index{-1};
    uint64_t m_overlay_id{0};
    Rect m_popup_client_rect{};
    PointF m_prev_mouse_pos{0.0f, 0.0f};
    bool m_has_prev_mouse{false};
    PointF m_aim_apex{0.0f, 0.0f};
    bool m_aim_active{false};
    int m_pending_open_idx{-1};
    std::chrono::steady_clock::time_point m_aim_last_move{};
    bool m_switching{false};
    int m_last_dismiss_idx{-1};
    std::chrono::steady_clock::time_point m_last_dismiss{};

    float m_pill_x{0.0f};
    float m_pill_y{2.0f};
    float m_pill_w{0.0f};
    float m_pill_h{28.0f};
    float m_pill_alpha{0.0f};
    bool m_pill_init{false};
    bool m_has_anim_time{false};
    std::chrono::steady_clock::time_point m_last_anim_time{};
    std::shared_ptr<bool> m_alive{std::make_shared<bool>(true)};
};

struct MenuBarProps {
    std::vector<MenuBarItem> items{};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 MenuBar
class MenuBar : public FluentMixin<MenuBar, RenderMenuBar> {
public:
    MenuBar() = default;
    MenuBar(std::initializer_list<MenuBarItem> list) {
        m_props.items.assign(list.begin(), list.end());
    }
    explicit MenuBar(std::vector<MenuBarItem> list) {
        m_props.items = std::move(list);
    }

    KTUI_FLUENT_PROP(MenuBar, m_props.items, items, std::vector<MenuBarItem>)

    MenuBar& items(std::initializer_list<MenuBarItem> list) & {
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    MenuBar&& items(std::initializer_list<MenuBarItem> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    MenuBarProps m_props;
};

class MenuBarWidget : public Widget {
public:
    explicit MenuBarWidget(const MenuBarProps& desc) : m_desc(desc) {}
    explicit MenuBarWidget(MenuBarProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~MenuBarWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderMenuBar>();
        node->set_items(m_desc.items);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderMenuBar>(node)) {
            n->set_items(m_desc.items);
        }
        apply_bindings(node);
    }

private:
    MenuBarProps m_desc;
};

inline MenuBar::operator WidgetPtr() const& {
    return finalize_widget(make_widget<MenuBarWidget>(m_props));
}
inline MenuBar::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<MenuBarWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
