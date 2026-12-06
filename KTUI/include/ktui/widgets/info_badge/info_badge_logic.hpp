#pragma once

#include "info_badge_data.hpp"
#include "info_badge_style.hpp"
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 InfoBadge 状态角标渲染盒 (Logic Layer)
class RenderInfoBadge : public RenderBox {
public:
    RenderInfoBadge() noexcept
        : m_style(StyleRegistry::create<IInfoBadgeStyle, FluentInfoBadgeStyle>()) {}
    ~RenderInfoBadge() override = default;

    void set_style(std::unique_ptr<IInfoBadgeStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IInfoBadgeStyle, FluentInfoBadgeStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IInfoBadgeStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(int value,
                        InfoBadgeSeverity severity,
                        std::string svg_path,
                        int max_value) {
        const int clamped_max = std::max(1, max_value);
        if (m_data.value != value || m_data.severity != severity ||
            m_data.svg_path != svg_path || m_data.max_value != clamped_max) {
            m_data.value = value;
            m_data.severity = severity;
            m_data.svg_path = std::move(svg_path);
            m_data.max_value = clamped_max;
            mark_needs_layout();
        }
    }

    void set_value(int v) {
        if (m_data.value != v) {
            m_data.value = v;
            mark_needs_layout();
        }
    }

    void set_severity(InfoBadgeSeverity sev) {
        if (m_data.severity != sev) {
            m_data.severity = sev;
            mark_needs_paint();
        }
    }

    void set_max_value(int max_v) {
        const int clamped = std::max(1, max_v);
        if (m_data.max_value != clamped) {
            m_data.max_value = clamped;
            mark_needs_layout();
        }
    }

    [[nodiscard]] int value() const noexcept { return m_data.value; }
    [[nodiscard]] std::string formatted_text() const { return m_data.formatted_text(); }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

private:
    std::unique_ptr<IInfoBadgeStyle> m_style;
    InfoBadgeData m_data{};
};

struct InfoBadgeProps {
    int value{-1};
    InfoBadgeSeverity severity{InfoBadgeSeverity::Attention};
    std::string svg_path;
    int max_value{99};
    StyleFactory<IInfoBadgeStyle> style_factory{};
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 InfoBadge
class InfoBadge : public FluentMixin<InfoBadge, RenderInfoBadge> {
public:
    InfoBadge() = default;
    explicit InfoBadge(int value) noexcept { m_props.value = value; }

    KTUI_FLUENT_PROP_NOEXCEPT(InfoBadge, m_props.value, value, int) ///< 当前数值或单选项对应的整数值
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBadge, m_props.severity, severity, InfoBadgeSeverity) ///< 语义严重程度级别（信息 / 成功 / 警告 / 错误）
    KTUI_FLUENT_PROP(InfoBadge, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP_NOEXCEPT(InfoBadge, m_props.max_value, max_value, int) ///< 数值上限或角标溢出显示阈值（如 99+）

    template <typename ConcreteStyle>
        requires std::is_base_of_v<IInfoBadgeStyle, ConcreteStyle>
    InfoBadge& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IInfoBadgeStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IInfoBadgeStyle, ConcreteStyle>
    InfoBadge&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<IInfoBadgeStyle, std::decay_t<ConcreteStyle>>
    InfoBadge& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<IInfoBadgeStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IInfoBadgeStyle, std::decay_t<ConcreteStyle>>
    InfoBadge&& style(ConcreteStyle&& prototype) && {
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

    InfoBadgeProps m_props;
};

class InfoBadgeWidget : public Widget {
public:
    explicit InfoBadgeWidget(const InfoBadgeProps& desc) : m_desc(desc) {}
    explicit InfoBadgeWidget(InfoBadgeProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~InfoBadgeWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderInfoBadge>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
        node->set_properties(m_desc.value, m_desc.severity, m_desc.svg_path, m_desc.max_value);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderInfoBadge>(node)) {
            if (m_desc.style_factory && m_applied_style_tag != m_desc.style_tag) {
                n->set_style(m_desc.style_factory());
                m_applied_style_tag = m_desc.style_tag;
            }
            n->set_properties(m_desc.value, m_desc.severity, m_desc.svg_path, m_desc.max_value);
        }
        apply_bindings(node);
    }

private:
    InfoBadgeProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline InfoBadge::operator WidgetPtr() const& {
    return finalize_widget(make_widget<InfoBadgeWidget>(m_props));
}
inline InfoBadge::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<InfoBadgeWidget>(std::move(m_props)));
}

} // namespace ktui
