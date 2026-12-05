#pragma once

// Classic WinUI 3 RadioButton + RadioGroup
// Plus sharpened RadioCard + RadioCardGroup (单选卡片 / 单选卡片组)

#include "radio_data.hpp"
#include "radio_style.hpp"
#include <ktui/animation/cubic_bezier.hpp>
#include <ktui/binding/binding.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/widgets/widget.hpp>
#include <ktui/widgets/hstack/hstack_logic.hpp>
#include <ktui/widgets/vstack/vstack_logic.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

// =============================================================================
// 1. 经典 WinUI 3 单选按钮 (RenderRadioButton / RadioButton / RadioGroup)
// =============================================================================
class RenderRadioButton : public RenderBox {
public:
    RenderRadioButton() noexcept {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
    }

    ~RenderRadioButton() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] bool checked() const noexcept { return m_data.checked; }
    [[nodiscard]] int value() const noexcept { return m_data.value; }
    [[nodiscard]] const std::string& label() const noexcept { return m_data.label; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] const RadioButtonData& data() const noexcept { return m_data; }

    void set_checked(bool checked, bool animate = true);

    void set_value(int val) noexcept { m_data.value = val; }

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
            cursor_shape = disabled ? CursorShape::Forbidden : CursorShape::PointingHand;
            if (disabled) {
                m_state.is_hovered = false;
                m_state.is_pressed = false;
                is_hovered = false;
            }
            mark_needs_paint();
        }
    }

    void set_font_size(float fs) {
        if (fs > 0.0f && m_data.font_size != fs) {
            m_data.font_size = fs;
            mark_needs_layout();
        }
    }

    void set_on_select(Fn<void(int)> cb) { m_data.on_select = std::move(cb); }

    void select() {
        if (m_state.is_disabled) return;
        if (!m_data.checked) {
            set_checked(true, true);
        }
        if (m_data.on_select) {
            m_data.on_select(m_data.value);
        }
    }

    void perform_layout() override;

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    void paint(PaintContext& ctx) override;

private:
    void setup_behavior();

    void update_animations();

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};
    RadioButtonData m_data;
    RadioButtonInteractiveState m_state;
    bool m_initialized{false};
    float m_hover_progress{0.0f};
    float m_press_progress{0.0f};
    float m_check_progress{0.0f};
    std::chrono::steady_clock::time_point m_last_anim_time{};
    std::vector<std::string> m_wrapped_lines;
};

struct RadioButtonProps {
    int selected_value{0};
    int value{0};
    std::string label{""};
    bool disabled{false};
    float font_size{13.0f};
    Fn<void(int)> on_change{nullptr};
};

// SwiftUI / Flutter 风格流式链式经典 WinUI 3 单选按钮 (RadioButton)
class RadioButton : public FluentMixin<RadioButton, RenderRadioButton> {
public:
    RadioButton() = default;
    explicit RadioButton(std::string label) { m_props.label = std::move(label); }

    KTUI_FLUENT_PROP_NOEXCEPT(RadioButton, m_props.selected_value, selected_value, int)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioButton, m_props.value, value, int)
    KTUI_FLUENT_PROP(RadioButton, m_props.label, label, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioButton, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioButton, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP(RadioButton, m_props.on_change, on_change, Fn<void(int)>)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    RadioButtonProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderRadioButton>& node, Property<int>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_checked(prop.get() == node->value(), false);
    std::weak_ptr<RenderRadioButton> weak = node;
    bg.subscribe(prop, [weak, guard](int cur) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_checked(cur == n->value(), true);
        }
    });
    auto prev = node->data().on_select;
    Property<int>* p = &prop;
    auto alive = prop.alive_token();
    node->set_on_select([prev = std::move(prev), p, guard, alive](int val) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(val); }
        if (prev) prev(val);
        *guard = false;
    });
}

