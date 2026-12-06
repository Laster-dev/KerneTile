#pragma once

#include "progress_ring_data.hpp"
#include "progress_ring_style.hpp"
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

// 环形加载圈渲染盒 (RenderProgressRing - Pure Logic Layer)
class RenderProgressRing : public RenderBox, public StyleHost {
public:
    RenderProgressRing() noexcept
        : m_style(StyleRegistry::create<IProgressRingStyle, FluentProgressRingStyle>()) {}

    ~RenderProgressRing() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IProgressRingStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IProgressRingStyle, FluentProgressRingStyle>();
        if (m_style) {
            m_style->on_value_changed(m_data.value, false, *this);
        }
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IProgressRingStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] float value() const noexcept { return m_data.value; }
    [[nodiscard]] bool indeterminate() const noexcept { return m_data.indeterminate; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] const ProgressRingData& data() const noexcept { return m_data; }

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

    void set_ring_size(float sz) {
        if (sz > 0.0f && std::abs(m_data.size - sz) > 0.0001f) {
            m_data.size = sz;
            mark_needs_layout();
        }
    }

    void set_stroke_width(float sw) {
        if (std::abs(m_data.stroke_width - sw) > 0.0001f) {
            m_data.stroke_width = sw;
            mark_needs_paint();
        }
    }

    void set_show_track(bool st) {
        if (m_data.show_track != st) {
            m_data.show_track = st;
            mark_needs_paint();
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
            float d = m_constraints.constrain_width(m_data.size > 0.0f ? m_data.size : 32.0f);
            d = m_constraints.constrain_height(d);
            set_size(Vec2{d, d});
        }
    }

    void paint(PaintContext& ctx) override;

private:
    ProgressRingData m_data;
    ProgressRingInteractiveState m_state;
    std::unique_ptr<IProgressRingStyle> m_style;
};

struct ProgressRingProps {
    float value{0.0f};
    bool indeterminate{true};
    float size{32.0f};
    float stroke_width{-1.0f};
    bool show_track{false};
    bool disabled{false};
    std::function<std::unique_ptr<IProgressRingStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式环形加载圈控件 (ProgressRing)
class ProgressRing : public FluentMixin<ProgressRing, RenderProgressRing> {
public:
    ProgressRing() = default;
    explicit ProgressRing(float value) noexcept {
        m_props.value = value;
        m_props.indeterminate = false;
        m_props.show_track = true;
    }

    ProgressRing& value(float v) & noexcept { ///< 当前进度值（0.0~1.0，设置后自动切换为确定进度模式）
        m_props.value = v;
        m_props.indeterminate = false;
        m_props.show_track = true;
        return *this;
    }
    ProgressRing&& value(float v) && noexcept {
        m_props.value = v;
        m_props.indeterminate = false;
        m_props.show_track = true;
        return std::move(*this);
    }
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.indeterminate, indeterminate, bool) ///< 是否开启不确定加载脉冲/旋转动画
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.size, size, float) ///< 预设尺寸规格或控件宽高
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.stroke_width, stroke_width, float) ///< SVG 路径或环形弧线描边宽度
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.show_track, show_track, bool) ///< 环形进度条是否显示底层背景圆轨
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）

    // 方式 1: 按样式类型直接替换 (例如 ProgressRing().style<MaterialProgressRingStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, IProgressRingStyle>
    ProgressRing& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IProgressRingStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, IProgressRingStyle>
    ProgressRing&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IProgressRingStyle>
    ProgressRing& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<IProgressRingStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IProgressRingStyle>
    ProgressRing&& style(StyleT&& proto) && {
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

    ProgressRingProps m_props;
};

class ProgressRingWidget : public Widget {
public:
    explicit ProgressRingWidget(const ProgressRingProps& desc) : m_desc(desc) {}
    explicit ProgressRingWidget(ProgressRingProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ProgressRingWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderProgressRing>();
        apply_style_to_node(node);
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto pr = std::static_pointer_cast<RenderProgressRing>(node)) {
            apply_style_to_node(pr);
            apply_desc_to_node(pr);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderProgressRing>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    void apply_desc_to_node(const std::shared_ptr<RenderProgressRing>& node) {
        node->set_value(m_desc.value, false);
        node->set_indeterminate(m_desc.indeterminate);
        node->set_ring_size(m_desc.size);
        node->set_stroke_width(m_desc.stroke_width);
        node->set_show_track(m_desc.show_track);
        node->set_disabled(m_desc.disabled);
    }

    ProgressRingProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline ProgressRing::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ProgressRingWidget>(m_props));
}
inline ProgressRing::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ProgressRingWidget>(std::move(m_props)));
}

} // namespace ktui
