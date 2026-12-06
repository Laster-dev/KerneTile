#pragma once

#include "number_box_data.hpp"
#include "number_box_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// 轻量级递归下降算术表达式求值器 (支持 +, -, *, /, 括号与一元负号，对标 WinUI 3 NumberBox AcceptsExpression)
namespace detail {
class NumberBoxExprParser {
public:
    static std::optional<double> evaluate(const std::string& expr) {
        NumberBoxExprParser p(expr);
        auto val = p.parse_expr();
        p.skip_ws();
        if (!val.has_value() || p.m_pos != p.m_src.size() || !std::isfinite(*val)) {
            return std::nullopt;
        }
        return val;
    }

private:
    explicit NumberBoxExprParser(const std::string& s) : m_src(s) {}

    void skip_ws() noexcept {
        while (m_pos < m_src.size() && (m_src[m_pos] == ' ' || m_src[m_pos] == '\t')) ++m_pos;
    }

    std::optional<double> parse_expr() {
        if (++m_depth > kMaxDepth) { --m_depth; return std::nullopt; }
        auto lhs = parse_term();
        if (!lhs) { --m_depth; return std::nullopt; }
        while (true) {
            skip_ws();
            if (m_pos >= m_src.size()) break;
            char op = m_src[m_pos];
            if (op != '+' && op != '-') break;
            ++m_pos;
            auto rhs = parse_term();
            if (!rhs) { --m_depth; return std::nullopt; }
            lhs = (op == '+') ? (*lhs + *rhs) : (*lhs - *rhs);
        }
        --m_depth;
        return lhs;
    }

    std::optional<double> parse_term() {
        auto lhs = parse_unary();
        if (!lhs) return std::nullopt;
        while (true) {
            skip_ws();
            if (m_pos >= m_src.size()) break;
            char op = m_src[m_pos];
            if (op != '*' && op != '/') break;
            ++m_pos;
            auto rhs = parse_unary();
            if (!rhs) return std::nullopt;
            if (op == '/') {
                if (std::abs(*rhs) < 1e-12) return std::nullopt;
                lhs = *lhs / *rhs;
            } else {
                lhs = *lhs * *rhs;
            }
        }
        return lhs;
    }

    std::optional<double> parse_unary() {
        if (++m_depth > kMaxDepth) { --m_depth; return std::nullopt; }
        skip_ws();
        if (m_pos < m_src.size() && (m_src[m_pos] == '+' || m_src[m_pos] == '-')) {
            char op = m_src[m_pos++];
            auto v = parse_unary();
            --m_depth;
            if (!v) return std::nullopt;
            return (op == '-') ? -(*v) : *v;
        }
        auto r = parse_primary();
        --m_depth;
        return r;
    }

    std::optional<double> parse_primary() {
        skip_ws();
        if (m_pos >= m_src.size()) return std::nullopt;
        if (m_src[m_pos] == '(') {
            ++m_pos;
            auto v = parse_expr();
            skip_ws();
            if (!v || m_pos >= m_src.size() || m_src[m_pos] != ')') return std::nullopt;
            ++m_pos;
            return v;
        }
        const char* start = m_src.c_str() + m_pos;
        char* end = nullptr;
        double val = std::strtod(start, &end);
        if (end == start) return std::nullopt;
        m_pos = static_cast<size_t>(end - m_src.c_str());
        return val;
    }

    static constexpr int kMaxDepth = 64;
    const std::string& m_src;
    size_t m_pos{0};
    int m_depth{0};
};
} // namespace detail

