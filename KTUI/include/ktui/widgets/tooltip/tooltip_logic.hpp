#pragma once

#include "tooltip_data.hpp"
#include "tooltip_style.hpp"
#include "../common/fluent_chrome.hpp"
#include <ktui/animation/frame_clock.hpp>
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {


// WinUI 3 ToolTip 悬浮提示浮层 (无交互穿透，120ms 平滑淡入，4px 圆角 + 柔和投影)
class RenderTooltipPopup : public RenderBox {
public:
    explicit RenderTooltipPopup(std::string text)
        : m_text(std::move(text)) {
        cursor_shape = CursorShape::Arrow;
    }

    ~RenderTooltipPopup() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] Vec2 compute_ideal_size() const {
        if (m_text.empty()) return Vec2{0.0f, 0.0f};
        constexpr float kMaxContentW = 300.0f;
        const auto lines = TextMeasure::wrap_lines(m_text, kFontSize, kMaxContentW);
        if (lines.size() <= 1u) {
            Vec2 ts = TextMeasure::measure(m_text, kFontSize);
            float w = std::clamp(std::ceil(ts.x + 20.0f), 32.0f, 320.0f);
            float h = std::max(26.0f, std::ceil(ts.y + 10.0f));
            return Vec2{w, h};
        }
        float max_line_w = 0.0f;
        float single_h = 15.0f;
        for (const auto& line : lines) {
            Vec2 ls = TextMeasure::measure(line, kFontSize);
            max_line_w = std::max(max_line_w, ls.x);
            single_h = std::max(single_h, ls.y);
        }
        const float line_h = std::max(16.0f, std::ceil(single_h * 1.15f));
        float w = std::clamp(std::ceil(max_line_w + 20.0f), 32.0f, 320.0f);
        float h = std::max(26.0f, std::ceil(static_cast<float>(lines.size()) * line_h + 10.0f));
        return Vec2{w, h};
    }

    bool hit_test(HitTestResult&, PointF) override {
        // ToolTip 绝不拦截鼠标或触控事件
        return false;
    }

    bool hit_test_touch(HitTestResult&, PointF) override {
        return false;
    }

    void perform_layout() override {
        set_size(compute_ideal_size());
    }

    void set_text(std::string text) {
        if (m_text != text) {
            m_text = std::move(text);
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void paint(PaintContext& ctx) override;

private:
    static constexpr float kFontSize = 12.0f;
    std::string m_text;
    FluentPopupSurface m_surface;
};

// WinUI 3 Tooltip 容器 (悬停 400ms 自动弹出，移出/点击/卸载自动关闭)
class RenderTooltipArea : public RenderBox {
public:
    RenderTooltipArea() noexcept {
        setup_behavior();
    }

    ~RenderTooltipArea() override {
        invalidate_alive_token();
        dismiss();
        if (m_child && m_child->parent() == this) {
            remove_child(m_child.get());
        }
    }

    void set_properties(std::string text, float delay_sec) {
        set_text(std::move(text));
        m_delay_sec = std::clamp(delay_sec, 0.05f, 3.0f);
    }

    void set_text(std::string text) {
        if (m_text != text) {
            m_text = std::move(text);
            if (m_text.empty()) dismiss();
            else sync_open_tooltip();
        }
    }

    void set_delay_sec(float delay_sec) {
        m_delay_sec = std::clamp(delay_sec, 0.05f, 3.0f);
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_child == child) return;
        if (m_child && m_child->parent() == this) remove_child(m_child.get());
        m_child = std::move(child);
        if (m_child) append_child(m_child.get());
        mark_needs_layout();
    }

    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child; }
    [[nodiscard]] const std::string& text() const noexcept { return m_text; }
    [[nodiscard]] bool is_tooltip_open() const noexcept { return m_popup_handle.is_open(); }

    void on_unmounted() override {
        dismiss();
        RenderBox::on_unmounted();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void perform_layout() override {
        if (m_child) {
            m_child->layout(m_constraints, true);
            m_child->set_offset(Vec2{0.0f, 0.0f});
            set_size(m_child->size());
        } else {
            set_size(m_constraints.constrain(Vec2{0.0f, 0.0f}));
        }
    }

    void paint(PaintContext& ctx) override;

    void dismiss() {
        m_hovered = false;
        m_touch_pressing = false;
        m_popup_handle.close();
    }

    void set_popup_mode(PopupPresentationMode mode) noexcept { m_popup_mode = mode; }
    [[nodiscard]] PopupPresentationMode popup_mode() const noexcept { return m_popup_mode; }

private:
    void show_tooltip();
    void sync_open_tooltip();

    void setup_behavior();

    std::shared_ptr<RenderBox> m_child;
    std::string m_text;
    float m_delay_sec{0.40f};
    bool m_hovered{false};
    bool m_touch_pressing{false};
    PointF m_touch_down_pos{};
    double m_hover_start_sec{0.0};
    LongPressGestureRecognizer m_touch_long_press;
    PopupHandle m_popup_handle;
    std::weak_ptr<RenderTooltipPopup> m_popup;
    PopupPresentationMode m_popup_mode{PopupPresentationMode::Auto};
};

struct TooltipProps {
    std::string text{""};
    float delay_sec{0.40f};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};
    WidgetPtr child{nullptr};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 Tooltip 包装器
class Tooltip : public FluentMixin<Tooltip, RenderTooltipArea> {
public:
    Tooltip() = default;
    explicit Tooltip(WidgetPtr child) { m_props.child = std::move(child); }
    Tooltip(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }
    Tooltip(std::string text, WidgetPtr child) {
        m_props.text = std::move(text);
        m_props.child = std::move(child);
    }

    KTUI_FLUENT_PROP(Tooltip, m_props.text, text, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Tooltip, m_props.delay_sec, delay_sec, float)
    KTUI_FLUENT_PROP(Tooltip, m_props.child, child, WidgetPtr)
    KTUI_FLUENT_PROP_NOEXCEPT(Tooltip, m_props.popup_mode, popup_mode, PopupPresentationMode)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    TooltipProps m_props;
};

class TooltipWidget : public Widget {
public:
    explicit TooltipWidget(const TooltipProps& desc) : m_desc(desc) {}
    explicit TooltipWidget(TooltipProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~TooltipWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderTooltipArea>();
        node->set_properties(m_desc.text, m_desc.delay_sec);
        node->set_popup_mode(m_desc.popup_mode);
        if (m_desc.child) {
            auto cb = m_desc.child->create_render_node();
            m_desc.child->set_render_node(cb);
            node->set_child_box(std::move(cb));
        }
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderTooltipArea>(node)) {
            n->set_properties(m_desc.text, m_desc.delay_sec);
            n->set_popup_mode(m_desc.popup_mode);
            if (m_desc.child) {
                if (n->child_box()) m_desc.child->update_render_node(n->child_box());
                else {
                    auto cb = m_desc.child->create_render_node();
                    m_desc.child->set_render_node(cb);
                    n->set_child_box(std::move(cb));
                }
            } else if (n->child_box()) {
                n->set_child_box(nullptr);
            }
        }
        apply_bindings(node);
    }

private:
    TooltipProps m_desc;
};

inline Tooltip::operator WidgetPtr() const& {
    return finalize_widget(make_widget<TooltipWidget>(m_props));
}
inline Tooltip::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<TooltipWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
