#pragma once

#include "slider_data.hpp"
#include "slider_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>

namespace ktui {

// 滑块逻辑与渲染盒 (RenderSlider - Logic Layer)
class RenderSlider : public RenderBox {
public:
    RenderSlider() noexcept {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
    }

    ~RenderSlider() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] float value() const noexcept { return m_data.value; }
    [[nodiscard]] float min_value() const noexcept { return m_data.min_value; }
    [[nodiscard]] float max_value() const noexcept { return m_data.max_value; }
    [[nodiscard]] float step() const noexcept { return m_data.step; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] SliderOrientation orientation() const noexcept { return m_data.orientation; }
    [[nodiscard]] bool range_mode() const noexcept { return m_data.range_mode; }
    [[nodiscard]] float range_start() const noexcept { return m_data.range_start; }
    [[nodiscard]] float range_end() const noexcept { return m_data.range_end; }
    [[nodiscard]] const SliderData& data() const noexcept { return m_data; }
    [[nodiscard]] const SliderInteractiveState& state() const noexcept { return m_state; }

    [[nodiscard]] float normalized_value() const noexcept {
        return normalize_val(m_data.value);
    }

    void set_value(float val, bool notify = true);

    void set_range_values(float start_val, float end_val, bool notify = true);

    void set_range(float min_val, float max_val, float step_val = 0.0f) {
        m_data.min_value = min_val;
        m_data.max_value = std::max(min_val, max_val);
        m_data.step = std::max(0.0f, step_val);
        set_value(m_data.value, false);
        set_range_values(m_data.range_start, m_data.range_end, false);
        mark_needs_paint();
    }

    [[nodiscard]] bool is_focus_disabled() const noexcept override {
        return m_state.is_disabled;
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Slider;
        out.has_range = true;
        out.range_min = m_data.min_value;
        out.range_max = m_data.max_value;
        out.range_value = m_data.range_mode
            ? ((m_active_thumb == 0) ? m_data.range_start : m_data.range_end)
            : m_data.value;
        out.range_step = m_data.step > 0.0f ? m_data.step : (m_data.max_value - m_data.min_value) * 0.05;
        if (m_state.is_disabled) out.state |= A11yState_Disabled;
    }

    bool perform_a11y_action(const A11yAction& action) override;

    void set_extended_props(SliderOrientation orientation,
                            float height,
                            float tick_frequency,
                            bool show_ticks,
                            bool range_mode,
                            float range_start,
                            float range_end,
                            Fn<void(float, float)> on_range_changed);

    void set_track_size(float track_h, float thumb_r, float width);

    void set_disabled(bool disabled) {
        if (m_state.is_disabled != disabled) {
            m_state.is_disabled = disabled;
            m_data.disabled = disabled;
            is_focusable = !disabled;
            cursor_shape = disabled ? CursorShape::Arrow : CursorShape::PointingHand;
            if (disabled) {
                m_state.is_hovered = false;
                m_state.is_pressed = false;
                m_state.is_dragging = false;
                is_hovered = false;
                m_hovered_thumb = -1;
            }
            mark_needs_paint();
        }
    }

    void set_on_change(Fn<void(float)> cb) { m_data.on_change = std::move(cb); }
    void set_on_change_end(Fn<void(float)> cb) { m_data.on_change_end = std::move(cb); }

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
    [[nodiscard]] float normalize_val(float v) const noexcept {
        float span = m_data.max_value - m_data.min_value;
        if (span <= 0.0001f) return 0.0f;
        return std::clamp((v - m_data.min_value) / span, 0.0f, 1.0f);
    }

    [[nodiscard]] float quantize_val(float val) const noexcept {
        float clamped = std::clamp(val, m_data.min_value, m_data.max_value);
        if (m_data.step > 0.0f) {
            float steps = std::round((clamped - m_data.min_value) / m_data.step);
            clamped = std::clamp(m_data.min_value + steps * m_data.step, m_data.min_value, m_data.max_value);
        }
        return clamped;
    }

    [[nodiscard]] float pos_to_norm(Vec2 local_pos) const noexcept {
        float thumb_r = m_data.thumb_radius > 0.0f ? m_data.thumb_radius : 10.0f;
        if (m_data.orientation == SliderOrientation::Vertical) {
            float track_h = std::max(1.0f, size().y - thumb_r * 2.0f);
            return std::clamp(1.0f - (local_pos.y - thumb_r) / track_h, 0.0f, 1.0f);
        }
        float track_w = std::max(1.0f, size().x - thumb_r * 2.0f);
        return std::clamp((local_pos.x - thumb_r) / track_w, 0.0f, 1.0f);
    }

    int pick_closest_thumb(float norm) const noexcept {
        float ns = normalize_val(m_data.range_start);
        float ne = normalize_val(m_data.range_end);
        float ds = std::abs(norm - ns);
        float de = std::abs(norm - ne);
        if (std::abs(ds - de) < 0.001f) return (norm >= ne) ? 1 : 0;
        return (ds < de) ? 0 : 1;
    }

