#pragma once

#include "tooltip_data.hpp"
#include "tooltip_style.hpp"
#include <ktui/animation/frame_clock.hpp>
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 ToolTip 悬浮提示浮层 (RenderTooltipPopup - Pure Logic Layer)
class RenderTooltipPopup : public RenderBox, public StyleHost {
public:
    explicit RenderTooltipPopup(std::string text)
        : m_style(StyleRegistry::create<ITooltipStyle, FluentTooltipStyle>()) {
        m_data.text = std::move(text);
        cursor_shape = CursorShape::Arrow;
    }

    ~RenderTooltipPopup() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<ITooltipStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<ITooltipStyle, FluentTooltipStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ITooltipStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] const TooltipData& data() const noexcept { return m_data; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] Vec2 compute_ideal_size() const {
        const Theme& theme = ThemeContext::current();
        if (m_style) {
            return m_style->measure(m_data, theme);
        }
        return Vec2{0.0f, 0.0f};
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
        if (m_data.text != text) {
            m_data.text = std::move(text);
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void paint(PaintContext& ctx) override;

private:
    TooltipData m_data;
    TooltipInteractiveState m_state;
    std::unique_ptr<ITooltipStyle> m_style;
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

    void set_style_factory(std::function<std::unique_ptr<ITooltipStyle>()> factory) {
        m_style_factory = std::move(factory);
        if (auto popup = m_popup.lock()) {
            popup->set_style(m_style_factory ? m_style_factory() : nullptr);
        }
    }

    [[nodiscard]] const std::function<std::unique_ptr<ITooltipStyle>()>& style_factory() const noexcept {
        return m_style_factory;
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
    std::function<std::unique_ptr<ITooltipStyle>()> m_style_factory;
};

struct TooltipProps {
    std::string text{""};
    float delay_sec{0.40f};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};
    WidgetPtr child{nullptr};
    std::function<std::unique_ptr<ITooltipStyle>()> style_factory;
    uintptr_t style_tag{0};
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

    KTUI_FLUENT_PROP(Tooltip, m_props.text, text, std::string) ///< 显示或编辑的文本内容
    KTUI_FLUENT_PROP_NOEXCEPT(Tooltip, m_props.delay_sec, delay_sec, float) ///< 悬停弹出提示的延迟时间（秒）
    KTUI_FLUENT_PROP(Tooltip, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件
    KTUI_FLUENT_PROP_NOEXCEPT(Tooltip, m_props.popup_mode, popup_mode, PopupPresentationMode) ///< 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口）

    // 方式 1: 按样式类型直接替换 (例如 Tooltip("提示", child).style<MaterialTooltipStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, ITooltipStyle>
    Tooltip& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ITooltipStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, ITooltipStyle>
    Tooltip&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, ITooltipStyle>
    Tooltip& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<ITooltipStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, ITooltipStyle>
    Tooltip&& style(StyleT&& proto) && {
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

    TooltipProps m_props;
};

class TooltipWidget : public Widget {
public:
    explicit TooltipWidget(const TooltipProps& desc) : m_desc(desc) {}
    explicit TooltipWidget(TooltipProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~TooltipWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderTooltipArea>();
        apply_style_to_node(node);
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
            apply_style_to_node(n);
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
    void apply_style_to_node(const std::shared_ptr<RenderTooltipArea>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style_factory(m_desc.style_factory);
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    TooltipProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline Tooltip::operator WidgetPtr() const& {
    return finalize_widget(make_widget<TooltipWidget>(m_props));
}
inline Tooltip::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<TooltipWidget>(std::move(m_props)));
}

} // namespace ktui