// WinUI 3 NumberBox 渲染盒
// 直接组合复用真实 RenderTextBox 子节点，完整继承选区、撤销/重做、WinUI 3 文本选中样式与右键菜单，
// 并叠加右侧上下步进微调按钮、滚轮/键盘步进与算术表达式求值
class RenderNumberBox : public RenderBox, public StyleHost {
public:
    RenderNumberBox() noexcept
        : m_style(StyleRegistry::create<INumberBoxStyle, FluentNumberBoxStyle>()) {
        m_input = make_render_node<RenderTextBox>();
        append_child(m_input.get());
        setup_input_bridge();
        sync_input_properties();
    }

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<INumberBoxStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<INumberBoxStyle, FluentNumberBoxStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] INumberBoxStyle* style() const noexcept { return m_style.get(); }

    ~RenderNumberBox() override {
        invalidate_alive_token();
        if (m_input) {
            m_input->remove_recognizer(&m_spin_tap);
            m_input->set_touch_tap_exclude_predicate(nullptr);
            m_input->set_on_change(nullptr);
            m_input->on_pointer_enter = nullptr;
            m_input->on_pointer_exit = nullptr;
            m_input->on_pointer_hover = nullptr;
            m_input->on_pointer_scroll = nullptr;
            m_input->on_pointer_down = nullptr;
            m_input->on_pointer_up = nullptr;
            m_input->on_pointer_cancel = nullptr;
            m_input->on_focus = nullptr;
            m_input->on_key_event = nullptr;
            if (m_input->parent() == this) {
                remove_child(m_input.get());
            }
        }
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(double value,
                        double minimum,
                        double maximum,
                        double small_change,
                        double large_change,
                        int precision,
                        bool accepts_expression,
                        NumberBoxSpinButtonPlacementMode spin_mode,
                        const std::string& placeholder,
                        const std::string& header,
                        float width,
                        bool disabled,
                        Fn<void(double)> on_value_changed);

    void set_value(double v) { set_numeric_value(v); }
    void set_numeric_value(double v);

    void set_spin_button_placement(NumberBoxSpinButtonPlacementMode mode) {
        if (m_spin_mode != mode) {
            m_spin_mode = mode;
            update_input_padding();
            mark_needs_paint();
        }
    }

    void set_accepts_expression(bool accepts) noexcept {
        m_accepts_expression = accepts;
    }

    void set_disabled(bool disabled) {
        if (m_disabled != disabled) {
            m_disabled = disabled;
            sync_input_properties();
            update_input_padding();
            mark_needs_paint();
        }
    }

    [[nodiscard]] double value() const noexcept { return m_value; }
    [[nodiscard]] const std::string& display_text() const noexcept { return m_text; }
    [[nodiscard]] const std::shared_ptr<RenderTextBox>& input_box() const noexcept { return m_input; }
    void on_ime_commit(const std::string& utf8_text) {
        if (!m_disabled && m_input) m_input->on_ime_commit(utf8_text);
    }

    void step(double delta) {
        if (m_disabled) return;
        commit_text_if_editing();
        apply_new_value(m_value + delta, true);
    }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

private:
    using SpinPart = NumberBoxSpinPart;

    [[nodiscard]] Rect box_rect() const noexcept {
        if (m_metrics.box_rect.width() > 0.0f) return m_metrics.box_rect;
        float y = m_header.empty() ? 0.0f : 22.0f;
        return Rect::from_xywh(0.0f, y, size().x, std::max(28.0f, size().y - y));
    }

    [[nodiscard]] bool spin_buttons_visible() const noexcept {
        if (m_disabled || m_spin_mode == NumberBoxSpinButtonPlacementMode::Hidden) return false;
        if (m_spin_mode == NumberBoxSpinButtonPlacementMode::Compact) {
            return touch::InputModeTracker::is_touch_active() ||
                   (m_input && (m_input->state().is_hovered || m_input->state().is_focused));
        }
        return true;
    }

    [[nodiscard]] Rect up_button_rect() const noexcept {
        if (m_metrics.up_button_rect.width() > 0.0f) return m_metrics.up_button_rect;
        Rect b = box_rect();
        float half_h = std::floor((b.height() - 4.0f) * 0.5f);
        return Rect::from_xywh(b.max_x - 28.0f, b.min_y + 2.0f, 25.0f, half_h);
    }

    [[nodiscard]] Rect down_button_rect() const noexcept {
        if (m_metrics.down_button_rect.width() > 0.0f) return m_metrics.down_button_rect;
        Rect b = box_rect();
        float half_h = std::floor((b.height() - 4.0f) * 0.5f);
        return Rect::from_xywh(b.max_x - 28.0f, b.min_y + 2.0f + half_h, 25.0f, half_h);
    }

    [[nodiscard]] Rect input_local_up_rect() const noexcept {
        Rect r = up_button_rect();
        float oy = m_input ? m_input->offset().y : (m_header.empty() ? 0.0f : 22.0f);
        return Rect::from_xywh(r.min_x, r.min_y - oy, r.width(), r.height());
    }

    [[nodiscard]] Rect input_local_down_rect() const noexcept {
        Rect r = down_button_rect();
        float oy = m_input ? m_input->offset().y : (m_header.empty() ? 0.0f : 22.0f);
        return Rect::from_xywh(r.min_x, r.min_y - oy, r.width(), r.height());
    }

    [[nodiscard]] double clamp_and_round(double v) const noexcept {
        if (!std::isfinite(v)) v = m_minimum;
        v = std::clamp(v, m_minimum, m_maximum);
        double factor = std::pow(10.0, m_precision);
        double rounded = std::round(v * factor) / factor;
        return (std::abs(rounded) < 1e-12) ? 0.0 : rounded;
    }

    [[nodiscard]] std::string format_value(double v) const {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.*f", m_precision, v);
        return std::string(buf);
    }

    [[nodiscard]] std::string filter_numeric_text(const std::string& raw) const;

    void update_input_padding() {
        if (!m_input) return;
        float right_pad = spin_buttons_visible() ? 34.0f : 10.0f;
        m_input->apply_custom_overrides(
            std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
            32.0f, 4.0f, EdgeInsets{6.0f, right_pad, 6.0f, 10.0f}, 13.5f);
    }

    void sync_input_properties();

    void apply_new_value(double raw, bool fire_cb);

    void commit_text_if_editing();

    void setup_input_bridge();

    std::shared_ptr<RenderTextBox> m_input;
    TapGestureRecognizer m_spin_tap{nullptr};
    bool m_arena_spin_active{false};
    bool m_initialized{false};
    double m_value{0.0};
    double m_minimum{-1e9};
    double m_maximum{1e9};
    double m_small_change{1.0};
    double m_large_change{10.0};
    int m_precision{0};
    bool m_accepts_expression{true};
    NumberBoxSpinButtonPlacementMode m_spin_mode{NumberBoxSpinButtonPlacementMode::Inline};
    std::string m_placeholder;
    std::string m_header;
    float m_width{180.0f};
    bool m_disabled{false};
    Fn<void(double)> m_on_value_changed;

    std::string m_text{"0"};
    bool m_editing{false};
    SpinPart m_hover_spin{SpinPart::None};
    SpinPart m_press_spin{SpinPart::None};
    NumberBoxLayoutMetrics m_metrics{};
    std::unique_ptr<INumberBoxStyle> m_style;

public:
    void wrap_on_value_changed(Fn<void(double)> extra) {
        auto prev = std::move(m_on_value_changed);
        m_on_value_changed = [prev = std::move(prev), extra = std::move(extra)](double v) {
            if (extra) extra(v);
            if (prev) prev(v);
        };
    }
};

