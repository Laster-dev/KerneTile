#pragma once

#include "checkbox_data.hpp"
#include "checkbox_style.hpp"
#include <ktui/app/window.hpp>
#include "../widget.hpp"
#include <ktui/animation/motion.hpp>
#include <ktui/binding/binding.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>

#include <chrono>
#include <cmath>
#include <memory>
#include <algorithm>

namespace ktui {

// 桌面高精复选框渲染盒 (RenderCheckbox)
// 参照 D:\CUI\CUI.Core\ui 规范：支持两态/三态切换、对勾笔触生长动效与半选横杠动效
class RenderCheckbox : public RenderBox {
public:
    RenderCheckbox() noexcept {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
        m_last_tick_time = std::chrono::steady_clock::now();
    }

    ~RenderCheckbox() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    // 向后兼容历史接口 (Legacy Setter)
    void set_properties(bool is_chk, std::string lbl, float box_sz, float radius,
                        Color bg_norm, Color bg_chk, Color border_c,
                        Color mark_c, Color txt_c, float font_sz,
                        Fn<void(bool)> on_ch);

    // 状态访问与设置
    [[nodiscard]] const CheckboxData& data() const noexcept { return m_data; }
    [[nodiscard]] bool checked() const noexcept {
        return m_data.state == CheckState::Checked;
    }

    void set_checked(bool is_chk) {
        set_checked_internal(is_chk, true);
    }

    [[nodiscard]] CheckState state() const noexcept {
        return m_data.state;
    }

    void set_state(CheckState st) {
        set_state_internal(st, true);
    }

    [[nodiscard]] bool is_three_state() const noexcept {
        return m_data.is_three_state;
    }

    void set_three_state(bool three) noexcept {
        m_data.is_three_state = three;
    }

    [[nodiscard]] const std::string& label() const noexcept {
        return m_data.label;
    }

    void set_label(std::string lbl) {
        if (m_data.label != lbl) {
            m_data.label = std::move(lbl);
            mark_needs_layout();
        }
    }

    [[nodiscard]] bool is_disabled() const noexcept {
        return m_state.is_disabled;
    }

    [[nodiscard]] bool is_focus_disabled() const noexcept override {
        return m_state.is_disabled;
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::CheckBox;
        out.name = m_data.label;
        if (m_state.is_disabled) out.state |= A11yState_Disabled;
        if (m_data.state == CheckState::Checked) out.state |= A11yState_Checked;
        else if (m_data.state == CheckState::Indeterminate) out.state |= A11yState_Mixed;
    }

    bool perform_a11y_action(const A11yAction& action) override {
        if (m_state.is_disabled) return false;
        if (action.kind == A11yActionKind::Invoke || action.kind == A11yActionKind::Toggle) {
            toggle();
            return true;
        }
        return false;
    }

    void set_disabled(bool dis) noexcept {
        if (m_state.is_disabled != dis) {
            m_state.is_disabled = dis;
            m_data.disabled = dis;
            is_focusable = !dis;
            cursor_shape = dis ? CursorShape::Arrow : CursorShape::PointingHand;
            if (dis) {
                m_state.is_hovered = false;
                m_state.is_pressed = false;
                is_hovered = false;
            }
            mark_needs_paint();
        }
    }

    void set_change_handler(Fn<void(bool)> cb) {
        m_data.on_change = std::move(cb);
    }

    void set_state_change_handler(Fn<void(CheckState)> cb) {
        m_data.on_state_change = std::move(cb);
    }

    // 交互状态翻转
    void toggle() {
        cycle_state();
    }

    void cycle_state();

    // 样式解析辅助
    [[nodiscard]] ResolvedCheckboxStyle resolve_current_style() const {
        const Theme& theme = ThemeContext::current();
        return CheckboxStyleResolver::resolve(
            m_data, m_state, theme,
            m_custom_bg_normal, m_custom_bg_checked, m_custom_border,
            m_custom_check_mark, m_custom_text,
            m_custom_box_size, m_custom_radius, m_custom_font_size
        );
    }

