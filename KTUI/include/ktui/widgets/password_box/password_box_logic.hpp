#pragma once

#include "password_box_data.hpp"
#include "password_box_style.hpp"
#include "../textbox/textbox_logic.hpp"
#include "../common/fluent_icons.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

// WinUI 3 PasswordBox 渲染盒
// 直接组合复用真实 RenderTextBox 子节点，完整继承选区、撤销/重做、WinUI 3 文本选中样式与右键菜单，
// 并保持按住窥视眼睛按钮、安全禁复制与最大长度限制
class RenderPasswordBox : public RenderBox {
public:
    RenderPasswordBox() noexcept {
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
        if (m_password != clamped) {
            m_password = std::move(clamped);
            if (m_input) m_input->set_text(m_password);
            update_input_padding();
            mark_needs_paint();
        }
    }

    void set_reveal_mode(PasswordRevealMode mode) {
        if (m_reveal_mode != mode) {
            m_reveal_mode = mode;
            if (mode != PasswordRevealMode::Peek) m_peeking = false;
            sync_input_properties();
            update_input_padding();
            mark_needs_paint();
        }
    }

    void set_disabled(bool disabled) {
        if (m_disabled != disabled) {
            m_disabled = disabled;
            if (disabled) m_peeking = false;
            sync_input_properties();
            update_input_padding();
            mark_needs_paint();
        }
    }

    [[nodiscard]] const std::string& password() const noexcept { return m_password; }
    [[nodiscard]] const std::shared_ptr<RenderTextBox>& input_box() const noexcept { return m_input; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void on_ime_commit(const std::string& utf8_text) {
        if (!m_disabled && m_input) m_input->on_ime_commit(utf8_text);
    }
    [[nodiscard]] bool is_revealing() const noexcept {
        return m_reveal_mode == PasswordRevealMode::Visible ||
               (m_reveal_mode == PasswordRevealMode::Peek && m_peeking);
    }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

private:
    [[nodiscard]] Rect box_rect() const noexcept {
        float y = m_header.empty() ? 0.0f : 22.0f;
        return Rect::from_xywh(0.0f, y, size().x, std::max(28.0f, size().y - y));
    }

    [[nodiscard]] Rect eye_button_rect() const noexcept {
        Rect b = box_rect();
        return Rect::from_xywh(b.max_x - 30.0f, b.min_y + 3.0f, 26.0f, b.height() - 6.0f);
    }

    [[nodiscard]] Rect input_local_eye_rect() const noexcept {
        Vec2 s = m_input ? m_input->size() : Vec2{size().x, 32.0f};
        return Rect::from_xywh(s.x - 30.0f, 3.0f, 26.0f, std::max(0.0f, s.y - 6.0f));
    }

    [[nodiscard]] bool has_reveal_button() const noexcept {
        return !m_disabled && m_reveal_mode == PasswordRevealMode::Peek && !m_password.empty();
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
    std::string m_password;
    std::string m_placeholder;
    std::string m_header;
    PasswordRevealMode m_reveal_mode{PasswordRevealMode::Peek};
    size_t m_max_length{0};
    float m_width{240.0f};
    bool m_disabled{false};
    bool m_eye_hovered{false};
    bool m_peeking{false};
    Fn<void(const std::string&)> m_on_change;
    Fn<void(const std::string&)> m_on_submit;

public:
    void wrap_on_change(Fn<void(const std::string&)> extra) {
        auto prev = std::move(m_on_change);
        m_on_change = [prev = std::move(prev), extra = std::move(extra)](const std::string& v) {
            if (extra) extra(v);
            if (prev) prev(v);
        };
    }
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
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 PasswordBox
class PasswordBox : public FluentMixin<PasswordBox, RenderPasswordBox> {
public:
    PasswordBox() = default;
    explicit PasswordBox(std::string password) { m_props.password = std::move(password); }

    KTUI_FLUENT_PROP(PasswordBox, m_props.password, password, std::string)
    KTUI_FLUENT_PROP(PasswordBox, m_props.placeholder, placeholder, std::string)
    KTUI_FLUENT_PROP(PasswordBox, m_props.header, header, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(PasswordBox, m_props.reveal_mode, reveal_mode, PasswordRevealMode)
    KTUI_FLUENT_PROP_NOEXCEPT(PasswordBox, m_props.max_length, max_length, size_t)
    KTUI_FLUENT_PROP_NOEXCEPT(PasswordBox, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(PasswordBox, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(PasswordBox, m_props.smooth_caret, smooth_caret, bool)
    KTUI_FLUENT_PROP(PasswordBox, m_props.on_change, on_change, Fn<void(const std::string&)>)
    KTUI_FLUENT_PROP(PasswordBox, m_props.on_submit, on_submit, Fn<void(const std::string&)>)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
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
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto pb = std::static_pointer_cast<RenderPasswordBox>(node)) {
            apply(pb);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderPasswordBox>& pb) const {
        pb->set_properties(
            m_desc.password, m_desc.placeholder, m_desc.header,
            m_desc.reveal_mode, m_desc.max_length, m_desc.width, m_desc.disabled,
            m_desc.on_change, m_desc.on_submit);
        if (pb->input_box()) pb->input_box()->set_smooth_caret(m_desc.smooth_caret);
    }

    PasswordBoxProps m_desc;
};

inline PasswordBox::operator WidgetPtr() const& {
    return finalize_widget(make_widget<PasswordBoxWidget>(m_props));
}
inline PasswordBox::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<PasswordBoxWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
