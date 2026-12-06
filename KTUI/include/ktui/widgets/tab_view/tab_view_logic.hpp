#pragma once

#include "tab_view_data.hpp"
#include "tab_view_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 TabView 多标签页渲染盒 (Logic Layer)
// 专注标签切换、关闭/新建回调、动态内容挂载与键盘/指针交互；视觉与滑块/滑入动效全部委托给 ITabViewStyle
class RenderTabView : public RenderBox, public StyleHost {
public:
    RenderTabView() noexcept
        : m_style(StyleRegistry::create<ITabViewStyle, FluentTabViewStyle>()) {
        is_focusable = true;
        setup_behavior();
        on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
            if (ev.is_down() && !m_tabs.empty()) {
                if (ev.logical_key == LogicalKey::arrow_left || ev.logical_key == LogicalKey::arrow_right) {
                    int n = static_cast<int>(m_tabs.size());
                    int next = (ev.logical_key == LogicalKey::arrow_left)
                                   ? ((m_selected_index <= 0) ? (n - 1) : (m_selected_index - 1))
                                   : ((m_selected_index + 1) % n);
                    if (next != m_selected_index) {
                        int old_idx = m_selected_index;
                        m_selected_index = next;
                        if (m_style) m_style->on_tab_switched(old_idx, next, *this);
                        rebuild_active_content();
                        mark_needs_layout();
                        if (m_on_selection_changed) m_on_selection_changed(m_selected_index);
                    }
                    return KeyEventResult::Handled;
                }
            }
            return KeyEventResult::Ignored;
        };
    }

    ~RenderTabView() override = default;

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<ITabViewStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<ITabViewStyle, FluentTabViewStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ITabViewStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::TabList;
        if (m_selected_index >= 0 && m_selected_index < static_cast<int>(m_tabs.size())) {
            out.name = m_tabs[static_cast<size_t>(m_selected_index)].header();
        }
    }

    void set_properties(std::vector<TabViewItem> tabs,
                        int selected_index,
                        bool show_add_button,
                        float height,
                        Fn<WidgetPtr(const std::string&)> content_builder,
                        Fn<void(int)> on_selection_changed,
                        Fn<void(int)> on_tab_close,
                        Fn<void()> on_add_tab);

    void set_tabs(const std::vector<TabViewItem>& tabs) { set_tabs_value(tabs); }
    void set_tabs_value(const std::vector<TabViewItem>& tabs);

    void set_add_tab_button_visible(bool visible) {
        if (m_style_config.show_add_button != visible) {
            m_style_config.show_add_button = visible;
            mark_needs_layout();
        }
    }

    void set_selected_index(int idx) { set_selected_index_value(idx); }
    void set_selected_index_value(int idx) {
        int clamped = m_tabs.empty() ? -1 : std::clamp(idx, 0, static_cast<int>(m_tabs.size()) - 1);
        if (m_selected_index != clamped) {
            if (m_style) m_style->on_tab_switched(m_selected_index, clamped, *this);
            m_selected_index = clamped;
            rebuild_active_content();
            mark_needs_layout();
        }
    }

    [[nodiscard]] int selected_index() const noexcept { return m_selected_index; }
    [[nodiscard]] size_t tab_count() const noexcept { return m_tabs.size(); }

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF local_position) override;

    bool hit_test_touch(HitTestResult& result, PointF local_position) override;

    void paint(PaintContext& ctx) override;

    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_style_config.enable_pointer_reveal != enabled) {
            m_style_config.enable_pointer_reveal = enabled;
            if (!ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal)) {
                m_pointer_active = false;
            }
            mark_needs_paint();
        }
    }

    void wrap_on_selection_changed(Fn<void(int)> extra) {
        auto prev = std::move(m_on_selection_changed);
        m_on_selection_changed = [prev = std::move(prev), extra = std::move(extra)](int idx) {
            if (extra) extra(idx);
            if (prev) prev(idx);
        };
    }

private:
    [[nodiscard]] Rect close_rect_for(const Rect& tab_rect) const noexcept {
        return m_style ? m_style->close_button_rect(tab_rect)
                       : Rect::from_xywh(tab_rect.max_x - 26.0f, tab_rect.min_y + (tab_rect.height() - 20.0f) * 0.5f, 20.0f, 20.0f);
    }

    void rebuild_active_content();

    void setup_behavior();

    std::unique_ptr<ITabViewStyle> m_style;
    TabViewStyleConfig m_style_config{};
    TabViewStripLayout m_strip{};
    TapGestureRecognizer m_strip_tap{nullptr};
    bool m_arena_tap_active{false};

    std::vector<TabViewItem> m_tabs;
    int m_selected_index{0};
    Fn<WidgetPtr(const std::string&)> m_content_builder;
    Fn<void(int)> m_on_selection_changed;
    Fn<void(int)> m_on_tab_close;
    Fn<void()> m_on_add_tab;

    int m_hovered_tab{-1};
    int m_hovered_close{-1};
    bool m_add_hovered{false};
    bool m_pointer_active{false};
    PointF m_pointer_pos{0.0f, 0.0f};
    WidgetPtr m_active_content_widget;
    std::shared_ptr<RenderBox> m_active_content_box;
};

