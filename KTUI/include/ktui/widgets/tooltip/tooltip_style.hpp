#pragma once

#include "tooltip_data.hpp"
#include "../common/fluent_chrome.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>

namespace ktui {

// Tooltip 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedTooltipStyle {
    Color background{Color::transparent()};
    Color surface{Color::transparent()};
    Color border{Color::transparent()};
    Color text_primary{Color::white()};
    Color text_secondary{Color::white()};
    Color accent{Color::transparent()};
    Color hover_overlay{Color::transparent()};
    Color active_overlay{Color::transparent()};
    Color focus_ring{Color::transparent()};
    float corner_radius{4.0f};
    float font_size{13.0f};
    EdgeInsets padding{EdgeInsets(4.0f, 8.0f)};
};

// Tooltip 主题样式解析器 (Style Layer)
class TooltipStyleResolver {
public:
    [[nodiscard]] static ResolvedTooltipStyle resolve(const Theme& theme) noexcept;
};

// =========================================================================
// Tooltip 样式抽象接口 (Tooltip Pluggable Style Interface)
// =========================================================================
class ITooltipStyle {
public:
    virtual ~ITooltipStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<ITooltipStyle> clone() const = 0;

    [[nodiscard]] virtual Vec2 measure(const TooltipData& data,
                                       const Theme& theme) const = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const TooltipData& data,
                       const TooltipInteractiveState& state,
                       const Theme& theme,
                       StyleHost& host) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 Tooltip 样式 (FluentTooltipStyle)
// =========================================================================
class FluentTooltipStyle : public ITooltipStyle {
public:
    FluentTooltipStyle() = default;
    ~FluentTooltipStyle() override = default;

    [[nodiscard]] std::unique_ptr<ITooltipStyle> clone() const override {
        return std::make_unique<FluentTooltipStyle>();
    }

    [[nodiscard]] Vec2 measure(const TooltipData& data,
                               const Theme& theme) const override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const TooltipData& data,
               const TooltipInteractiveState& state,
               const Theme& theme,
               StyleHost& host) override;

private:
    static constexpr float kFontSize = 12.0f;
    FluentPopupSurface m_surface;
};

} // namespace ktui
