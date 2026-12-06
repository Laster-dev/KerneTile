#pragma once

#include "progress_bar_data.hpp"
#include "progress_bar_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// 线性进度条渲染盒 (RenderProgressBar - Pure Logic Layer)
class RenderProgressBar : public RenderBox, public StyleHost {
public:
    RenderProgressBar() noexcept
        : m_style(StyleRegistry::create<IProgressBarStyle, FluentProgressBarStyle>()) {}

    ~RenderProgressBar() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IProgressBarStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IProgressBarStyle, FluentProgressBarStyle>();
        if (m_style) {
            m_style->on_value_changed(m_data.value, false, *this);
        }
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IProgressBarStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] float value() const noexcept { return m_data.value; }
    [[nodiscard]] bool indeterminate() const noexcept { return m_data.indeterminate; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] const ProgressBarData& data() const noexcept { return m_data; }

    void set_value(float val, bool animate = true);

    void set_indeterminate(bool ind) {
        if (m_data.indeterminate != ind) {
            m_data.indeterminate = ind;
            if (m_style) {
                m_style->on_indeterminate_changed(ind, *this);
            }
            mark_needs_paint();
        }
    }

    void set_state(ProgressBarState s) {
        if (m_data.state != s) {
            m_data.state = s;
            mark_needs_paint();
        }
    }

    void set_corner_radius(float r) {
        if (std::abs(m_data.corner_radius - r) > 0.001f) {
            m_data.corner_radius = r;
            mark_needs_paint();
        }
    }

    void set_track_height(float h) {
        if (h > 0.0f && std::abs(m_data.track_height - h) > 0.001f) {
            m_data.track_height = h;
            mark_needs_layout();
        }
    }

    void set_bar_width(float w) {
        if (w > 0.0f && std::abs(m_data.width - w) > 0.001f) {
            m_data.width = w;
            mark_needs_layout();
        }
    }

    void set_disabled(bool disabled) {
        if (m_state.is_disabled != disabled) {
            m_state.is_disabled = disabled;
            m_data.disabled = disabled;
            if (m_style) {
                m_style->on_disabled_changed(disabled, *this);
            }
            mark_needs_paint();
        }
    }

    void set_inset_shadow(bool enabled) noexcept {
        if (m_data.inset_shadow != enabled) {
            m_data.inset_shadow = enabled;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool inset_shadow_enabled() const noexcept { return m_data.inset_shadow; }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::ProgressBar;
        if (!m_data.indeterminate) {
            out.has_range = true;
            out.range_min = 0.0;
            out.range_max = 100.0;
            out.range_value = static_cast<double>(m_data.value * 100.0f);
        }
        if (m_state.is_disabled) out.state |= A11yState_Disabled;
    }

    void perform_layout() override {
        const Theme& theme = ThemeContext::current();
        if (m_style) {
            set_size(m_style->measure(m_data, m_state, m_constraints, theme));
        } else {
            float w = m_constraints.constrain_width(m_data.width > 0.0f ? m_data.width : 180.0f);
            float h = m_constraints.constrain_height(std::max(m_data.track_height, 12.0f));
            set_size(Vec2{w, h});
        }
    }

    void paint(PaintContext& ctx) override;

private:
    ProgressBarData m_data;
    ProgressBarInteractiveState m_state;
    std::unique_ptr<IProgressBarStyle> m_style;
};

struct ProgressBarProps {
    float value{0.0f};
    bool indeterminate{false};
    ProgressBarState state{ProgressBarState::Normal};
    float track_height{3.0f};
    float width{180.0f};
    float corner_radius{-1.0f};
    bool disabled{false};
    bool inset_shadow{false};
    std::function<std::unique_ptr<IProgressBarStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式进度条控件 (ProgressBar)
class ProgressBar : public FluentMixin<ProgressBar, RenderProgressBar> {
public:
    ProgressBar() = default;
    explicit ProgressBar(float value) noexcept { m_props.value = value; }

    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.value, value, float) ///< 当前数值或单选项对应的整数值
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.indeterminate, indeterminate, bool) ///< 是否开启不确定加载脉冲/旋转动画
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.state, state, ProgressBarState) ///< 当前状态枚举（如三态复选框或进度条状态）
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.track_height, track_height, float) ///< 滑动条或进度条轨道高度
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.corner_radius, corner_radius, float) ///< 统一圆角半径（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.inset_shadow, inset_shadow, bool) ///< 是否启用凹槽内阴影质感

    // 方式 1: 按样式类型直接替换 (例如 ProgressBar(0.5f).style<MaterialProgressBarStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, IProgressBarStyle>
    ProgressBar& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IProgressBarStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, IProgressBarStyle>
    ProgressBar&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IProgressBarStyle>
    ProgressBar& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<IProgressBarStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IProgressBarStyle>
    ProgressBar&& style(StyleT&& proto) && {
        return std::move(style(std::forward<StyleT>(proto)));
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template<typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char s_anchor = 0;
        return reinterpret_cast<uintptr_t>(&s_anchor);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> s_counter{1};
        return (s_counter.fetch_add(1, std::memory_order_relaxed) << 1) | 1u;
    }

    ProgressBarProps m_props;
};

class ProgressBarWidget : public Widget {
public:
    explicit ProgressBarWidget(const ProgressBarProps& desc) : m_desc(desc) {}
    explicit ProgressBarWidget(ProgressBarProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ProgressBarWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderProgressBar>();
        apply_style_to_node(node);
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto pb = std::static_pointer_cast<RenderProgressBar>(node)) {
            apply_style_to_node(pb);
            apply_desc_to_node(pb);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderProgressBar>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    void apply_desc_to_node(const std::shared_ptr<RenderProgressBar>& node) {
        node->set_value(m_desc.value, false);
        node->set_inset_shadow(m_desc.inset_shadow);
        node->set_indeterminate(m_desc.indeterminate);
        node->set_state(m_desc.state);
        node->set_track_height(m_desc.track_height);
        node->set_bar_width(m_desc.width);
        node->set_corner_radius(m_desc.corner_radius);
        node->set_disabled(m_desc.disabled);
    }

    ProgressBarProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline ProgressBar::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ProgressBarWidget>(m_props));
}
inline ProgressBar::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ProgressBarWidget>(std::move(m_props)));
}

} // namespace ktui
