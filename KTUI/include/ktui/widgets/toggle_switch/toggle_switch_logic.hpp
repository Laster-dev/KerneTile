#pragma once

// From Uiverse.io by Galahhad - https://uiverse.io/Galahhad/modern-quail-75
// MIT License, Copyright (c) Galahhad (Galahad)

#include "toggle_switch_data.hpp"
#include "toggle_switch_style.hpp"
#include <ktui/animation/cubic_bezier.hpp>
#include <ktui/animation/motion.hpp>
#include <ktui/binding/binding.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>

namespace ktui {

// 开关逻辑与渲染盒 (RenderToggleSwitch - Logic Layer)
// 复刻 Galahhad/modern-quail-75 四路弹性动效：
//   1. 轨道颜色过渡 (200ms cubic-bezier(0.27, 0.2, 0.25, 1.51))
//   2. 圆球弹性回弹滑动 (200ms cubic-bezier(0.27, 0.2, 0.25, 1.51))
//   3. 尾随拉伸高光条 ::before (200ms ease-in-out)
//   4. 圆球内 × 与 ✓ 缩放交替切换 (200ms cubic-bezier(0.27, 0.2, 0.25, 1.51))
class RenderToggleSwitch : public RenderBox {
public:
    RenderToggleSwitch() noexcept {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
    }

    ~RenderToggleSwitch() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] bool checked() const noexcept { return m_data.checked; }
    [[nodiscard]] const std::string& label() const noexcept { return m_data.label; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] const ToggleSwitchData& data() const noexcept { return m_data; }
    [[nodiscard]] const ToggleSwitchInteractiveState& state() const noexcept { return m_state; }

    void set_checked(bool checked, bool animate = true);

    void toggle() {
        if (m_state.is_disabled) return;
        set_checked(!m_data.checked, true);
        if (m_data.on_change) {
            m_data.on_change(m_data.checked);
        }
    }

    [[nodiscard]] bool is_focus_disabled() const noexcept override {
        return m_state.is_disabled;
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Switch;
        out.name = !m_data.header.empty() ? m_data.header : m_data.label;
        if (m_state.is_disabled) out.state |= A11yState_Disabled;
        if (m_data.checked) out.state |= A11yState_Checked;
    }

    bool perform_a11y_action(const A11yAction& action) override {
        if (m_state.is_disabled) return false;
        if (action.kind == A11yActionKind::Invoke || action.kind == A11yActionKind::Toggle) {
            toggle();
            return true;
        }
        return false;
    }

    void set_label(std::string label) {
        if (m_data.label != label) {
            m_data.label = std::move(label);
            mark_needs_layout();
        }
    }

    void set_disabled(bool disabled) {
        if (m_state.is_disabled != disabled) {
            m_state.is_disabled = disabled;
            m_data.disabled = disabled;
            is_focusable = !disabled;
            cursor_shape = disabled ? CursorShape::Arrow : CursorShape::PointingHand;
            if (disabled) {
                m_state.is_hovered = false;
                m_state.is_pressed = false;
                is_hovered = false;
            }
            mark_needs_paint();
        }
    }

    void set_header(std::string header) {
        if (m_data.header != header) {
            m_data.header = std::move(header);
            mark_needs_layout();
        }
    }

    void set_on_content(std::string content) {
        if (m_data.on_content != content) {
            m_data.on_content = std::move(content);
            mark_needs_layout();
        }
    }

    void set_off_content(std::string content) {
        if (m_data.off_content != content) {
            m_data.off_content = std::move(content);
            mark_needs_layout();
        }
    }

    void set_track_size(float width, float height);

    void set_font_size(float fs) {
        if (fs > 0.0f && m_data.font_size != fs) {
            m_data.font_size = fs;
            mark_needs_layout();
        }
    }

    void set_gap(float gap) {
        if (m_data.gap != gap) {
            m_data.gap = gap;
            mark_needs_layout();
        }
    }

    void set_on_change(Fn<void(bool)> cb) {
        m_data.on_change = std::move(cb);
    }

