#pragma once

#include "info_bar_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

namespace ktui {

class PaintContext;
struct BoxConstraints;

// InfoBar 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedInfoBarStyle {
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

// InfoBar 主题样式解析器 (Style Layer)
class InfoBarStyleResolver {
public:
    [[nodiscard]] static ResolvedInfoBarStyle resolve(const Theme& theme) noexcept;
};

// 可插拔 InfoBar 样式接口 (Style Layer)
class IInfoBarStyle {
public:
    virtual ~IInfoBarStyle() = default;

    [[nodiscard]] virtual Vec2 measure(const InfoBarData& data,
                                       const BoxConstraints& constraints) const noexcept = 0;

    virtual void paint(PaintContext& ctx,
                       const Rect& bounds,
                       const InfoBarData& data,
                       const InfoBarInteractiveState& state,
                       const Theme& theme,
                       InfoBarHitRegions& out_hits) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 InfoBar 样式
class FluentInfoBarStyle : public IInfoBarStyle {
public:
    [[nodiscard]] Vec2 measure(const InfoBarData& data,
                               const BoxConstraints& constraints) const noexcept override;

    void paint(PaintContext& ctx,
               const Rect& bounds,
               const InfoBarData& data,
               const InfoBarInteractiveState& state,
               const Theme& theme,
               InfoBarHitRegions& out_hits) override;

private:
    static const char* severity_svg_path(InfoBarSeverity sev) noexcept;
    static void resolve_colors(InfoBarSeverity sev, const Theme& theme,
                               Color& bg, Color& border,
                               Color& icon_col, Color& text_col, Color& msg_col) noexcept;
};

} // namespace ktui