    // 布局度量（窄屏长标签自动折行）
    void perform_layout() override;

    // 绘制管道
    void paint(PaintContext& context) override;

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    void apply_custom_overrides(std::optional<Color> bg_normal,
                                std::optional<Color> bg_checked,
                                std::optional<Color> border,
                                std::optional<Color> check_mark,
                                std::optional<Color> txt,
                                std::optional<float> box_sz,
                                std::optional<float> radius,
                                std::optional<float> font_sz);

private:
    void set_checked_internal(bool is_chk, bool animate) {
        set_state_internal(is_chk ? CheckState::Checked : CheckState::Unchecked, animate);
    }

    void set_state_internal(CheckState st, bool animate);

    void setup_behavior();

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};
    CheckboxData m_data;
    CheckboxInteractiveState m_state;

    // 中央动效管理器托管的补间动画驱动器
    MotionTween<float> m_fill_tween;
    MotionTween<float> m_check_tween;
    MotionTween<float> m_indeterminate_tween;
    std::chrono::steady_clock::time_point m_last_tick_time;
    std::vector<std::string> m_wrapped_lines;

    // 自定义覆盖样式
    std::optional<Color> m_custom_bg_normal;
    std::optional<Color> m_custom_bg_checked;
    std::optional<Color> m_custom_border;
    std::optional<Color> m_custom_check_mark;
    std::optional<Color> m_custom_text;
    std::optional<float> m_custom_box_size;
    std::optional<float> m_custom_radius;
    std::optional<float> m_custom_font_size;

public:
    void set_custom_background(Color c) { m_custom_bg_normal = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_checked_background(Color c) { m_custom_bg_checked = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_border_color(Color c) { m_custom_border = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_check_mark_color(Color c) { m_custom_check_mark = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_text_color(Color c) { m_custom_text = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_box_size(float sz) { m_custom_box_size = (sz > 0.0f) ? std::optional<float>(sz) : std::nullopt; mark_needs_layout(); }
    void set_custom_corner_radius(float r) { m_custom_radius = (r >= 0.0f) ? std::optional<float>(r) : std::nullopt; mark_needs_paint(); }
    void set_custom_font_size(float fs) { m_custom_font_size = (fs > 0.0f) ? std::optional<float>(fs) : std::nullopt; mark_needs_layout(); }
};

class CheckboxWidget;

struct CheckboxProps {
    bool checked{false};
    CheckState state{CheckState::Unchecked};
    bool is_three_state{false};
    std::string label{""};

    float size{0.0f};
    float corner_radius{-1.0f};
    Color background_color{Color{-1.0f, -1.0f, -1.0f, -1.0f}};
    Color checked_background_color{Color{-1.0f, -1.0f, -1.0f, -1.0f}};
    Color border_color{Color{-1.0f, -1.0f, -1.0f, -1.0f}};
    Color check_mark_color{Color{-1.0f, -1.0f, -1.0f, -1.0f}};
    Color text_color{Color{-1.0f, -1.0f, -1.0f, -1.0f}};
    float font_size{0.0f};
    bool disabled{false};

    Fn<void(bool)> on_change{nullptr};
    Fn<void(CheckState)> on_state_change{nullptr};
};

// SwiftUI / Flutter 风格流式链式复选框 (Checkbox)
class Checkbox : public FluentMixin<Checkbox, RenderCheckbox> {
public:
    Checkbox() = default;
    explicit Checkbox(std::string label) { m_props.label = std::move(label); }

    KTUI_FLUENT_PROP(Checkbox, m_props.label, label, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.checked, checked, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.state, state, CheckState)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.is_three_state, three_state, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.is_three_state, is_three_state, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.size, size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.corner_radius, corner_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.background_color, background_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.checked_background_color, checked_background_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.border_color, border_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.check_mark_color, check_mark_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.text_color, text_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Checkbox, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP(Checkbox, m_props.on_change, on_change, Fn<void(bool)>)
    KTUI_FLUENT_PROP(Checkbox, m_props.on_state_change, on_state_change, Fn<void(CheckState)>)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    CheckboxProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderCheckbox>& node, Property<bool>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_checked(prop.get());
    std::weak_ptr<RenderCheckbox> weak = node;
    bg.subscribe(prop, [weak, guard](bool val) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_checked(val);
        }
    });
    auto prev = node->data().on_change;
    Property<bool>* p = &prop;
    auto alive = prop.alive_token();
    node->set_change_handler([prev = std::move(prev), p, guard, alive](bool is_chk) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(is_chk); }
        if (prev) prev(is_chk);
        *guard = false;
    });
}

inline void ktui_bind_two_way(const std::shared_ptr<RenderCheckbox>& node, Property<CheckState>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_state(prop.get());
    std::weak_ptr<RenderCheckbox> weak = node;
    bg.subscribe(prop, [weak, guard](CheckState st) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_state(st);
        }
    });
    auto prev = node->data().on_state_change;
    Property<CheckState>* p = &prop;
    auto alive = prop.alive_token();
    node->set_state_change_handler([prev = std::move(prev), p, guard, alive](CheckState st) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(st); }
        if (prev) prev(st);
        *guard = false;
    });
}

