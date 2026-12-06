#pragma once

#include "menu_bar_data.hpp"
#include "menu_bar_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 MenuBar 顶部菜单栏渲染盒 (Logic Layer)
// 专注 Hot-Track 切换、预测锥防误触与弹出菜单生命周期；测量排布与滑动胶囊绘制完全委托给 IMenuBarStyle
class RenderMenuBar : public RenderBox, public StyleHost {
public:
    RenderMenuBar() noexcept
        : m_style(StyleRegistry::create<IMenuBarStyle, FluentMenuBarStyle>()) {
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

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IMenuBarStyle> style, uintptr_t tag = 0) {
        m_style = style ? std::move(style) : StyleRegistry::create<IMenuBarStyle, FluentMenuBarStyle>();
        m_style_tag = tag;
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IMenuBarStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] uintptr_t style_tag() const noexcept { return m_style_tag; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_items(std::vector<MenuBarItem> items) {
        close_active_menu();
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
    uintptr_t m_style_tag{0};
    static constexpr int64_t kAimDwellMs = 300;

    [[nodiscard]] float bar_height() const noexcept {
        return m_style ? m_style->bar_height() : 32.0f;
    }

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

    std::unique_ptr<IMenuBarStyle> m_style;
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
    std::shared_ptr<bool> m_alive{std::make_shared<bool>(true)};
};

struct MenuBarProps {
    std::vector<MenuBarItem> items{};
    StyleFactory<IMenuBarStyle> style_factory{};
    uintptr_t style_tag{0};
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

    KTUI_FLUENT_PROP(MenuBar, m_props.items, items, std::vector<MenuBarItem>) ///< 下拉选项、菜单项或子卡片集合

    template <typename ConcreteStyle>
        requires std::is_base_of_v<IMenuBarStyle, ConcreteStyle>
    MenuBar& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IMenuBarStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IMenuBarStyle, ConcreteStyle>
    MenuBar&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<IMenuBarStyle, std::decay_t<ConcreteStyle>>
    MenuBar& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<IMenuBarStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IMenuBarStyle, std::decay_t<ConcreteStyle>>
    MenuBar&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    MenuBar& items(std::initializer_list<MenuBarItem> list) & { ///< 设置子项/下拉选项/菜单项列表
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
    template <typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char tag = 0;
        return reinterpret_cast<uintptr_t>(&tag);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> seq{1};
        return (seq.fetch_add(1, std::memory_order_relaxed) << 1) | uintptr_t{1};
    }

    MenuBarProps m_props;
};

class MenuBarWidget : public Widget {
public:
    explicit MenuBarWidget(const MenuBarProps& desc) : m_desc(desc) {}
    explicit MenuBarWidget(MenuBarProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~MenuBarWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderMenuBar>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        node->set_items(m_desc.items);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderMenuBar>(node)) {
            if (m_desc.style_factory && n->style_tag() != m_desc.style_tag) {
                n->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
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
