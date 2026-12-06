#pragma once

#include "info_badge_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

namespace ktui {

class PaintContext;
struct BoxConstraints;

// InfoBadge 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedInfoBadgeStyle {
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

// InfoBadge 主题样式解析器 (Style Layer)
class InfoBadgeStyleResolver {
public:
    [[nodiscard]] static ResolvedInfoBadgeStyle resolve(const Theme& theme) noexcept;
};

// 可插拔 InfoBadge 样式接口 (Style Layer)
class IInfoBadgeStyle {
public:
    virtual ~IInfoBadgeStyle() = default;

    [[nodiscard]] virtual Vec2 measure(const InfoBadgeData& data,
                                       const BoxConstraints& constraints) const = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const InfoBadgeData& data,
                       const Theme& theme) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 InfoBadge 样式
class FluentInfoBadgeStyle : public IInfoBadgeStyle {
public:
    [[nodiscard]] Vec2 measure(const InfoBadgeData& data,
                               const BoxConstraints& constraints) const override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const InfoBadgeData& data,
               const Theme& theme) override;

private:
    static Color resolve_bg(InfoBadgeSeverity severity, const Theme& theme) noexcept;
};

} // namespace ktui