struct NumberBoxProps {
    double value{0.0};
    double minimum{-1e9};
    double maximum{1e9};
    double small_change{1.0};
    double large_change{10.0};
    int precision{0};
    bool precision_explicit{false};
    bool accepts_expression{true};
    NumberBoxSpinButtonPlacementMode spin_button_placement{NumberBoxSpinButtonPlacementMode::Inline};
    std::string placeholder{FrameworkStrings::current().enter_number_placeholder};
    std::string header{""};
    float width{180.0f};
    bool disabled{false};
    bool smooth_caret{true};
    Fn<void(double)> on_change{nullptr};
    std::function<std::unique_ptr<INumberBoxStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 NumberBox
class NumberBox : public FluentMixin<NumberBox, RenderNumberBox> {
public:
    NumberBox() = default;
    explicit NumberBox(double value) noexcept { m_props.value = value; }

    KTUI_FLUENT_PROP_NOEXCEPT(NumberBox, m_props.value, value, double) ///< 当前数值或单选项对应的整数值
    KTUI_FLUENT_PROP_NOEXCEPT(NumberBox, m_props.minimum, minimum, double) ///< 允许输入的最小数值
    KTUI_FLUENT_PROP_NOEXCEPT(NumberBox, m_props.maximum, maximum, double) ///< 允许输入或滑动的最大数值
    NumberBox& small_change(double step) & noexcept { ///< 点击微调按钮或方向键的步进增量（未显式设置 precision 时，小数步长自动推导精度）
        m_props.small_change = step;
        if (!m_props.precision_explicit && step > 0.0) {
            double frac = std::abs(step - std::round(step));
            if (frac > 1e-6) {
                int inferred = 0;
                double scaled = step;
                while (inferred < 6 && std::abs(scaled - std::round(scaled)) > 1e-6) {
                    scaled *= 10.0;
                    ++inferred;
                }
                m_props.precision = std::max(m_props.precision, inferred);
            }
        }
        return *this;
    }
    NumberBox&& small_change(double step) && noexcept {
        small_change(step);
        return std::move(*this);
    }
    KTUI_FLUENT_PROP_NOEXCEPT(NumberBox, m_props.large_change, large_change, double) ///< 翻页键（PageUp/PageDown）触发的大步进增量
    NumberBox& precision(int digits) & noexcept { ///< 数值显示保留的小数位数
        m_props.precision = digits;
        m_props.precision_explicit = true;
        return *this;
    }
    NumberBox&& precision(int digits) && noexcept {
        m_props.precision = digits;
        m_props.precision_explicit = true;
        return std::move(*this);
    }
    KTUI_FLUENT_PROP_NOEXCEPT(NumberBox, m_props.accepts_expression, accepts_expression, bool) ///< 是否允许输入四则运算表达式并在确认时自动求值
    KTUI_FLUENT_PROP_NOEXCEPT(NumberBox, m_props.spin_button_placement, spin_button_placement, NumberBoxSpinButtonPlacementMode) ///< 数值输入框上下微调按钮布局模式
    KTUI_FLUENT_PROP(NumberBox, m_props.placeholder, placeholder, std::string) ///< 输入为空时显示的占位提示文本
    KTUI_FLUENT_PROP(NumberBox, m_props.header, header, std::string) ///< 控件上方的标题文案或头部自定义控件
    KTUI_FLUENT_PROP_NOEXCEPT(NumberBox, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(NumberBox, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(NumberBox, m_props.smooth_caret, smooth_caret, bool) ///< 是否启用二阶弹簧平滑移动输入光标
    KTUI_FLUENT_PROP(NumberBox, m_props.on_change, on_change, Fn<void(double)>) ///< 值或选中状态发生变化时触发的回调

    NumberBox& range(double min_val, double max_val) & noexcept { ///< 同时设置最小值、最大值与步长
        m_props.minimum = min_val;
        m_props.maximum = max_val;
        return *this;
    }
    NumberBox&& range(double min_val, double max_val) && noexcept {
        m_props.minimum = min_val;
        m_props.maximum = max_val;
        return std::move(*this);
    }

    // 方式 1: 按样式类型直接替换 (例如 NumberBox().style<CustomNumberBoxStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, INumberBoxStyle>
    NumberBox& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<INumberBoxStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, INumberBoxStyle>
    NumberBox&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, INumberBoxStyle>
    NumberBox& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<INumberBoxStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, INumberBoxStyle>
    NumberBox&& style(StyleT&& proto) && {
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

    NumberBoxProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderNumberBox>& node, Property<double>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_numeric_value(prop.get());
    std::weak_ptr<RenderNumberBox> weak = node;
    bg.subscribe(prop, [weak, guard](double v) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_numeric_value(v);
        }
    });
    Property<double>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_value_changed([p, guard, alive](double v) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(v); }
        *guard = false;
    });
}

class NumberBoxWidget : public Widget {
public:
    explicit NumberBoxWidget(const NumberBoxProps& desc) : m_desc(desc) {}
    explicit NumberBoxWidget(NumberBoxProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~NumberBoxWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderNumberBox>();
        apply_style_to_node(node);
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto nb = std::static_pointer_cast<RenderNumberBox>(node)) {
            apply_style_to_node(nb);
            apply(nb);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderNumberBox>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    void apply(const std::shared_ptr<RenderNumberBox>& nb) const {
        nb->set_properties(
            m_desc.value, m_desc.minimum, m_desc.maximum,
            m_desc.small_change, m_desc.large_change, m_desc.precision,
            m_desc.accepts_expression, m_desc.spin_button_placement,
            m_desc.placeholder, m_desc.header, m_desc.width, m_desc.disabled,
            m_desc.on_change);
        if (nb->input_box()) nb->input_box()->set_smooth_caret(m_desc.smooth_caret);
    }

    NumberBoxProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline NumberBox::operator WidgetPtr() const& {
    return finalize_widget(make_widget<NumberBoxWidget>(m_props));
}
inline NumberBox::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<NumberBoxWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