class RadioButtonWidget : public Widget {
public:
    explicit RadioButtonWidget(const RadioButtonProps& desc) : m_desc(desc) {}
    explicit RadioButtonWidget(RadioButtonProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~RadioButtonWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderRadioButton>();
        apply_desc_to_node(node, false);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto rb = std::static_pointer_cast<RenderRadioButton>(node)) {
            apply_desc_to_node(rb, true);
        }
        apply_bindings(node);
    }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderRadioButton>& node, bool animate) {
        node->set_value(m_desc.value);
        if (!has_bindings()) {
            node->set_checked(m_desc.selected_value == m_desc.value, animate);
        }
        node->set_label(m_desc.label);
        node->set_disabled(m_desc.disabled);
        node->set_font_size(m_desc.font_size);
        node->set_on_select(m_desc.on_change);
    }

    RadioButtonProps m_desc;
};

inline RadioButton::operator WidgetPtr() const& {
    return finalize_widget(make_widget<RadioButtonWidget>(m_props));
}
inline RadioButton::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<RadioButtonWidget>(std::move(m_props)));
}

// SwiftUI / Flutter 风格流式链式单选按钮组 (RadioGroup)
class RadioGroup {
public:
    RadioGroup() = default;
    RadioGroup(std::initializer_list<RadioOption> opts) : m_options(opts) {}
    explicit RadioGroup(std::vector<RadioOption> opts) : m_options(std::move(opts)) {}

    KTUI_FLUENT_PROP_NOEXCEPT(RadioGroup, m_selected_value, selected_value, int)
    KTUI_FLUENT_PROP(RadioGroup, m_options, options, std::vector<RadioOption>)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioGroup, m_horizontal, horizontal, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioGroup, m_spacing, spacing, float)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioGroup, m_font_size, font_size, float)
    KTUI_FLUENT_PROP(RadioGroup, m_on_change, on_change, Fn<void(int)>)

    RadioGroup& options(std::initializer_list<RadioOption> opts) & {
        m_options.assign(opts.begin(), opts.end());
        return *this;
    }
    RadioGroup&& options(std::initializer_list<RadioOption> opts) && {
        m_options.assign(opts.begin(), opts.end());
        return std::move(*this);
    }

    RadioGroup& bind_two_way(Property<int>& prop) & noexcept {
        m_raw_prop = &prop;
        m_shared_prop.reset();
        return *this;
    }
    RadioGroup&& bind_two_way(Property<int>& prop) && noexcept {
        m_raw_prop = &prop;
        m_shared_prop.reset();
        return std::move(*this);
    }

    RadioGroup& bind_two_way(std::shared_ptr<Property<int>> prop) & noexcept {
        m_shared_prop = std::move(prop);
        m_raw_prop = nullptr;
        return *this;
    }
    RadioGroup&& bind_two_way(std::shared_ptr<Property<int>> prop) && noexcept {
        m_shared_prop = std::move(prop);
        m_raw_prop = nullptr;
        return std::move(*this);
    }

    RadioGroup& bind_two_way(const State<int>& state) & noexcept {
        return bind_two_way(state.shared());
    }
    RadioGroup&& bind_two_way(const State<int>& state) && noexcept {
        return std::move(*this).bind_two_way(state.shared());
    }

    operator WidgetPtr() const {
        std::vector<WidgetPtr> items;
        items.reserve(m_options.size());
        int cur_val = m_shared_prop ? m_shared_prop->get() : (m_raw_prop ? m_raw_prop->get() : m_selected_value);
        for (const auto& opt : m_options) {
            auto rb = RadioButton(opt.label())
                .selected_value(cur_val)
                .value(opt.value())
                .disabled(opt.disabled())
                .font_size(m_font_size)
                .on_change(m_on_change);
            if (m_shared_prop) {
                rb.bind_two_way(m_shared_prop);
            } else if (m_raw_prop) {
                rb.bind_two_way(*m_raw_prop);
            }
            items.push_back(std::move(rb));
        }
        if (m_horizontal) {
            return HStack(std::move(items))
                .align(AlignItems::Center)
                .spacing(m_spacing > 0.0f ? m_spacing : 16.0f);
        }
        return VStack(std::move(items))
            .align(AlignItems::FlexStart)
            .spacing(m_spacing);
    }

private:
    int m_selected_value{0};
    std::vector<RadioOption> m_options{};
    bool m_horizontal{false};
    float m_spacing{6.0f};
    float m_font_size{13.0f};
    Fn<void(int)> m_on_change{nullptr};
    Property<int>* m_raw_prop{nullptr};
    std::shared_ptr<Property<int>> m_shared_prop{};
};