    void setup_behavior();

    void update_value_from_pos(Vec2 local_pos);

    void update_animations();

    SliderData m_data;
    SliderInteractiveState m_state;
    bool m_inset_shadow{false};

public:
    void set_inset_shadow(bool enabled) noexcept {
        if (m_inset_shadow != enabled) {
            m_inset_shadow = enabled;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool inset_shadow_enabled() const noexcept { return m_inset_shadow; }

private:
    float m_drag_norm{0.0f};
    int m_active_thumb{0};
    int m_hovered_thumb{-1};
    float m_hover_progress{0.0f};
    float m_press_progress{0.0f};
    std::chrono::steady_clock::time_point m_last_anim_time;
    HorizontalDragGestureRecognizer m_h_drag{nullptr};
    VerticalDragGestureRecognizer m_v_drag{nullptr};
    TapGestureRecognizer m_tap{nullptr};
};

struct SliderProps {
    float value{0.0f};
    float min_value{0.0f};
    float max_value{100.0f};
    float step{0.0f};
    float track_height{4.0f};
    float thumb_radius{10.0f};
    float width{180.0f};
    bool disabled{false};

    Fn<void(float)> on_change{nullptr};
    Fn<void(float)> on_change_end{nullptr};

    SliderOrientation orientation{SliderOrientation::Horizontal};
    float height{32.0f};
    float tick_frequency{0.0f};
    bool show_ticks{false};
    bool range_mode{false};
    float range_start{20.0f};
    float range_end{80.0f};
    bool inset_shadow{false};
    Fn<void(float, float)> on_range_changed{nullptr};
};

// SwiftUI / Flutter 风格流式链式滑块控件 (Slider)
class Slider : public FluentMixin<Slider, RenderSlider> {
public:
    Slider() = default;
    explicit Slider(float value) noexcept { m_props.value = value; }

    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.value, value, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.min_value, min_value, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.max_value, max_value, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.step, step, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.track_height, track_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.thumb_radius, thumb_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP(Slider, m_props.on_change, on_change, Fn<void(float)>)
    KTUI_FLUENT_PROP(Slider, m_props.on_change_end, on_change_end, Fn<void(float)>)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.orientation, orientation, SliderOrientation)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.height, height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.tick_frequency, tick_frequency, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.show_ticks, show_ticks, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.range_mode, range_mode, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.range_start, range_start, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.range_end, range_end, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Slider, m_props.inset_shadow, inset_shadow, bool)
    KTUI_FLUENT_PROP(Slider, m_props.on_range_changed, on_range_changed, Fn<void(float, float)>)

    Slider& range(float min_val, float max_val) & noexcept {
        m_props.min_value = min_val;
        m_props.max_value = max_val;
        return *this;
    }
    Slider&& range(float min_val, float max_val) && noexcept {
        m_props.min_value = min_val;
        m_props.max_value = max_val;
        return std::move(*this);
    }

    Slider& range_values(float start_val, float end_val) & noexcept {
        m_props.range_mode = true;
        m_props.range_start = start_val;
        m_props.range_end = end_val;
        return *this;
    }
    Slider&& range_values(float start_val, float end_val) && noexcept {
        m_props.range_mode = true;
        m_props.range_start = start_val;
        m_props.range_end = end_val;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    SliderProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderSlider>& node, Property<float>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_value(prop.get(), false);
    std::weak_ptr<RenderSlider> weak = node;
    bg.subscribe(prop, [weak, guard](float v) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_value(v, false);
        }
    });
    auto prev = node->data().on_change;
    Property<float>* p = &prop;
    auto alive = prop.alive_token();
    node->set_on_change([prev = std::move(prev), p, guard, alive](float val) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(val); }
        if (prev) prev(val);
        *guard = false;
    });
}

class SliderWidget : public Widget {
public:
    explicit SliderWidget(const SliderProps& desc) : m_desc(desc) {}
    explicit SliderWidget(SliderProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~SliderWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSlider>();
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto sl = std::static_pointer_cast<RenderSlider>(node)) {
            apply_desc_to_node(sl);
        }
        apply_bindings(node);
    }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderSlider>& node) {
        node->set_range(m_desc.min_value, m_desc.max_value, m_desc.step);
        if (!has_bindings()) {
            node->set_value(m_desc.value, false);
        }
        node->set_disabled(m_desc.disabled);
        node->set_track_size(m_desc.track_height, m_desc.thumb_radius, m_desc.width);
        node->set_on_change(m_desc.on_change);
        node->set_on_change_end(m_desc.on_change_end);
        node->set_extended_props(m_desc.orientation, m_desc.height, m_desc.tick_frequency,
                                 m_desc.show_ticks, m_desc.range_mode, m_desc.range_start,
                                 m_desc.range_end, m_desc.on_range_changed);
        node->set_inset_shadow(m_desc.inset_shadow);
    }

    SliderProps m_desc;
};

inline Slider::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SliderWidget>(m_props));
}
inline Slider::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SliderWidget>(std::move(m_props)));
}

} // namespace ktui
