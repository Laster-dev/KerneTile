#pragma once

#include "info_bar_data.hpp"
#include "info_bar_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

// WinUI 3 内联状态提示条渲染盒 (RenderInfoBar)
class RenderInfoBar : public RenderBox {
public:
    RenderInfoBar() noexcept {
        setup_behavior();
    }

    ~RenderInfoBar() override = default;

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

    void perform_layout() override {
        if (!m_data.is_open) {
            set_size(Vec2{0.0f, 0.0f});
            return;
        }
        float w = m_constraints.constrain_width(
            std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 420.0f);
        float h = m_constraints.constrain_height(48.0f);
        set_size(Vec2{w, h});
    }

    void paint(PaintContext& ctx) override;

private:
    static const char* severity_svg_path(InfoBarSeverity sev) noexcept;

    void resolve_colors(const Theme& theme, Color& bg, Color& border,
                        Color& icon_col, Color& text_col, Color& msg_col) const noexcept;

    void setup_behavior();

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};

    InfoBarData m_data;
    Rect m_close_rect;
    Rect m_action_rect;
    bool m_close_hovered{false};
    bool m_action_hovered{false};

public:
    void wrap_on_close(Fn<void()> extra) {
        auto prev = std::move(m_data.on_close);
        m_data.on_close = [prev = std::move(prev), extra = std::move(extra)]() {
            if (extra) extra();
            if (prev) prev();
        };
    }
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
};

// SwiftUI / Flutter 风格流式链式 InfoBar 控件
class InfoBar : public FluentMixin<InfoBar, RenderInfoBar> {
public:
    InfoBar() = default;
    explicit InfoBar(std::string message) { m_props.message = std::move(message); }

    KTUI_FLUENT_PROP(InfoBar, m_props.title, title, std::string)
    KTUI_FLUENT_PROP(InfoBar, m_props.message, message, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBar, m_props.severity, severity, InfoBarSeverity)
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBar, m_props.is_open, is_open, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBar, m_props.is_open, open, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBar, m_props.is_closable, is_closable, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBar, m_props.is_closable, closable, bool)
    KTUI_FLUENT_PROP(InfoBar, m_props.action_text, action_text, std::string)
    KTUI_FLUENT_PROP(InfoBar, m_props.on_action, on_action, Fn<void()>)
    KTUI_FLUENT_PROP(InfoBar, m_props.on_close, on_close, Fn<void()>)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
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
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto ib = std::static_pointer_cast<RenderInfoBar>(node)) {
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
};

inline InfoBar::operator WidgetPtr() const& {
    return finalize_widget(make_widget<InfoBarWidget>(m_props));
}
inline InfoBar::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<InfoBarWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
