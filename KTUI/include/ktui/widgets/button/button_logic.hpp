#pragma once

#include "button_data.hpp"
#include "button_style.hpp"
#include <ktui/animation/animation.hpp>
#include <ktui/animation/frame_clock.hpp>
#include <ktui/animation/tactile_press.hpp>
#include <ktui/material/material_painter.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/presentation/image_buffer.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/theme.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ktui {

// 桌面级现代按钮渲染盒 (RenderButton - Logic Layer)
// 职责：交互状态机驱动、键盘 Enter/Space 托管响应、布局尺寸测量、图元绘制
// 架构契约：严禁控件内自写动效数学算法，所有曲线插值与物理模型 100% 委托给 Motion 动效管理器！
class RenderButton : public RenderBox {
public:
    RenderButton() noexcept {
        cursor_shape = CursorShape::PointingHand;
        is_focusable = true;
        setup_behavior();
    }

    ~RenderButton() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    // 向后兼容历史接口 (Legacy Setter)
    void set_properties(std::string text, float h, float radius, EdgeInsets pad,
                        Color bg, Color hover, Color active, Color txt_col,
                        Color border_col, float border_w, float font_sz,
                        Fn<void()> click_cb, bool is_disabled);

    // ==================== 数据与状态读写 ====================

    [[nodiscard]] const ButtonData& data() const noexcept { return m_data; }
    [[nodiscard]] const ButtonInteractiveState& state() const noexcept { return m_state; }

