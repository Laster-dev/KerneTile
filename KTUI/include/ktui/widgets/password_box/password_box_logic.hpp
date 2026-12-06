#pragma once

#include "password_box_data.hpp"
#include "password_box_style.hpp"
#include "../textbox/textbox_logic.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 PasswordBox 渲染盒 (RenderPasswordBox - Pure Logic Layer)
class RenderPasswordBox : public RenderBox, public StyleHost {
public:
    RenderPasswordBox() noexcept
        : m_style(StyleRegistry::create<IPasswordBoxStyle, FluentPasswordBoxStyle>()) {
        m_input = make_render_node<RenderTextBox>();
        m_input->set_is_password(true);
        m_input->set_show_reveal_button(false); // 由 PasswordBox 叠加绘制 Fluent 按住窥视按钮
        append_child(m_input.get());
        setup_input_bridge();
        sync_input_properties();
    }

    ~RenderPasswordBox() override {
        invalidate_alive_token();
        if (m_input) {
            m_input->remove_recognizer(&m_eye_tap);
            m_input->set_touch_tap_exclude_predicate(nullptr);
            m_input->set_on_change(nullptr);
            m_input->on_pointer_hover = nullptr;
            m_input->on_pointer_exit = nullptr;
            m_input->on_pointer_down = nullptr;
            m_input->on_pointer_up = nullptr;
            m_input->on_pointer_cancel = nullptr;
            m_input->on_focus = nullptr;
            if (m_input->parent() == this) {
                remove_child(m_input.get());
            }
        }
    }

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IPasswordBoxStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IPasswordBoxStyle, FluentPasswordBoxStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IPasswordBoxStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] const PasswordBoxData& data() const noexcept { return m_data; }

    void set_properties(const std::string& password,
                        const std::string& placeholder,
                        const std::string& header,
                        PasswordRevealMode reveal_mode,
                        size_t max_length,
                        float width,
                        bool disabled,
                        Fn<void(const std::string&)> on_change,
                        Fn<void(const std::string&)> on_submit);

    void set_password(const std::string& v) { set_password_value(v); }
    void set_password_value(const std::string& v) {
        std::string clamped = clamp_length(v);
        if (m_data.password != clamped) {
            m_data.password = std::move(clamped);
            if (m_input) m_input->set_text(m_data.password);
            update_input_padding();
            mark_needs_paint();
        }
    }

    void set_reveal_mode(PasswordRevealMode mode) {
        if (m_data.reveal_mode != mode) {
            m_data.reveal_mode = mode;
            if (mode != PasswordRevealMode::Peek) m_peeking = false;
            sync_input_properties();
            update_input_padding();
            mark_needs_paint();
        }
    }

    void set_disabled(bool disabled) {
        if (m_data.disabled != disabled) {
            m_data.disabled = disabled;
            if (disabled) m_peeking = false;
            sync_input_properties();
            update_input_padding();
            mark_needs_paint();
        }
    }

    [[nodiscard]] const std::string& password() const noexcept { return m_data.password; }
    [[nodiscard]] const std::shared_ptr<RenderTextBox>& input_box() const noexcept { return m_input; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void on_ime_commit(const std::string& utf8_text) {
        if (!m_data.disabled && m_input) m_input->on_ime_commit(utf8_text);
    }
    [[nodiscard]] bool is_revealing() const noexcept {
        return m_data.reveal_mode == PasswordRevealMode::Visible ||
               (m_data.reveal_mode == PasswordRevealMode::Peek && m_peeking);
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

    void wrap_on_change(Fn<void(const std::string&)> extra) {
        auto prev = std::move(m_on_change);
        m_on_change = [prev = std::move(prev), extra = std::move(extra)](const std::string& v) {
            if (extra) extra(v);
            if (prev) prev(v);
        };
    }

private:
    [[nodiscard]] Rect eye_button_rect() const noexcept {
        if (m_metrics.eye_button_rect.width() > 0.0f) {
            return m_metrics.eye_button_rect;
        }
        float y = m_data.header.empty() ? 0.0f : 22.0f;
        float h = std::max(28.0f, size().y - y);
        return Rect::from_xywh(size().x - 30.0f, y + 3.0f, 26.0f, std::max(0.0f, h - 6.0f));
    }

    [[nodiscard]] Rect input_local_eye_rect() const noexcept {
        Rect er = eye_button_rect();
        float oy = m_input ? m_input->offset().y : (m_data.header.empty() ? 0.0f : 22.0f);
        return Rect::from_xywh(er.min_x, er.min_y - oy, er.width(), er.height());
    }

    [[nodiscard]] bool has_reveal_button() const noexcept {
        return !m_data.disabled && m_data.reveal_mode == PasswordRevealMode::Peek && !m_data.password.empty();
    }

    [[nodiscard]] std::string clamp_length(const std::string& raw) const;

    void update_input_padding() {
        if (!m_input) return;
        float right_pad = has_reveal_button() ? 36.0f : 10.0f;
        m_input->apply_custom_overrides(
            std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
            32.0f, 4.0f, EdgeInsets{6.0f, right_pad, 6.0f, 10.0f}, 13.5f);
    }

    void sync_input_properties();
    void setup_input_bridge();

    std::shared_ptr<RenderTextBox> m_input;
    TapGestureRecognizer m_eye_tap{nullptr};
    bool m_arena_eye_active{false};
    PasswordBoxData m_data;
    PasswordBoxLayoutMetrics m_metrics{};
    bool m_eye_hovered{false};
    bool m_peeking{false};
    Fn<void(const std::string&)> m_on_change;
    Fn<void(const std::string&)> m_on_submit;
    std::unique_ptr<IPasswordBoxStyle> m_style;
};

struct PasswordBoxProps {
    std::string password{""};
    std::string placeholder{FrameworkStrings::current().enter_password_placeholder};
    std::string header{""};
    PasswordRevealMode reveal_mode{PasswordRevealMode::Peek};
    size_t max_length{0};
    float width{240.0f};
    bool disabled{false};
    bool smooth_caret{true};
    Fn<void(const std::string&)> on_change{nullptr};
    Fn<void(const std::string&)> on_submit{nullptr};
    std::function<std::unique_ptr<IPasswordBoxStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 PasswordBox
class PasswordBox : public FluentMixin<PasswordBox, RenderPasswordBox> {
public:
    PasswordBox() = default;
    explicit PasswordBox(std::string password) { m_props.password = std::move(password); }

    KTUI_FLUENT_PROP(PasswordBox, m_props.password, password, std::string) ///< 当前密码字符串
    KTUI_FLUENT_PROP(PasswordBox, m_props.placeholder, placeholder, std::string) ///< 输入为空时显示的占位提示文本
    KTUI_FLUENT_PROP(PasswordBox, m_props.header, header, std::string) ///< 控件上方的标题文案或头部自定义控件
    KTUI_FLUENT_PROP_NOEXCEPT(PasswordBox, m_props.reveal_mode, reveal_mode, PasswordRevealMode) ///< 密码明文揭示按钮交互模式（Peek / Hidden / Visible）
    KTUI_FLUENT_PROP_NOEXCEPT(PasswordBox, m_props.max_length, max_length, size_t) ///< 允许输入的最大字符数
    KTUI_FLUENT_PROP_NOEXCEPT(PasswordBox, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(PasswordBox, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(PasswordBox, m_props.smooth_caret, smooth_caret, bool) ///< 是否启用二阶弹簧平滑移动输入光标
    KTUI_FLUENT_PROP(PasswordBox, m_props.on_change, on_change, Fn<void(const std::string&)>) ///< 值或选中状态发生变化时触发的回调
    KTUI_FLUENT_PROP(PasswordBox, m_props.on_submit, on_submit, Fn<void(const std::string&)>) ///< 按下回车键提交输入时触发的回调

    // 方式 1: 按样式类型直接替换 (例如 PasswordBox().style<CustomPasswordBoxStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, IPasswordBoxStyle>
    PasswordBox& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IPasswordBoxStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, IPasswordBoxStyle>
    PasswordBox&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IPasswordBoxStyle>
    PasswordBox& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<IPasswordBoxStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IPasswordBoxStyle>
    PasswordBox&& style(StyleT&& proto) && {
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

    PasswordBoxProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderPasswordBox>& node, Property<std::string>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_password_value(prop.get());
    std::weak_ptr<RenderPasswordBox> weak = node;
    bg.subscribe(prop, [weak, guard](const std::string& v) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_password_value(v);
        }
    });
    Property<std::string>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_change([p, guard, alive](const std::string& v) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(v); }
        *guard = false;
    });
}

class PasswordBoxWidget : public Widget {
public:
    explicit PasswordBoxWidget(const PasswordBoxProps& desc) : m_desc(desc) {}
    explicit PasswordBoxWidget(PasswordBoxProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~PasswordBoxWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderPasswordBox>();
        apply_style_to_node(node);
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto pb = std::static_pointer_cast<RenderPasswordBox>(node)) {
            apply_style_to_node(pb);
            apply(pb);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderPasswordBox>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    void apply(const std::shared_ptr<RenderPasswordBox>& pb) const {
        pb->set_properties(
            m_desc.password, m_desc.placeholder, m_desc.header,
            m_desc.reveal_mode, m_desc.max_length, m_desc.width, m_desc.disabled,
            m_desc.on_change, m_desc.on_submit);
        if (pb->input_box()) pb->input_box()->set_smooth_caret(m_desc.smooth_caret);
    }

    PasswordBoxProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline PasswordBox::operator WidgetPtr() const& {
    return finalize_widget(make_widget<PasswordBoxWidget>(m_props));
}
inline PasswordBox::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<PasswordBoxWidget>(std::move(m_props)));
}

} // namespace ktui
