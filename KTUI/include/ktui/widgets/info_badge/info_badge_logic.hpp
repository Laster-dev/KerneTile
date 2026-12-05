#pragma once

#include "info_badge_data.hpp"
#include "info_badge_style.hpp"
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

// WinUI 3 InfoBadge 状态角标渲染盒 (支持数字 99+、圆点、图标三形态与 5 种语义色)
class RenderInfoBadge : public RenderBox {
public:
    RenderInfoBadge() noexcept = default;
    ~RenderInfoBadge() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(int value,
                        InfoBadgeSeverity severity,
                        std::string svg_path,
                        int max_value) {
        if (m_value != value || m_severity != severity || m_svg_path != svg_path || m_max_value != max_value) {
            m_value = value;
            m_severity = severity;
            m_svg_path = std::move(svg_path);
            m_max_value = std::max(1, max_value);
            mark_needs_layout();
        }
    }

    void set_value(int v) {
        if (m_value != v) {
            m_value = v;
            mark_needs_layout();
        }
    }

    void set_severity(InfoBadgeSeverity sev) {
        if (m_severity != sev) {
            m_severity = sev;
            mark_needs_paint();
        }
    }

    void set_max_value(int max_v) {
        const int clamped = std::max(1, max_v);
        if (m_max_value != clamped) {
            m_max_value = clamped;
            mark_needs_layout();
        }
    }

    [[nodiscard]] int value() const noexcept { return m_value; }

    [[nodiscard]] std::string formatted_text() const {
        if (m_value < 0) return {};
        if (m_value > m_max_value) return std::to_string(m_max_value) + "+";
        return std::to_string(m_value);
    }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

private:
    Color resolve_bg(const Theme& theme) const noexcept;

    int m_value{-1}; // < 0 表示圆点或图标模式
    InfoBadgeSeverity m_severity{InfoBadgeSeverity::Attention};
    std::string m_svg_path;
    int m_max_value{99};
};

struct InfoBadgeProps {
    int value{-1};
    InfoBadgeSeverity severity{InfoBadgeSeverity::Attention};
    std::string svg_path;
    int max_value{99};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 InfoBadge
class InfoBadge : public FluentMixin<InfoBadge, RenderInfoBadge> {
public:
    InfoBadge() = default;
    explicit InfoBadge(int value) noexcept { m_props.value = value; }

    KTUI_FLUENT_PROP_NOEXCEPT(InfoBadge, m_props.value, value, int)
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBadge, m_props.severity, severity, InfoBadgeSeverity)
    KTUI_FLUENT_PROP(InfoBadge, m_props.svg_path, svg_path, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBadge, m_props.max_value, max_value, int)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    InfoBadgeProps m_props;
};

class InfoBadgeWidget : public Widget {
public:
    explicit InfoBadgeWidget(const InfoBadgeProps& desc) : m_desc(desc) {}
    explicit InfoBadgeWidget(InfoBadgeProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~InfoBadgeWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderInfoBadge>();
        node->set_properties(m_desc.value, m_desc.severity, m_desc.svg_path, m_desc.max_value);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderInfoBadge>(node)) {
            n->set_properties(m_desc.value, m_desc.severity, m_desc.svg_path, m_desc.max_value);
        }
        apply_bindings(node);
    }

private:
    InfoBadgeProps m_desc;
};

inline InfoBadge::operator WidgetPtr() const& {
    return finalize_widget(make_widget<InfoBadgeWidget>(m_props));
}
inline InfoBadge::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<InfoBadgeWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