// =============================================================================
// 2. 单选卡片 (RenderRadioCard / RadioCard / RadioCardGroup) — 像素锐化版
// =============================================================================
class RenderRadioCard : public RenderBox {
public:
    RenderRadioCard() noexcept {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
    }

    ~RenderRadioCard() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] bool checked() const noexcept { return m_data.checked; }
    [[nodiscard]] int value() const noexcept { return m_data.value; }
    [[nodiscard]] const std::string& label() const noexcept { return m_data.label; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] const RadioCardData& data() const noexcept { return m_data; }

    void set_checked(bool checked, bool animate = true);

    void set_value(int val) noexcept { m_data.value = val; }

    void set_label(std::string label) {
        if (m_data.label != label) {
            m_data.label = std::move(label);
            mark_needs_layout();
        }
    }

    void set_icon_text(std::string icon) {
        if (m_data.icon_text != icon) {
            m_data.icon_text = std::move(icon);
            mark_needs_paint();
        }
    }

    void set_icon_painter(Fn<void(PaintContext&, Rect, Color)> painter) {
        m_data.icon_painter = std::move(painter);
        mark_needs_paint();
    }

    void set_disabled(bool disabled);

    void set_tile_size(float w, float h) {
        bool changed = false;
        if (w > 0.0f && m_data.tile_width != w) { m_data.tile_width = w; changed = true; }
        if (h > 0.0f && m_data.tile_height != h) { m_data.tile_height = h; changed = true; }
        if (changed) mark_needs_layout();
    }

    void set_corner_radius(float r) {
        if (r > 0.0f && m_data.corner_radius != r) {
            m_data.corner_radius = r;
            mark_needs_paint();
        }
    }

    void set_font_size(float fs) {
        if (fs > 0.0f && m_data.font_size != fs) {
            m_data.font_size = fs;
            mark_needs_layout();
        }
    }

    void set_on_select(Fn<void(int)> cb) { m_data.on_select = std::move(cb); }

    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_enable_pointer_reveal != enabled) {
            m_enable_pointer_reveal = enabled;
            if (!ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal)) m_reveal_active = false;
            mark_needs_paint();
        }
    }

    void select() {
        if (m_state.is_disabled) return;
        if (!m_data.checked) set_checked(true, true);
        if (m_data.on_select) m_data.on_select(m_data.value);
    }

    void perform_layout() override {
        const Theme& theme = ThemeContext::current();
        auto style = RadioStyleResolver::resolve(m_data, m_state, theme);
        m_size = m_constraints.constrain(Vec2{std::round(style.tile_width), std::round(style.tile_height)});
    }

    void paint(PaintContext& ctx) override;

private:
    static Color lerp_color(const Color& a, const Color& b, float t) noexcept {
        float c = std::clamp(t, 0.0f, 1.0f);
        return Color{
            a.r + (b.r - a.r) * c,
            a.g + (b.g - a.g) * c,
            a.b + (b.b - a.b) * c,
            a.a + (b.a - a.a) * c
        };
    }

    static bool step_track(float from, float to, float& val, float& elapsed, float dur, float dt) noexcept;

    void sync_targets_immediate() noexcept;

    void update_anim_targets() {
        const float b_target = (!m_state.is_disabled && (m_data.checked || m_state.is_hovered)) ? 1.0f : 0.0f;
        const float c_target = m_data.checked ? 1.0f : 0.0f;

        if (m_border_to != b_target) { m_border_from = m_border_val; m_border_to = b_target; m_border_elapsed = 0.0f; }
        if (m_dot_to != b_target)    { m_dot_from = m_dot_val;       m_dot_to = b_target;    m_dot_elapsed = 0.0f; }
        if (m_checked_to != c_target){ m_checked_from = m_checked_val; m_checked_to = c_target; m_checked_elapsed = 0.0f; }
        m_last_tick_time = std::chrono::steady_clock::now();
    }

    void setup_behavior();

    static constexpr float kBorderDurSec = 0.15f;
    static constexpr float kDotDurSec = 0.22f;
    static constexpr float kLabelDurSec = 0.28f;
    static constexpr CubicBezier kEaseCurve{0.25f, 0.10f, 0.25f, 1.00f};

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};
    RadioCardData m_data;
    RadioButtonInteractiveState m_state;

    bool m_initialized{false};
    std::optional<bool> m_enable_pointer_reveal{std::nullopt};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    float m_border_from{0.0f}, m_border_to{0.0f}, m_border_val{0.0f}, m_border_elapsed{kBorderDurSec};
    float m_dot_from{0.0f}, m_dot_to{0.0f}, m_dot_val{0.0f}, m_dot_elapsed{kDotDurSec};
    float m_checked_from{0.0f}, m_checked_to{0.0f}, m_checked_val{0.0f}, m_checked_elapsed{kLabelDurSec};
    std::chrono::steady_clock::time_point m_last_tick_time{};
};

