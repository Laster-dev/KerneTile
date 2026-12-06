#pragma once

#include "svg_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>

namespace ktui {

// Svg 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedSvgStyle {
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

// Svg 主题样式解析器 (Style Layer)
class SvgStyleResolver {
public:
    [[nodiscard]] static ResolvedSvgStyle resolve(const Theme& theme) noexcept;
};

// =========================================================================
// Svg 样式抽象接口 (Svg Pluggable Style Interface)
// =========================================================================
class ISvgStyle {
public:
    virtual ~ISvgStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<ISvgStyle> clone() const = 0;

    [[nodiscard]] virtual Vec2 measure(const SvgData& data,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) const = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const SvgData& data,
                       const Theme& theme) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 Svg 样式 (FluentSvgStyle)
// =========================================================================
class FluentSvgStyle : public ISvgStyle {
public:
    FluentSvgStyle() = default;
    ~FluentSvgStyle() override = default;

    [[nodiscard]] std::unique_ptr<ISvgStyle> clone() const override {
        return std::make_unique<FluentSvgStyle>();
    }

    [[nodiscard]] Vec2 measure(const SvgData& data,
                               const BoxConstraints& constraints,
                               const Theme& theme) const override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const SvgData& data,
               const Theme& theme) override;
};

} // namespace ktui
