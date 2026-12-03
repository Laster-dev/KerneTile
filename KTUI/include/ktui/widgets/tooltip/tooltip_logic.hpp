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
        Vec2 ts = TextMeasure::measure(m_text, kFontSize);
        float w = std::clamp(std::ceil(ts.x + 20.0f), 32.0f, 320.0f);
        float h = std::max(26.0f, std::ceil(ts.y + 10.0f));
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
        dismiss();
        if (m_child && m_child->parent() == this) {
            remove_child(m_child.get());
        }
    }

    void set_properties(std::string text, float delay_sec) {
        if (m_text != text) {
            m_text = std::move(text);
            if (m_text.empty()) dismiss();
        }
        m_delay_sec = std::clamp(delay_sec, 0.05f, 3.0f);
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_child == child) return;
        if (m_child && m_child->parent() == this) remove_child(m_child.get());
        m_child = std::move(child);
        if (m_child) append_child(m_child.get());
        mark_needs_layout();
    }

    [[nodiscard]] const std::string& text() const noexcept { return m_text; }
    [[nodiscard]] bool is_tooltip_open() const noexcept { return m_popup_handle.is_open(); }

    void on_unmounted() override {
        dismiss();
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
    PopupPresentationMode m_popup_mode{PopupPresentationMode::Auto};
};

// C++20 指定初始化器声明式 WinUI 3 Tooltip 包装器
struct Tooltip : BindableMixin<Tooltip, RenderTooltipArea> {
    std::string text{""};
    float delay_sec{0.40f};
    WidgetPtr child{nullptr};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};

    operator WidgetPtr() const&;

    operator WidgetPtr() &&;
};

class TooltipWidget : public Widget {
public:
    explicit TooltipWidget(const Tooltip& desc) : m_desc(desc) {}
    explicit TooltipWidget(Tooltip&& desc) noexcept : m_desc(std::move(desc)) {}
    ~TooltipWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderTooltipArea>();
        node->set_properties(m_desc.text, m_desc.delay_sec);
        node->set_popup_mode(m_desc.popup_mode);
        if (m_desc.child) node->set_child_box(m_desc.child->create_render_node());
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderTooltipArea>(node)) {
            n->set_properties(m_desc.text, m_desc.delay_sec);
            n->set_popup_mode(m_desc.popup_mode);
        }
    }

private:
    Tooltip m_desc;
};

inline Tooltip::operator WidgetPtr() const& {
    return make_widget<TooltipWidget>(*this);
}
inline Tooltip::operator WidgetPtr() && {
    return make_widget<TooltipWidget>(std::move(*this));
}
} // namespace ktui
 // namespace ktui
