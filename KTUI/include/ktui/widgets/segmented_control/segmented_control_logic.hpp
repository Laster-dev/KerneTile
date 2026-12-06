#pragma once

#include "segmented_control_data.hpp"
#include "segmented_control_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/core/fn.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace ktui {

// ==============================================================================
// RenderSegmentedControl (Logic Layer)
// 职责：只负责分段选中、点击/横拖/键盘切换与无障碍语义
// 胶囊滑块动画、凹槽、光效、折行排版与绘制 100% 委托给 ISegmentedControlStyle！
// ==============================================================================
class RenderSegmentedControl : public RenderBox, public StyleHost {
public:
    RenderSegmentedControl()
        : m_style(StyleRegistry::create<ISegmentedControlStyle, FluentSegmentedControlStyle>()) {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
    }

    ~RenderSegmentedControl() override = default;

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<ISegmentedControlStyle> style, uintptr_t tag = 0) {
        if (!style) {
            style = StyleRegistry::create<ISegmentedControlStyle, FluentSegmentedControlStyle>();
            tag = 0;
        }
        m_style = std::move(style);
        m_style_tag = tag;
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ISegmentedControlStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] uintptr_t style_tag() const noexcept { return m_style_tag; }

    template <typename T>
    [[nodiscard]] static uintptr_t style_type_tag() noexcept {
        static const char s_anchor = 0;
        return reinterpret_cast<uintptr_t>(&s_anchor);
    }

    [[nodiscard]] static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> s_counter{1};
        return (s_counter.fetch_add(1, std::memory_order_relaxed) << 1) | 1u;
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::TabList;
        if (m_state.is_disabled) out.state |= A11yState_Disabled;
        if (m_data.selected_index >= 0 && m_data.selected_index < static_cast<int>(m_data.items.size())) {
            out.value = m_data.items[static_cast<size_t>(m_data.selected_index)].label();
        }
    }

    [[nodiscard]] bool is_focus_disabled() const noexcept override { return m_state.is_disabled; }

    void set_disabled(bool disabled) noexcept {
        if (m_state.is_disabled != disabled) {
            m_state.is_disabled = disabled;
            m_data.disabled = disabled;
            is_focusable = !disabled;
            cursor_shape = disabled ? CursorShape::Arrow : CursorShape::PointingHand;
            if (disabled) {
                m_state.hovered_index = -1;
                m_state.pressed_index = -1;
                dispatch_style_event(SegmentedControlStyleEvent{SegmentedControlStyleEvent::Kind::StateReset});
            }
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::vector<SegmentedItem> items,
                        int selected_index,
                        float width,
                        Fn<void(int)> on_selected_changed) {
        m_data.items = std::move(items);
        m_state.hovered_index = -1;
        m_state.pressed_index = -1;
        const int max_idx = std::max(0, static_cast<int>(m_data.items.size()) - 1);
        m_data.selected_index = std::clamp(selected_index, 0, max_idx);
        m_style_config.width = width;
        m_on_selected = std::move(on_selected_changed);
        mark_needs_layout();
    }

    void set_selected_index(int idx) {
        const int max_idx = std::max(0, static_cast<int>(m_data.items.size()) - 1);
        const int clamped = std::clamp(idx, 0, max_idx);
        if (m_data.selected_index != clamped) {
            m_data.selected_index = clamped;
            dispatch_style_event(SegmentedControlStyleEvent{SegmentedControlStyleEvent::Kind::SelectionChanged});
            mark_needs_paint();
        }
    }

    [[nodiscard]] int selected_index() const noexcept { return m_data.selected_index; }

    void select(int idx) {
        if (m_state.is_disabled || m_data.items.empty()) return;
        const int max_idx = std::max(0, static_cast<int>(m_data.items.size()) - 1);
        const int clamped = std::clamp(idx, 0, max_idx);
        if (m_data.items[static_cast<size_t>(clamped)].disabled()) return;
        if (clamped != m_data.selected_index) {
            m_data.selected_index = clamped;
            dispatch_style_event(SegmentedControlStyleEvent{SegmentedControlStyleEvent::Kind::SelectionChanged});
            mark_needs_paint();
            if (m_on_selected) m_on_selected(m_data.selected_index);
        }
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    [[nodiscard]] float surface_corner_radius() const noexcept override {
        return m_style ? m_style->surface_corner_radius() : 6.0f;
    }

    void set_inset_shadow(bool enabled) noexcept {
        if (m_style_config.inset_shadow != enabled) {
            m_style_config.inset_shadow = enabled;
            mark_needs_paint();
        }
    }

    [[nodiscard]] bool pointer_reveal_enabled() const noexcept {
        return ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal);
    }

    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_style_config.enable_pointer_reveal != enabled) {
            m_style_config.enable_pointer_reveal = enabled;
            if (!pointer_reveal_enabled()) {
                dispatch_style_event(SegmentedControlStyleEvent{SegmentedControlStyleEvent::Kind::StateReset});
            }
            mark_needs_paint();
        }
    }

    void wrap_on_selected(Fn<void(int)> extra) {
        auto prev = std::move(m_on_selected);
        m_on_selected = [prev = std::move(prev), extra = std::move(extra)](int idx) {
            if (extra) extra(idx);
            if (prev) prev(idx);
        };
    }

