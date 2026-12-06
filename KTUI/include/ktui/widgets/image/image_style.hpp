#pragma once

#include "image_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>

namespace ktui {

// Image 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedImageStyle {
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

// Image 主题样式解析器 (Style Layer)
class ImageStyleResolver {
public:
    [[nodiscard]] static ResolvedImageStyle resolve(const Theme& theme) noexcept;
};

// =========================================================================
// Image 样式抽象接口 (Image Pluggable Style Interface)
// =========================================================================
class IImageStyle {
public:
    virtual ~IImageStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<IImageStyle> clone() const = 0;

    [[nodiscard]] virtual Vec2 measure(const ImageData& data,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) const = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const ImageData& data,
                       const Theme& theme) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 Image 样式 (FluentImageStyle)
// =========================================================================
class FluentImageStyle : public IImageStyle {
public:
    FluentImageStyle() = default;
    ~FluentImageStyle() override = default;

    [[nodiscard]] std::unique_ptr<IImageStyle> clone() const override {
        return std::make_unique<FluentImageStyle>();
    }

    [[nodiscard]] Vec2 measure(const ImageData& data,
                               const BoxConstraints& constraints,
                               const Theme& theme) const override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const ImageData& data,
               const Theme& theme) override;
};

} // namespace ktui