    [[nodiscard]] const std::string& text() const noexcept { return m_data.text; }
    void set_text(std::string text) {
        if (m_data.text != text) {
            m_data.text = std::move(text);
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::string& icon() const noexcept { return m_data.icon; }
    void set_icon(std::string icon) {
        if (m_data.icon != icon) {
            m_data.icon = std::move(icon);
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::string& svg_path() const noexcept { return m_svg_path; }
    void set_svg_path(std::string path) {
        if (m_svg_path != path) {
            m_svg_path = std::move(path);
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::string& svg_xml() const noexcept { return m_svg_xml; }
    void set_svg_xml(std::string xml) {
        if (m_svg_xml != xml) {
            m_svg_xml = std::move(xml);
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::string& svg_file() const noexcept { return m_svg_file; }
    void set_svg_file(std::string file) {
        if (m_svg_file != file) {
            m_svg_file = std::move(file);
            mark_needs_layout();
        }
    }

    [[nodiscard]] bool svg_preserve_color() const noexcept { return m_svg_preserve_color; }
    void set_svg_preserve_color(bool preserve) {
        if (m_svg_preserve_color != preserve) {
            m_svg_preserve_color = preserve;
            mark_needs_paint();
        }
    }

    [[nodiscard]] const std::shared_ptr<ImageBuffer>& image() const noexcept { return m_image; }
    void set_image(std::shared_ptr<ImageBuffer> img) {
        if (m_image != img) {
            m_image = std::move(img);
            m_image_src.clear();
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    [[nodiscard]] const std::string& image_src() const noexcept { return m_image_src; }
    void set_image_src(std::string path);

    [[nodiscard]] float image_size() const noexcept { return m_image_size; }
    void set_image_size(float sz) {
        const float clamped = (sz > 0.0f) ? sz : 0.0f;
        if (std::abs(m_image_size - clamped) > 0.001f) {
            m_image_size = clamped;
            mark_needs_layout();
        }
    }

    [[nodiscard]] float image_corner_radius() const noexcept { return m_image_corner_radius; }
    void set_image_corner_radius(float r) {
        const float clamped = std::max(0.0f, r);
        if (std::abs(m_image_corner_radius - clamped) > 0.001f) {
            m_image_corner_radius = clamped;
            mark_needs_paint();
        }
    }

    [[nodiscard]] ButtonIconPlacement icon_placement() const noexcept { return m_data.icon_placement; }
    void set_icon_placement(ButtonIconPlacement placement) {
        if (m_data.icon_placement != placement) {
            m_data.icon_placement = placement;
            mark_needs_layout();
        }
    }

    [[nodiscard]] float custom_icon_gap() const noexcept { return m_custom_icon_gap; }
    void set_icon_gap(float gap) {
        if (std::abs(m_custom_icon_gap - gap) > 0.001f) {
            m_custom_icon_gap = gap;
            mark_needs_layout();
        }
    }

    [[nodiscard]] bool text_wrap() const noexcept { return m_data.text_wrap; }
    void set_text_wrap(bool wrap) {
        if (m_data.text_wrap != wrap) {
            m_data.text_wrap = wrap;
            mark_needs_layout();
        }
    }

    [[nodiscard]] float max_width() const noexcept { return m_max_width; }
    void set_max_width(float max_w) {
        if (std::abs(m_max_width - max_w) > 0.001f) {
            m_max_width = max_w;
            mark_needs_layout();
        }
    }

    void set_child_box(std::shared_ptr<RenderBox> child);
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child_box; }

    void set_corner_radii(float tl, float tr, float br, float bl) {
        m_custom_radii = {tl, tr, br, bl};
        mark_needs_paint();
    }

    void set_border_width(float bw) {
        m_border_width = bw;
        m_border_width_explicit = true;
        mark_needs_paint();
    }

    void set_forced_pressed(bool forced) {
        if (m_forced_pressed != forced) {
            m_forced_pressed = forced;
            mark_needs_paint();
        }
    }

    [[nodiscard]] ButtonVariant variant() const noexcept { return m_data.variant; }
    void set_variant(ButtonVariant v) {
        if (m_data.variant != v) {
            m_data.variant = v;
            mark_needs_paint();
        }
    }

    [[nodiscard]] ButtonSize size_mode() const noexcept { return m_data.size; }
    void set_size_mode(ButtonSize s) {
        if (m_data.size != s) {
            m_data.size = s;
            mark_needs_layout();
        }
    }

    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    void set_disabled(bool disabled);

    [[nodiscard]] bool loading() const noexcept { return m_state.is_loading; }
    void set_loading(bool loading);

    [[nodiscard]] bool pointer_reveal_enabled() const noexcept {
        return ThemeContext::current().resolve_pointer_reveal(m_data.enable_pointer_reveal);
    }
    void set_pointer_reveal_enabled(std::optional<bool> enabled) {
        if (m_data.enable_pointer_reveal != enabled) {
            m_data.enable_pointer_reveal = enabled;
            if (!pointer_reveal_enabled()) {
                m_reveal_active = false;
            }
            mark_needs_paint();
        }
    }

    [[nodiscard]] float font_size() const noexcept {
        return m_custom_font_size.value_or(resolve_current_style().font_size);
    }

    [[nodiscard]] Color text_color() const noexcept {
        return m_custom_text.value_or(resolve_current_style().text);
    }

    // ==================== Fluent 水波纹 (Ripple) 动效控制 ====================
    // 完全委托给 MotionTween 与 Motion 管理器，无任何私有数学曲线

    void begin_ripple(Vec2 local_pt);

    bool tick_ripple(float dt);

    [[nodiscard]] bool has_active_ripple() const noexcept { return m_ripple_active; }
    [[nodiscard]] float ripple_radius() const noexcept { return m_ripple_radius; }
    [[nodiscard]] float ripple_opacity() const noexcept { return m_ripple_opacity; }

    // ==================== 样式解析辅助 ====================

    [[nodiscard]] ResolvedButtonStyle resolve_current_style() const;

    // ==================== 布局度量 (Layout & Measure) ====================

    void perform_layout() override;

    // ==================== 表面圆角推导 ====================
    [[nodiscard]] float surface_corner_radius() const noexcept override {
        return resolve_current_style().corner_radius;
    }

    bool hit_test(HitTestResult& result, PointF position) override {
        if (bounds().contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    // ==================== 绘制管线 (Painting Pipeline -> button_paint.hpp) ====================

    void paint(PaintContext& context) override;

    void apply_custom_overrides(std::optional<Color> bg,
                                std::optional<Color> hover,
                                std::optional<Color> active,
                                std::optional<Color> txt,
                                std::optional<Color> border,
                                std::optional<float> h,
                                std::optional<float> radius,
                                std::optional<EdgeInsets> pad,
                                std::optional<float> font_sz,
                                float border_w,
                                bool border_w_explicit);

    void set_custom_height(float h) { m_custom_height = (h > 0.0f) ? std::optional<float>(h) : std::nullopt; mark_needs_layout(); }
    void set_custom_corner_radius(float r) { m_custom_radius = (r > 0.0f) ? std::optional<float>(r) : std::nullopt; mark_needs_paint(); }
    void set_custom_padding(EdgeInsets pad) { m_custom_padding = (pad.left >= 0.0f) ? std::optional<EdgeInsets>(pad) : std::nullopt; mark_needs_layout(); }
    void set_custom_background(Color c) { m_custom_bg = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_hover_color(Color c) { m_custom_hover = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_active_color(Color c) { m_custom_active = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_text_color(Color c) { m_custom_text = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_border_color(Color c) { m_custom_border = (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt; mark_needs_paint(); }
    void set_custom_border_width(float bw) { m_border_width = bw; m_border_width_explicit = (bw >= 0.0f); mark_needs_layout(); }
    void set_custom_font_size(float fs) { m_custom_font_size = (fs > 0.0f) ? std::optional<float>(fs) : std::nullopt; mark_needs_layout(); }
    void set_focusable(bool f) { m_data.focusable = f; is_focusable = f; }
    void set_enable_ripple(bool e) { m_data.enable_ripple = e; }

    void set_tactile_press(bool enabled, float press_scale = 0.962f, float tilt_shift = 3.0f) {
        m_tactile_press.set_tuning(press_scale, tilt_shift);
        m_tactile_press.set_enabled(enabled);
        mark_needs_paint();
    }
    [[nodiscard]] bool tactile_press_enabled() const noexcept { return m_tactile_press.enabled(); }

    void set_click_handler(Fn<void()> cb) {
        m_data.on_click = std::move(cb);
    }

    void set_toggleable(bool toggleable) {
        m_data.toggleable = toggleable;
        if (m_data.toggleable) {
            m_data.variant = m_data.checked ? ButtonVariant::Accent : ButtonVariant::Standard;
        }
        mark_needs_paint();
    }

    void set_checked(bool v) {
        if (m_data.checked != v || (m_data.toggleable && m_data.variant != (v ? ButtonVariant::Accent : ButtonVariant::Standard))) {
            m_data.checked = v;
            if (m_data.toggleable) {
                m_data.variant = m_data.checked ? ButtonVariant::Accent : ButtonVariant::Standard;
            }
            mark_needs_paint();
        }
    }

    [[nodiscard]] bool checked() const noexcept { return m_data.checked; }
    [[nodiscard]] bool is_toggleable() const noexcept { return m_data.toggleable; }

    void set_on_checked_change(Fn<void(bool)> cb) {
        m_data.on_checked_change = std::move(cb);
    }

    void wrap_on_change(Fn<void(bool)> extra) {
        auto prev = std::move(m_data.on_checked_change);
        m_data.on_checked_change = [prev = std::move(prev), extra = std::move(extra)](bool v) {
            if (extra) extra(v);
            if (prev) prev(v);
        };
    }

    void toggle();

    void trigger_activate() {
        if (m_state.is_disabled || m_state.is_loading) return;
        if (m_data.toggleable) {
            toggle();
        }
        if (m_data.on_click) {
            m_data.on_click();
        }
    }

    [[nodiscard]] bool is_focus_disabled() const noexcept override {
        return m_state.is_disabled || m_state.is_loading;
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = m_data.toggleable ? A11yRole::ToggleButton : A11yRole::Button;
        out.name = m_data.text.empty() ? m_data.icon : m_data.text;
        if (m_state.is_disabled || m_state.is_loading) out.state |= A11yState_Disabled;
        if (m_data.toggleable && m_data.checked) out.state |= A11yState_Checked;
    }

    bool perform_a11y_action(const A11yAction& action) override {
        if (m_state.is_disabled || m_state.is_loading) return false;
        if (action.kind == A11yActionKind::Invoke || action.kind == A11yActionKind::Toggle) {
            trigger_activate();
            return true;
        }
        return false;
    }

private:
    void setup_behavior();

    TapGestureRecognizer m_tap_recognizer{nullptr};
    bool m_arena_tap_active{false};
    ButtonData m_data;
    ButtonInteractiveState m_state;

    // 自定义显式覆盖属性 (std::nullopt 表示沿用变体及尺寸主题解析)
    std::optional<Color> m_custom_bg;
    std::optional<Color> m_custom_hover;
    std::optional<Color> m_custom_active;
    std::optional<Color> m_custom_text;
    std::optional<Color> m_custom_border;
    std::optional<float> m_custom_height;
    std::optional<float> m_custom_radius;
    std::optional<EdgeInsets> m_custom_padding;
    std::optional<float> m_custom_font_size;
    std::string m_svg_path;
    std::string m_svg_xml;
    std::string m_svg_file;
    bool m_svg_preserve_color{false};
    std::shared_ptr<ImageBuffer> m_image{};
    std::string m_image_src;
    float m_image_size{0.0f};
    float m_image_corner_radius{0.0f};
    float m_custom_icon_gap{-1.0f};
    float m_max_width{-1.0f};
    std::shared_ptr<RenderBox> m_child_box{};
    std::vector<std::string> m_wrapped_lines;
    float m_cached_line_height{0.0f};
    std::optional<std::array<float, 4>> m_custom_radii;
    bool m_forced_pressed{false};
    float m_border_width{1.0f};
    bool m_border_width_explicit{false};

    // 动效管理器托管的补间驱动器 (零控件内硬编码算法)
    MotionTween<float> m_ripple_radius_tween;
    MotionTween<float> m_ripple_opacity_tween;
    Vec2 m_ripple_center{0.0f, 0.0f};
    float m_ripple_radius{0.0f};
    float m_ripple_opacity{0.0f};
    bool m_ripple_active{false};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    std::chrono::steady_clock::time_point m_last_tick_time;
    TactilePressPhysics m_tactile_press;
};

class ButtonWidget;

// C++20 指定初始化器专业桌面按钮 (Button DSL Wrapper)
// 零开销原生字段 + 链式 .bind(...) 按需绑定任意属性
} // namespace ktui


namespace ktui {

struct ButtonProps {
    std::string text{""};
    std::string icon{""};
    ButtonVariant variant{ButtonVariant::Standard};
    ButtonSize size{ButtonSize::Normal};

    float height{0.0f};
    float corner_radius{-1.0f};
    EdgeInsets padding{EdgeInsets(-1.0f, -1.0f)};
    Color background_color{Color{-1.0f, -1.0f, -1.0f, -1.0f}};
    Color hover_color{Color{-1.0f, -1.0f, -1.0f, -1.0f}};
    Color active_color{Color{-1.0f, -1.0f, -1.0f, -1.0f}};
    Color text_color{Color{-1.0f, -1.0f, -1.0f, -1.0f}};
    Color border_color{Color{-1.0f, -1.0f, -1.0f, -1.0f}};
    float border_width{-1.0f};
    float font_size{0.0f};

    Fn<void()> on_click{nullptr};
    bool disabled{false};
    bool loading{false};
    bool focusable{true};
    bool enable_ripple{true};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    bool tactile_press{false};
    float tactile_press_scale{0.962f};
    float tactile_tilt_shift{3.0f};
    std::string svg_path{""};
    bool toggleable{false};
    bool checked{false};
    Fn<void(bool)> on_checked_change{nullptr};

    std::string svg_xml{""};
    std::string svg_file{""};
    bool svg_preserve_color{false};
    std::shared_ptr<ImageBuffer> image{};
    std::string image_src{""};
    float image_size{0.0f};
    float image_corner_radius{0.0f};
    ButtonIconPlacement icon_placement{ButtonIconPlacement::Leading};
    float icon_gap{-1.0f};
    bool text_wrap{false};
    float max_width{-1.0f};
    WidgetPtr child{nullptr};
};

// SwiftUI / Flutter 风格流式链式按钮控件 (Button)
class Button : public FluentMixin<Button, RenderButton> {
public:
    Button() = default;
    explicit Button(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(Button, m_props.text, text, std::string)
    KTUI_FLUENT_PROP(Button, m_props.icon, icon, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.variant, variant, ButtonVariant)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.size, size, ButtonSize)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.height, height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.corner_radius, corner_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.background_color, background_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.hover_color, hover_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.active_color, active_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.text_color, text_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.border_color, border_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.border_width, border_width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP(Button, m_props.on_click, on_click, Fn<void()>)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.loading, loading, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.focusable, focusable, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.enable_ripple, enable_ripple, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.tactile_press, tactile_press, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.tactile_press_scale, tactile_press_scale, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.tactile_tilt_shift, tactile_tilt_shift, float)
    KTUI_FLUENT_PROP(Button, m_props.svg_path, svg_path, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.toggleable, toggleable, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.checked, checked, bool)
    KTUI_FLUENT_PROP(Button, m_props.on_checked_change, on_checked_change, Fn<void(bool)>)
    KTUI_FLUENT_PROP(Button, m_props.svg_xml, svg_xml, std::string)
    KTUI_FLUENT_PROP(Button, m_props.svg_file, svg_file, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.svg_preserve_color, svg_preserve_color, bool)
    KTUI_FLUENT_PROP(Button, m_props.image, image, std::shared_ptr<ImageBuffer>)
    KTUI_FLUENT_PROP(Button, m_props.image_src, image_src, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.image_size, image_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.image_corner_radius, image_corner_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.icon_placement, icon_placement, ButtonIconPlacement)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.icon_gap, icon_gap, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.text_wrap, text_wrap, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Button, m_props.max_width, max_width, float)
    KTUI_FLUENT_PROP(Button, m_props.child, child, WidgetPtr)

    Button& padding(EdgeInsets pad) & noexcept { m_props.padding = pad; return *this; }
    Button&& padding(EdgeInsets pad) && noexcept { m_props.padding = pad; return std::move(*this); }
    Button& padding(float all) & noexcept { m_props.padding = EdgeInsets(all); return *this; }
    Button&& padding(float all) && noexcept { m_props.padding = EdgeInsets(all); return std::move(*this); }
    Button& padding(float v, float h) & noexcept { m_props.padding = EdgeInsets(v, h); return *this; }
    Button&& padding(float v, float h) && noexcept { m_props.padding = EdgeInsets(v, h); return std::move(*this); }
    Button& padding(float t, float r, float b, float l) & noexcept { m_props.padding = EdgeInsets(t, r, b, l); return *this; }
    Button&& padding(float t, float r, float b, float l) && noexcept { m_props.padding = EdgeInsets(t, r, b, l); return std::move(*this); }

    Button& pointer_reveal(bool enabled) & noexcept { m_props.enable_pointer_reveal = enabled; return *this; }
    Button&& pointer_reveal(bool enabled) && noexcept { m_props.enable_pointer_reveal = enabled; return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ButtonProps m_props;
};

// ButtonWidget 声明式包装组件
class ButtonWidget : public Widget {
public:
    explicit ButtonWidget(const ButtonProps& desc) : m_desc(desc) {}
    explicit ButtonWidget(ButtonProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ButtonWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderButton>();
        m_child_render_box = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && m_child_render_box) {
            m_desc.child->set_render_node(m_child_render_box);
        }
        node->set_child_box(m_child_render_box);
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto btn = std::static_pointer_cast<RenderButton>(node)) {
            if (m_desc.child) {
                if (!m_child_render_box) {
                    m_child_render_box = m_desc.child->create_render_node();
                    m_desc.child->set_render_node(m_child_render_box);
                    btn->set_child_box(m_child_render_box);
                } else {
                    m_desc.child->update_render_node(m_child_render_box);
                }
            } else if (m_child_render_box) {
                m_child_render_box = nullptr;
                btn->set_child_box(nullptr);
            }
            apply_desc_to_node(btn);
        }
        apply_bindings(node);
    }

    [[nodiscard]] const ButtonProps& desc() const noexcept { return m_desc; }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderButton>& node) {
        node->set_text(m_desc.text);
        node->set_icon(m_desc.icon);
        node->set_svg_path(m_desc.svg_path);
        node->set_svg_xml(m_desc.svg_xml);
        node->set_svg_file(m_desc.svg_file);
        node->set_svg_preserve_color(m_desc.svg_preserve_color);
        if (m_desc.image) {
            node->set_image(m_desc.image);
        } else if (!m_desc.image_src.empty()) {
            node->set_image_src(m_desc.image_src);
        } else {
            node->set_image(nullptr);
        }
        node->set_image_size(m_desc.image_size);
        node->set_image_corner_radius(m_desc.image_corner_radius);
        node->set_icon_placement(m_desc.icon_placement);
        node->set_icon_gap(m_desc.icon_gap);
        node->set_text_wrap(m_desc.text_wrap);
        node->set_max_width(m_desc.max_width);
        node->set_variant(m_desc.variant);
        node->set_size_mode(m_desc.size);
        node->set_click_handler(m_desc.on_click);
        node->set_toggleable(m_desc.toggleable);
        if (m_desc.toggleable) {
            node->set_checked(m_desc.checked);
            node->set_on_checked_change(m_desc.on_checked_change);
        }
        node->set_loading(m_desc.loading);
        node->set_disabled(m_desc.disabled);
        node->set_focusable(m_desc.focusable);
        node->set_enable_ripple(m_desc.enable_ripple);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        node->set_tactile_press(m_desc.tactile_press, m_desc.tactile_press_scale, m_desc.tactile_tilt_shift);

        std::optional<Color> bg = (m_desc.background_color.r >= 0.0f) ? std::optional<Color>(m_desc.background_color) : std::nullopt;
        std::optional<Color> hover = (m_desc.hover_color.r >= 0.0f) ? std::optional<Color>(m_desc.hover_color) : std::nullopt;
        std::optional<Color> active = (m_desc.active_color.r >= 0.0f) ? std::optional<Color>(m_desc.active_color) : std::nullopt;
        std::optional<Color> txt = (m_desc.text_color.r >= 0.0f) ? std::optional<Color>(m_desc.text_color) : std::nullopt;
        std::optional<Color> border = (m_desc.border_color.r >= 0.0f) ? std::optional<Color>(m_desc.border_color) : std::nullopt;
        std::optional<float> h = (m_desc.height > 0.0f) ? std::optional<float>(m_desc.height) : std::nullopt;
        std::optional<float> radius = (m_desc.corner_radius >= 0.0f) ? std::optional<float>(m_desc.corner_radius) : std::nullopt;
        std::optional<EdgeInsets> pad = (m_desc.padding.left >= 0.0f) ? std::optional<EdgeInsets>(m_desc.padding) : std::nullopt;
        std::optional<float> font_sz = (m_desc.font_size > 0.0f) ? std::optional<float>(m_desc.font_size) : std::nullopt;
        bool border_w_explicit = (m_desc.border_width >= 0.0f);

        node->apply_custom_overrides(bg, hover, active, txt, border, h, radius, pad, font_sz, m_desc.border_width, border_w_explicit);
        node->mark_needs_layout();
    }

    ButtonProps m_desc;
    std::shared_ptr<RenderBox> m_child_render_box{nullptr};
};

KTUI_NOINLINE inline Button::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ButtonWidget>(m_props));
}
KTUI_NOINLINE inline Button::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ButtonWidget>(std::move(m_props)));
}

// ==================== 双向绑定与 ToggleButton 轻量语法糖 ====================
using RenderToggleButton = RenderButton;

inline void ktui_bind_two_way(const std::shared_ptr<RenderButton>& node, Property<bool>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_toggleable(true);
    node->set_checked(prop.get());
    std::weak_ptr<RenderButton> weak = node;
    bg.subscribe(prop, [weak, guard](bool v) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_checked(v);
        }
    });
    Property<bool>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_change([p, guard, alive](bool v) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(v); }
        *guard = false;
    });
}

class ToggleButton : public FluentMixin<ToggleButton, RenderButton> {
public:
    ToggleButton() = default;
    explicit ToggleButton(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(ToggleButton, m_props.text, text, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.checked, checked, bool)
    KTUI_FLUENT_PROP(ToggleButton, m_props.svg_path, svg_path, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.tactile_press, tactile_press, bool)
    KTUI_FLUENT_PROP(ToggleButton, m_props.on_checked_change, on_change, Fn<void(bool)>)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.size, size, ButtonSize)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.height, height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.corner_radius, corner_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP(ToggleButton, m_props.svg_xml, svg_xml, std::string)
    KTUI_FLUENT_PROP(ToggleButton, m_props.svg_file, svg_file, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.svg_preserve_color, svg_preserve_color, bool)
    KTUI_FLUENT_PROP(ToggleButton, m_props.image, image, std::shared_ptr<ImageBuffer>)
    KTUI_FLUENT_PROP(ToggleButton, m_props.image_src, image_src, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.image_size, image_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.image_corner_radius, image_corner_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.icon_placement, icon_placement, ButtonIconPlacement)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.icon_gap, icon_gap, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.text_wrap, text_wrap, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ToggleButton, m_props.max_width, max_width, float)
    KTUI_FLUENT_PROP(ToggleButton, m_props.child, child, WidgetPtr)

    ToggleButton& padding(EdgeInsets pad) & noexcept { m_props.padding = pad; return *this; }
    ToggleButton&& padding(EdgeInsets pad) && noexcept { m_props.padding = pad; return std::move(*this); }
    ToggleButton& padding(float all) & noexcept { m_props.padding = EdgeInsets(all); return *this; }
    ToggleButton&& padding(float all) && noexcept { m_props.padding = EdgeInsets(all); return std::move(*this); }
    ToggleButton& padding(float v, float h) & noexcept { m_props.padding = EdgeInsets(v, h); return *this; }
    ToggleButton&& padding(float v, float h) && noexcept { m_props.padding = EdgeInsets(v, h); return std::move(*this); }

    ToggleButton& pointer_reveal(bool enabled) & noexcept { m_props.enable_pointer_reveal = enabled; return *this; }
    ToggleButton&& pointer_reveal(bool enabled) && noexcept { m_props.enable_pointer_reveal = enabled; return std::move(*this); }

    operator WidgetPtr() const& {
        ButtonProps b = m_props;
        b.toggleable = true;
        return finalize_widget(make_widget<ButtonWidget>(std::move(b)));
    }

    operator WidgetPtr() && {
        m_props.toggleable = true;
        return std::move(*this).finalize_widget(make_widget<ButtonWidget>(std::move(m_props)));
    }

private:
    ButtonProps m_props;
};

} // namespace ktui