private:
    [[nodiscard]] int hit_segment(Vec2 local) const noexcept {
        return m_style ? m_style->hit_test_segment(local, size(), m_data) : -1;
    }

    void dispatch_style_event(const SegmentedControlStyleEvent& ev);
    void setup_behavior();

    SegmentedControlData m_data;
    SegmentedControlInteractiveState m_state;
    SegmentedControlStyleConfig m_style_config;
    std::unique_ptr<ISegmentedControlStyle> m_style;
    uintptr_t m_style_tag{0};

    bool m_touch_dragging{false};
    bool m_arena_tap_active{false};
    TapGestureRecognizer m_tap{nullptr};
    HorizontalDragGestureRecognizer m_touch_drag;
    Fn<void(int)> m_on_selected;
};

struct SegmentedControlProps {
    std::vector<SegmentedItem> items;
    int selected_index{0};
    bool disabled{false};
    Fn<void(int)> on_change{nullptr};

    StyleFactory<ISegmentedControlStyle> style_factory{nullptr};
    uintptr_t style_tag{0};

    float width{0.0f};
    bool inset_shadow{false};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
};

class SegmentedControl : public FluentMixin<SegmentedControl, RenderSegmentedControl> {
public:
    SegmentedControl() = default;
    SegmentedControl(std::initializer_list<SegmentedItem> list) {
        m_props.items.assign(list.begin(), list.end());
    }
    explicit SegmentedControl(std::vector<SegmentedItem> list) {
        m_props.items = std::move(list);
    }

    KTUI_FLUENT_PROP(SegmentedControl, m_props.items, items, std::vector<SegmentedItem>) ///< 下拉选项、菜单项或子卡片集合
    KTUI_FLUENT_PROP_NOEXCEPT(SegmentedControl, m_props.selected_index, selected_index, int) ///< 当前选中项的索引（从 0 开始）
    KTUI_FLUENT_PROP_NOEXCEPT(SegmentedControl, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(SegmentedControl, m_props.inset_shadow, inset_shadow, bool) ///< 是否启用凹槽内阴影质感
    KTUI_FLUENT_PROP(SegmentedControl, m_props.on_change, on_change, Fn<void(int)>) ///< 值或选中状态发生变化时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(SegmentedControl, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, ISegmentedControlStyle> && std::default_initializable<ConcreteStyle>
    SegmentedControl& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ISegmentedControlStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = RenderSegmentedControl::style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, ISegmentedControlStyle> && std::default_initializable<ConcreteStyle>
    SegmentedControl&& style() && { style<ConcreteStyle>(); return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, ISegmentedControlStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    SegmentedControl& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        m_props.style_factory = [proto = T(std::forward<ConcreteStyle>(prototype))]() -> std::unique_ptr<ISegmentedControlStyle> {
            return std::make_unique<T>(proto);
        };
        m_props.style_tag = RenderSegmentedControl::next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, ISegmentedControlStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    SegmentedControl&& style(ConcreteStyle&& prototype) && { style(std::forward<ConcreteStyle>(prototype)); return std::move(*this); }

    SegmentedControl& items(std::initializer_list<SegmentedItem> list) & { ///< 设置子项/下拉选项/菜单项列表
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    SegmentedControl&& items(std::initializer_list<SegmentedItem> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    SegmentedControl& pointer_reveal(bool enabled) & noexcept { ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    SegmentedControl&& pointer_reveal(bool enabled) && noexcept {
        m_props.enable_pointer_reveal = enabled;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    SegmentedControlProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderSegmentedControl>& node, Property<int>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_selected_index(prop.get());
    std::weak_ptr<RenderSegmentedControl> weak = node;
    bg.subscribe(prop, [weak, guard](int idx) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_selected_index(idx);
        }
    });
    Property<int>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_selected([p, guard, alive](int idx) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(idx); }
        *guard = false;
    });
}

class SegmentedControlWidget : public Widget {
public:
    explicit SegmentedControlWidget(const SegmentedControlProps& desc) : m_desc(desc) {}
    explicit SegmentedControlWidget(SegmentedControlProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~SegmentedControlWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSegmentedControl>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderSegmentedControl>(node)) {
            if (m_desc.style_factory && n->style_tag() != m_desc.style_tag) {
                n->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
            apply(n);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderSegmentedControl>& node) {
        const int sel = has_bindings() ? node->selected_index() : m_desc.selected_index;
        node->set_properties(m_desc.items, sel, m_desc.width, m_desc.on_change);
        node->set_inset_shadow(m_desc.inset_shadow);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        node->set_disabled(m_desc.disabled);
    }

    SegmentedControlProps m_desc;
};

inline SegmentedControl::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SegmentedControlWidget>(m_props));
}
inline SegmentedControl::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SegmentedControlWidget>(std::move(m_props)));
}

} // namespace ktui
