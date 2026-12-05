#pragma once

#include "tab_view_data.hpp"
#include "tab_view_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace ktui {

// WinUI 3 TabView 多标签页渲染盒 (对标 Windows Terminal / Edge 标签栏)
// 支持选中标签无缝融合内容区、独立关闭按钮 (×)、新建标签 (+) 与动态内容构建
class RenderTabView : public RenderBox {
public:
    RenderTabView() noexcept {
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
                        m_selected_index = next;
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

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::TabList;
        if (m_selected_index >= 0 && m_selected_index < static_cast<int>(m_tabs.size())) {
            out.name = m_tabs[static_cast<size_t>(m_selected_index)].header();
        }
    }

    ~RenderTabView() override = default;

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
        if (m_show_add_button != visible) {
            m_show_add_button = visible;
            mark_needs_layout();
        }
    }

    void set_selected_index(int idx) { set_selected_index_value(idx); }
    void set_selected_index_value(int idx) {
        int clamped = m_tabs.empty() ? -1 : std::clamp(idx, 0, static_cast<int>(m_tabs.size()) - 1);
        if (m_selected_index != clamped) {
            trigger_tab_switch_anim(m_selected_index, clamped);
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

private:
    static constexpr float kStripH = 38.0f;

    [[nodiscard]] static Rect close_rect_for(const Rect& tab_rect) noexcept {
        return Rect::from_xywh(tab_rect.max_x - 26.0f, tab_rect.min_y + (tab_rect.height() - 20.0f) * 0.5f, 20.0f, 20.0f);
    }

    void compute_tab_rects(float w);

    void rebuild_active_content();

    void setup_behavior();

    TapGestureRecognizer m_strip_tap{nullptr};
    bool m_arena_tap_active{false};

    void trigger_tab_switch_anim(int old_idx, int new_idx) noexcept {
        if (old_idx >= 0 && new_idx >= 0 && old_idx != new_idx) {
            m_content_slide_x = (new_idx > old_idx ? 1.0f : -1.0f) * 18.0f;
            m_last_anim_time = std::chrono::steady_clock::now();
            m_has_anim_time = true;
            mark_needs_paint();
        }
    }

    std::vector<TabViewItem> m_tabs;
    int m_selected_index{0};
    bool m_show_add_button{true};
    float m_height{260.0f};
    Fn<WidgetPtr(const std::string&)> m_content_builder;
    Fn<void(int)> m_on_selection_changed;
    Fn<void(int)> m_on_tab_close;
    Fn<void()> m_on_add_tab;

    std::vector<Rect> m_tab_rects;
    Rect m_add_btn_rect;
    int m_hovered_tab{-1};
    int m_hovered_close{-1};
    bool m_add_hovered{false};
    std::optional<bool> m_enable_pointer_reveal{std::nullopt};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    float m_strip_h{kStripH};
    float m_ind_x{0.0f};
    float m_ind_y{4.0f};
    float m_ind_w{0.0f};
    float m_ind_h{kStripH - 4.0f};
    bool m_ind_init{false};
    float m_content_slide_x{0.0f};
    bool m_has_anim_time{false};
    std::chrono::steady_clock::time_point m_last_anim_time{};
    WidgetPtr m_active_content_widget;
    std::shared_ptr<RenderBox> m_active_content_box;

public:
    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_enable_pointer_reveal != enabled) {
            m_enable_pointer_reveal = enabled;
            if (!ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal)) m_reveal_active = false;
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

    KTUI_FLUENT_PROP(TabView, m_props.tabs, tabs, std::vector<TabViewItem>)
    KTUI_FLUENT_PROP_NOEXCEPT(TabView, m_props.selected_index, selected_index, int)
    KTUI_FLUENT_PROP_NOEXCEPT(TabView, m_props.is_add_tab_button_visible, is_add_tab_button_visible, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(TabView, m_props.is_add_tab_button_visible, add_tab_button_visible, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(TabView, m_props.height, height, float)
    KTUI_FLUENT_PROP(TabView, m_props.content_builder, content_builder, Fn<WidgetPtr(const std::string&)>)
    KTUI_FLUENT_PROP(TabView, m_props.on_change, on_change, Fn<void(int)>)
    KTUI_FLUENT_PROP(TabView, m_props.on_tab_close, on_tab_close, Fn<void(int)>)
    KTUI_FLUENT_PROP(TabView, m_props.on_add_tab, on_add_tab, Fn<void()>)

    TabView& tabs(std::initializer_list<TabViewItem> list) & {
        m_props.tabs.assign(list.begin(), list.end());
        return *this;
    }
    TabView&& tabs(std::initializer_list<TabViewItem> list) && {
        m_props.tabs.assign(list.begin(), list.end());
        return std::move(*this);
    }

    TabView& pointer_reveal(bool enabled) & noexcept {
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
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto tv = std::static_pointer_cast<RenderTabView>(node)) {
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
};

inline TabView::operator WidgetPtr() const& {
    return finalize_widget(make_widget<TabViewWidget>(m_props));
}
inline TabView::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<TabViewWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