    void set_inset_shadow(bool enabled) {
        if (m_data.inset_shadow != enabled) {
            m_data.inset_shadow = enabled;
            mark_needs_paint();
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

private:
    static Color lerp_color(const Color& a, const Color& b, float t) noexcept {
        return Motion::lerp(a, b, std::clamp(t, 0.0f, 1.0f));
    }

    void setup_behavior();

    static constexpr float kDurationSec = 0.20f; // 200ms
    static constexpr CubicBezier kBounceCurve{0.27f, 0.20f, 0.25f, 1.51f};
    static constexpr CubicBezier kEffectCurve{0.42f, 0.00f, 0.58f, 1.00f};

    ToggleSwitchData m_data;
    ToggleSwitchInteractiveState m_state;
    bool m_touch_dragging{false};
    float m_touch_start_x{0.0f};
    HorizontalDragGestureRecognizer m_touch_drag;
    TapGestureRecognizer m_tap;

    bool m_anim_initialized{false};
    float m_from{0.0f};
    float m_to{0.0f};
    float m_bounce_val{0.0f};
    float m_effect_val{0.0f};
    float m_elapsed{kDurationSec};
    std::chrono::steady_clock::time_point m_last_tick_time{};
    std::vector<std::string> m_wrapped_lines;
};

struct ToggleSwitchProps {
    bool checked{false};
    std::string label{""};
    bool disabled{false};
    float track_width{40.0f};
    float track_height{20.0f};
    float font_size{13.0f};
    float gap{8.0f};
    bool inset_shadow{false};

    Fn<void(bool)> on_change{nullptr};

    std::string header{""};
    std::string on_content{""};
    std::string off_content{""};
};

// SwiftUI / Flutter 风格流式链式开关控件 (ToggleSwitch)
class ToggleSwitch : public FluentMixin<ToggleSwitch, RenderToggleSwitch> {
public:
    ToggleSwitch() = default;
    explicit ToggleSwitch(std::string header) { m_props.header = std::move(header); }

    KTUI_FLUENT_PROP_NOEXCEPT(ToggleSwitch, m_props.checked, checked, bool)
    KTUI_FLUENT_PROP(ToggleSwitch, m_props.label, label, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleSwitch, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleSwitch, m_props.track_width, track_width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleSwitch, m_props.track_height, track_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleSwitch, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleSwitch, m_props.gap, gap, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleSwitch, m_props.inset_shadow, inset_shadow, bool)
    KTUI_FLUENT_PROP(ToggleSwitch, m_props.on_change, on_change, Fn<void(bool)>)
    KTUI_FLUENT_PROP(ToggleSwitch, m_props.header, header, std::string)
    KTUI_FLUENT_PROP(ToggleSwitch, m_props.on_content, on_content, std::string)
    KTUI_FLUENT_PROP(ToggleSwitch, m_props.off_content, off_content, std::string)

    ToggleSwitch& track_size(float w, float h) & noexcept {
        m_props.track_width = w;
        m_props.track_height = h;
        return *this;
    }
    ToggleSwitch&& track_size(float w, float h) && noexcept {
        m_props.track_width = w;
        m_props.track_height = h;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ToggleSwitchProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderToggleSwitch>& node, Property<bool>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_checked(prop.get(), false);
    std::weak_ptr<RenderToggleSwitch> weak = node;
    bg.subscribe(prop, [weak, guard](bool v) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_checked(v, true);
        }
    });
    auto prev = node->data().on_change;
    Property<bool>* p = &prop;
    auto alive = prop.alive_token();
    node->set_on_change([prev = std::move(prev), p, guard, alive](bool val) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(val); }
        if (prev) prev(val);
        *guard = false;
    });
}

class ToggleSwitchWidget : public Widget {
public:
    explicit ToggleSwitchWidget(const ToggleSwitchProps& desc) : m_desc(desc) {}
    explicit ToggleSwitchWidget(ToggleSwitchProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ToggleSwitchWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderToggleSwitch>();
        apply_desc_to_node(node, false);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto sw = std::static_pointer_cast<RenderToggleSwitch>(node)) {
            apply_desc_to_node(sw, true);
        }
        apply_bindings(node);
    }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderToggleSwitch>& node, bool animate) {
        if (!has_bindings()) {
            node->set_checked(m_desc.checked, animate);
        }
        node->set_label(m_desc.label);
        node->set_disabled(m_desc.disabled);
        node->set_track_size(m_desc.track_width, m_desc.track_height);
        node->set_font_size(m_desc.font_size);
        node->set_gap(m_desc.gap);
        node->set_inset_shadow(m_desc.inset_shadow);
        node->set_header(m_desc.header);
        node->set_on_content(m_desc.on_content);
        node->set_off_content(m_desc.off_content);
        node->set_on_change(m_desc.on_change);
    }

    ToggleSwitchProps m_desc;
};

inline ToggleSwitch::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ToggleSwitchWidget>(m_props));
}
inline ToggleSwitch::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ToggleSwitchWidget>(std::move(m_props)));
}

} // namespace ktui