// CheckboxWidget 声明式包装组件
class CheckboxWidget : public Widget {
public:
    explicit CheckboxWidget(const CheckboxProps& desc) : m_desc(desc) {}
    explicit CheckboxWidget(CheckboxProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~CheckboxWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderCheckbox>();
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto box = std::static_pointer_cast<RenderCheckbox>(node)) {
            apply_desc_to_node(box);
        }
        apply_bindings(node);
    }

    [[nodiscard]] const CheckboxProps& desc() const noexcept { return m_desc; }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderCheckbox>& node) {
        node->set_three_state(m_desc.is_three_state);
        node->set_label(m_desc.label);

        if (!has_bindings()) {
            CheckState init_state = m_desc.checked ? CheckState::Checked : m_desc.state;
            node->set_state(init_state);
        }
        node->set_disabled(m_desc.disabled);

        std::optional<Color> bg_norm = (m_desc.background_color.r >= 0.0f) ? std::optional<Color>(m_desc.background_color) : std::nullopt;
        std::optional<Color> bg_chk = (m_desc.checked_background_color.r >= 0.0f) ? std::optional<Color>(m_desc.checked_background_color) : std::nullopt;
        std::optional<Color> border = (m_desc.border_color.r >= 0.0f) ? std::optional<Color>(m_desc.border_color) : std::nullopt;
        std::optional<Color> mark = (m_desc.check_mark_color.r >= 0.0f) ? std::optional<Color>(m_desc.check_mark_color) : std::nullopt;
        std::optional<Color> txt = (m_desc.text_color.r >= 0.0f) ? std::optional<Color>(m_desc.text_color) : std::nullopt;
        std::optional<float> sz = (m_desc.size > 0.0f) ? std::optional<float>(m_desc.size) : std::nullopt;
        std::optional<float> radius = (m_desc.corner_radius >= 0.0f) ? std::optional<float>(m_desc.corner_radius) : std::nullopt;
        std::optional<float> font_sz = (m_desc.font_size > 0.0f) ? std::optional<float>(m_desc.font_size) : std::nullopt;

        node->apply_custom_overrides(bg_norm, bg_chk, border, mark, txt, sz, radius, font_sz);
        node->set_change_handler(m_desc.on_change);
        node->set_state_change_handler(m_desc.on_state_change);
    }

    CheckboxProps m_desc;
};

inline Checkbox::operator WidgetPtr() const& {
    return finalize_widget(make_widget<CheckboxWidget>(m_props));
}
inline Checkbox::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<CheckboxWidget>(std::move(m_props)));
}

} // namespace ktui