struct RadioCardProps {
    int selected_value{0};
    int value{0};
    std::string label{""};
    std::string icon_text{""};
    Fn<void(PaintContext&, Rect, Color)> icon_painter{nullptr};
    bool disabled{false};
    float tile_width{84.0f};
    float tile_height{68.0f};
    float corner_radius{8.0f};
    float font_size{13.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    Fn<void(int)> on_change{nullptr};
};

// SwiftUI / Flutter 风格流式链式单个单选卡片 (RadioCard)
class RadioCard : public FluentMixin<RadioCard, RenderRadioCard> {
public:
    RadioCard() = default;
    explicit RadioCard(std::string label) { m_props.label = std::move(label); }

    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.selected_value, selected_value, int)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.value, value, int)
    KTUI_FLUENT_PROP(RadioCard, m_props.label, label, std::string)
    KTUI_FLUENT_PROP(RadioCard, m_props.icon_text, icon_text, std::string)
    KTUI_FLUENT_PROP(RadioCard, m_props.icon_painter, icon_painter, Fn<void(PaintContext&, Rect, Color)>)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.tile_width, tile_width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.tile_height, tile_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.corner_radius, corner_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP(RadioCard, m_props.on_change, on_change, Fn<void(int)>)

    RadioCard& tile_size(float w, float h) & noexcept {
        m_props.tile_width = w;
        m_props.tile_height = h;
        return *this;
    }
    RadioCard&& tile_size(float w, float h) && noexcept {
        m_props.tile_width = w;
        m_props.tile_height = h;
        return std::move(*this);
    }

    RadioCard& pointer_reveal(bool enabled) & noexcept {
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    RadioCard&& pointer_reveal(bool enabled) && noexcept {
        m_props.enable_pointer_reveal = enabled;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    RadioCardProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderRadioCard>& node, Property<int>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_checked(prop.get() == node->value(), false);
    std::weak_ptr<RenderRadioCard> weak = node;
    bg.subscribe(prop, [weak, guard](int cur) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_checked(cur == n->value(), true);
        }
    });
    auto prev = node->data().on_select;
    Property<int>* p = &prop;
    auto alive = prop.alive_token();
    node->set_on_select([prev = std::move(prev), p, guard, alive](int val) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(val); }
        if (prev) prev(val);
        *guard = false;
    });
}

class RadioCardWidget : public Widget {
public:
    explicit RadioCardWidget(const RadioCardProps& desc) : m_desc(desc) {}
    explicit RadioCardWidget(RadioCardProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~RadioCardWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderRadioCard>();
        apply_desc_to_node(node, false);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto rc = std::static_pointer_cast<RenderRadioCard>(node)) {
            apply_desc_to_node(rc, true);
        }
        apply_bindings(node);
    }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderRadioCard>& node, bool animate) {
        node->set_value(m_desc.value);
        if (!has_bindings()) {
            node->set_checked(m_desc.selected_value == m_desc.value, animate);
        }
        node->set_label(m_desc.label);
        node->set_icon_text(m_desc.icon_text);
        node->set_icon_painter(m_desc.icon_painter);
        node->set_disabled(m_desc.disabled);
        node->set_tile_size(m_desc.tile_width, m_desc.tile_height);
        node->set_corner_radius(m_desc.corner_radius);
        node->set_font_size(m_desc.font_size);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        node->set_on_select(m_desc.on_change);
    }

    RadioCardProps m_desc;
};

