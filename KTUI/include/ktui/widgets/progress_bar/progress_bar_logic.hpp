#pragma once

#include "progress_bar_data.hpp"
#include "progress_bar_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>

namespace ktui {

// 线性进度条渲染盒 (RenderProgressBar - Logic Layer)
class RenderProgressBar : public RenderBox {
public:
    RenderProgressBar() noexcept {
        setup_behavior();
    }

    ~RenderProgressBar() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] float value() const noexcept { return m_data.value; }
    [[nodiscard]] bool indeterminate() const noexcept { return m_data.indeterminate; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] const ProgressBarData& data() const noexcept { return m_data; }

    void set_value(float val, bool animate = true);

    void set_indeterminate(bool ind) {
        if (m_data.indeterminate != ind) {
            m_data.indeterminate = ind;
            m_phase = 0.0f;
            m_last_anim_time = std::chrono::steady_clock::now();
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
            if (!disabled) {
                m_last_anim_time = std::chrono::steady_clock::now();
            }
            mark_needs_paint();
        }
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::ProgressBar;
        out.has_range = true;
        out.range_min = 0.0;
        out.range_max = 100.0;
        out.range_value = static_cast<double>(m_data.value * 100.0f);
        if (m_state.is_disabled) out.state |= A11yState_Disabled;
    }

    void perform_layout() override {
        float w = m_constraints.constrain_width(m_data.width > 0.0f ? m_data.width : 180.0f);
        float h = m_constraints.constrain_height(std::max(m_data.track_height, 12.0f));
        set_size(Vec2{w, h});
    }

    void paint(PaintContext& ctx) override;

private:
    void setup_behavior() {
        m_displayed_val = m_data.value;
    }

    void update_animations();

    ProgressBarData m_data;
    ProgressBarInteractiveState m_state;
    float m_displayed_val{0.0f};
    float m_phase{0.0f};
    bool m_inset_shadow{false};
    std::chrono::steady_clock::time_point m_last_anim_time;

public:
    void set_inset_shadow(bool enabled) noexcept {
        if (m_inset_shadow != enabled) {
            m_inset_shadow = enabled;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool inset_shadow_enabled() const noexcept { return m_inset_shadow; }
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
};

// SwiftUI / Flutter 风格流式链式进度条控件 (ProgressBar)
class ProgressBar : public FluentMixin<ProgressBar, RenderProgressBar> {
public:
    ProgressBar() = default;
    explicit ProgressBar(float value) noexcept { m_props.value = value; }

    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.value, value, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.indeterminate, indeterminate, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.state, state, ProgressBarState)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.track_height, track_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.corner_radius, corner_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressBar, m_props.inset_shadow, inset_shadow, bool)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ProgressBarProps m_props;
};

class ProgressBarWidget : public Widget {
public:
    explicit ProgressBarWidget(const ProgressBarProps& desc) : m_desc(desc) {}
    explicit ProgressBarWidget(ProgressBarProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ProgressBarWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderProgressBar>();
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto pb = std::static_pointer_cast<RenderProgressBar>(node)) {
            apply_desc_to_node(pb);
        }
        apply_bindings(node);
    }

private:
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
};

inline ProgressBar::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ProgressBarWidget>(m_props));
}
inline ProgressBar::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ProgressBarWidget>(std::move(m_props)));
}

} // namespace ktui
