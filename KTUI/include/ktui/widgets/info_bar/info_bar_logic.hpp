#pragma once

#include "info_bar_data.hpp"
#include "info_bar_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 内联状态提示条渲染盒 (RenderInfoBar - Logic Layer)
class RenderInfoBar : public RenderBox {
public:
    RenderInfoBar() noexcept
        : m_style(StyleRegistry::create<IInfoBarStyle, FluentInfoBarStyle>()) {
        setup_behavior();
    }

    ~RenderInfoBar() override = default;

    void set_style(std::unique_ptr<IInfoBarStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IInfoBarStyle, FluentInfoBarStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IInfoBarStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] bool is_open() const noexcept { return m_data.is_open; }
    [[nodiscard]] bool is_closable() const noexcept { return m_data.is_closable; }
    [[nodiscard]] InfoBarSeverity severity() const noexcept { return m_data.severity; }

    void set_data(const InfoBarData& data);

    void set_open(bool open) {
        if (m_data.is_open != open) {
            m_data.is_open = open;
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void set_severity(InfoBarSeverity sev) {
        if (m_data.severity != sev) {
            m_data.severity = sev;
            mark_needs_paint();
        }
    }

    void set_is_closable(bool closable) {
        if (m_data.is_closable != closable) {
            m_data.is_closable = closable;
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void set_title(std::string title) {
        if (m_data.title != title) {
            m_data.title = std::move(title);
            mark_needs_paint();
        }
    }

    void set_message(std::string msg) {
        if (m_data.message != msg) {
            m_data.message = std::move(msg);
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

    void wrap_on_close(Fn<void()> extra) {
        auto prev = std::move(m_data.on_close);
        m_data.on_close = [prev = std::move(prev), extra = std::move(extra)]() {
            if (extra) extra();
            if (prev) prev();
        };
    }

private:
    void setup_behavior();

    std::unique_ptr<IInfoBarStyle> m_style;
    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};

    InfoBarData m_data;
    InfoBarHitRegions m_hits{};
    bool m_close_hovered{false};
    bool m_action_hovered{false};
};

struct InfoBarProps {
    std::string title{""};
    std::string message{""};
    InfoBarSeverity severity{InfoBarSeverity::Informational};
    bool is_open{true};
    bool is_closable{true};
    std::string action_text{""};
    Fn<void()> on_action{nullptr};
    Fn<void()> on_close{nullptr};
    StyleFactory<IInfoBarStyle> style_factory{};
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 InfoBar 控件
class InfoBar : public FluentMixin<InfoBar, RenderInfoBar> {
public:
    InfoBar() = default;
    explicit InfoBar(std::string message) { m_props.message = std::move(message); }

    KTUI_FLUENT_PROP(InfoBar, m_props.title, title, std::string) ///< 主标题文案
    KTUI_FLUENT_PROP(InfoBar, m_props.message, message, std::string) ///< 提示横幅或通知的主体消息内容
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBar, m_props.severity, severity, InfoBarSeverity) ///< 语义严重程度级别（信息 / 成功 / 警告 / 错误）
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBar, m_props.is_open, is_open, bool) ///< 当前是否处于打开/显示状态
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBar, m_props.is_open, open, bool) ///< 是否处于展开/打开状态
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBar, m_props.is_closable, is_closable, bool) ///< 是否显示右侧关闭（×）按钮
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBar, m_props.is_closable, closable, bool) ///< 是否允许关闭
    KTUI_FLUENT_PROP(InfoBar, m_props.action_text, action_text, std::string) ///< 内嵌操作按钮文本
    KTUI_FLUENT_PROP(InfoBar, m_props.on_action, on_action, Fn<void()>) ///< 点击操作按钮时触发的回调
    KTUI_FLUENT_PROP(InfoBar, m_props.on_close, on_close, Fn<void()>) ///< 点击关闭按钮时触发的回调

    template <typename ConcreteStyle>
        requires std::is_base_of_v<IInfoBarStyle, ConcreteStyle>
    InfoBar& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IInfoBarStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IInfoBarStyle, ConcreteStyle>
    InfoBar&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<IInfoBarStyle, std::decay_t<ConcreteStyle>>
    InfoBar& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<IInfoBarStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IInfoBarStyle, std::decay_t<ConcreteStyle>>
    InfoBar&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template <typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char tag = 0;
        return reinterpret_cast<uintptr_t>(&tag);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> seq{1};
        return (seq.fetch_add(1, std::memory_order_relaxed) << 1) | uintptr_t{1};
    }

    InfoBarProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderInfoBar>& node, Property<bool>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_open(prop.get());
    std::weak_ptr<RenderInfoBar> weak = node;
    bg.subscribe(prop, [weak, guard](bool open) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_open(open);
        }
    });
    Property<bool>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_close([p, guard, alive]() {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(false); }
        *guard = false;
    });
}

class InfoBarWidget : public Widget {
public:
    explicit InfoBarWidget(const InfoBarProps& desc) : m_desc(desc) {}
    explicit InfoBarWidget(InfoBarProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~InfoBarWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderInfoBar>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto ib = std::static_pointer_cast<RenderInfoBar>(node)) {
            if (m_desc.style_factory && m_applied_style_tag != m_desc.style_tag) {
                ib->set_style(m_desc.style_factory());
                m_applied_style_tag = m_desc.style_tag;
            }
            apply(ib);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderInfoBar>& node) {
        InfoBarData d;
        d.title = m_desc.title;
        d.message = m_desc.message;
        d.severity = m_desc.severity;
        d.is_open = has_bindings() ? node->is_open() : m_desc.is_open;
        d.is_closable = m_desc.is_closable;
        d.action_text = m_desc.action_text;
        d.on_action = m_desc.on_action;
        d.on_close = m_desc.on_close;
        node->set_data(d);
    }

    InfoBarProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline InfoBar::operator WidgetPtr() const& {
    return finalize_widget(make_widget<InfoBarWidget>(m_props));
}
inline InfoBar::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<InfoBarWidget>(std::move(m_props)));
}

} // namespace ktui