inline RadioCard::operator WidgetPtr() const& {
    return finalize_widget(make_widget<RadioCardWidget>(m_props));
}
inline RadioCard::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<RadioCardWidget>(std::move(m_props)));
}

// SwiftUI / Flutter 风格流式链式单选卡片组 (RadioCardGroup)
class RadioCardGroup {
public:
    RadioCardGroup() = default;
    RadioCardGroup(std::initializer_list<RadioCardOption> opts) : m_options(opts) {}
    explicit RadioCardGroup(std::vector<RadioCardOption> opts) : m_options(std::move(opts)) {}

    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_selected_value, selected_value, int)
    KTUI_FLUENT_PROP(RadioCardGroup, m_options, options, std::vector<RadioCardOption>)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_spacing, spacing, float)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_tile_width, tile_width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_tile_height, tile_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_corner_radius, corner_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_font_size, font_size, float)
    KTUI_FLUENT_PROP(RadioCardGroup, m_on_change, on_change, Fn<void(int)>)

    RadioCardGroup& tile_size(float w, float h) & noexcept {
        m_tile_width = w;
        m_tile_height = h;
        return *this;
    }
    RadioCardGroup&& tile_size(float w, float h) && noexcept {
        m_tile_width = w;
        m_tile_height = h;
        return std::move(*this);
    }

    RadioCardGroup& options(std::initializer_list<RadioCardOption> opts) & {
        m_options.assign(opts.begin(), opts.end());
        return *this;
    }
    RadioCardGroup&& options(std::initializer_list<RadioCardOption> opts) && {
        m_options.assign(opts.begin(), opts.end());
        return std::move(*this);
    }

    RadioCardGroup& bind_two_way(Property<int>& prop) & noexcept {
        m_raw_prop = &prop;
        m_shared_prop.reset();
        return *this;
    }
    RadioCardGroup&& bind_two_way(Property<int>& prop) && noexcept {
        m_raw_prop = &prop;
        m_shared_prop.reset();
        return std::move(*this);
    }

    RadioCardGroup& bind_two_way(std::shared_ptr<Property<int>> prop) & noexcept {
        m_shared_prop = std::move(prop);
        m_raw_prop = nullptr;
        return *this;
    }
    RadioCardGroup&& bind_two_way(std::shared_ptr<Property<int>> prop) && noexcept {
        m_shared_prop = std::move(prop);
        m_raw_prop = nullptr;
        return std::move(*this);
    }

    RadioCardGroup& bind_two_way(const State<int>& state) & noexcept {
        return bind_two_way(state.shared());
    }
    RadioCardGroup&& bind_two_way(const State<int>& state) && noexcept {
        return std::move(*this).bind_two_way(state.shared());
    }

    operator WidgetPtr() const {
        std::vector<WidgetPtr> items;
        items.reserve(m_options.size());
        int cur_val = m_shared_prop ? m_shared_prop->get() : (m_raw_prop ? m_raw_prop->get() : m_selected_value);
        for (const auto& opt : m_options) {
            auto rc = RadioCard(opt.label())
                .selected_value(cur_val)
                .value(opt.value())
                .icon_text(opt.icon_text())
                .icon_painter(opt.icon_painter())
                .disabled(opt.disabled())
                .tile_size(m_tile_width, m_tile_height)
                .corner_radius(m_corner_radius)
                .font_size(m_font_size)
                .on_change(m_on_change);
            if (m_shared_prop) {
                rc.bind_two_way(m_shared_prop);
            } else if (m_raw_prop) {
                rc.bind_two_way(*m_raw_prop);
            }
            items.push_back(std::move(rc));
        }
        return HStack(std::move(items))
            .align(AlignItems::Center)
            .spacing(m_spacing);
    }

private:
    int m_selected_value{0};
    std::vector<RadioCardOption> m_options{};
    float m_spacing{12.0f};
    float m_tile_width{84.0f};
    float m_tile_height{68.0f};
    float m_corner_radius{8.0f};
    float m_font_size{13.0f};
    Fn<void(int)> m_on_change{nullptr};
    Property<int>* m_raw_prop{nullptr};
    std::shared_ptr<Property<int>> m_shared_prop{};
};

} // namespace ktui