struct TabViewProps {
    std::vector<TabViewItem> tabs{};
    int selected_index{0};
    bool is_add_tab_button_visible{true};
    float height{260.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    Fn<WidgetPtr(const std::string&)> content_builder{nullptr};
    Fn<void(int)> on_change{nullptr};
    Fn<void(int)> on_tab_close{nullptr};
    Fn<void()> on_add_tab{nullptr};
    StyleFactory<ITabViewStyle> style_factory{};
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 TabView
class TabView : public FluentMixin<TabView, RenderTabView> {
public:
    TabView() = default;
    TabView(std::initializer_list<TabViewItem> list) {
        m_props.tabs.assign(list.begin(), list.end());
    }
    explicit TabView(std::vector<TabViewItem> list) {
        m_props.tabs = std::move(list);
    }

    KTUI_FLUENT_PROP(TabView, m_props.tabs, tabs, std::vector<TabViewItem>) ///< 标签页子项集合
    KTUI_FLUENT_PROP_NOEXCEPT(TabView, m_props.selected_index, selected_index, int) ///< 当前选中项的索引（从 0 开始）
    KTUI_FLUENT_PROP_NOEXCEPT(TabView, m_props.is_add_tab_button_visible, is_add_tab_button_visible, bool) ///< 是否显示新建标签页（+）按钮
    KTUI_FLUENT_PROP_NOEXCEPT(TabView, m_props.is_add_tab_button_visible, add_tab_button_visible, bool) ///< 是否显示新建标签页（+）按钮
    KTUI_FLUENT_PROP_NOEXCEPT(TabView, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP(TabView, m_props.content_builder, content_builder, Fn<WidgetPtr(const std::string&)>) ///< 按选中索引动态构建页签/内容视图的回调
    KTUI_FLUENT_PROP(TabView, m_props.on_change, on_change, Fn<void(int)>) ///< 值或选中状态发生变化时触发的回调
    KTUI_FLUENT_PROP(TabView, m_props.on_tab_close, on_tab_close, Fn<void(int)>) ///< 点击标签页关闭按钮（×）时触发的回调
    KTUI_FLUENT_PROP(TabView, m_props.on_add_tab, on_add_tab, Fn<void()>) ///< 点击新建标签页（+）按钮时触发的回调

    template <typename ConcreteStyle>
        requires std::is_base_of_v<ITabViewStyle, ConcreteStyle>
    TabView& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ITabViewStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<ITabViewStyle, ConcreteStyle>
    TabView&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<ITabViewStyle, std::decay_t<ConcreteStyle>>
    TabView& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<ITabViewStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<ITabViewStyle, std::decay_t<ConcreteStyle>>
    TabView&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    TabView& tabs(std::initializer_list<TabViewItem> list) & { ///< 设置标签页集合
        m_props.tabs.assign(list.begin(), list.end());
        return *this;
    }
    TabView&& tabs(std::initializer_list<TabViewItem> list) && {
        m_props.tabs.assign(list.begin(), list.end());
        return std::move(*this);
    }

    TabView& pointer_reveal(bool enabled) & noexcept { ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    TabView&& pointer_reveal(bool enabled) && noexcept {
        m_props.enable_pointer_reveal = enabled;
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

    TabViewProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderTabView>& node, Property<int>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_selected_index_value(prop.get());
    std::weak_ptr<RenderTabView> weak = node;
    bg.subscribe(prop, [weak, guard](int idx) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_selected_index_value(idx);
        }
    });
    Property<int>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_selection_changed([p, guard, alive](int idx) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(idx); }
        *guard = false;
    });
}

class TabViewWidget : public Widget {
public:
    explicit TabViewWidget(const TabViewProps& desc) : m_desc(desc) {}
    explicit TabViewWidget(TabViewProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~TabViewWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderTabView>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto tv = std::static_pointer_cast<RenderTabView>(node)) {
            if (m_desc.style_factory && m_applied_style_tag != m_desc.style_tag) {
                tv->set_style(m_desc.style_factory());
                m_applied_style_tag = m_desc.style_tag;
            }
            apply(tv);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderTabView>& tv) const {
        tv->set_properties(
            m_desc.tabs, m_desc.selected_index, m_desc.is_add_tab_button_visible,
            m_desc.height, m_desc.content_builder,
            m_desc.on_change, m_desc.on_tab_close, m_desc.on_add_tab);
        tv->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
    }

    TabViewProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline TabView::operator WidgetPtr() const& {
    return finalize_widget(make_widget<TabViewWidget>(m_props));
}
inline TabView::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<TabViewWidget>(std::move(m_props)));
}

} // namespace ktui
