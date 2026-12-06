#pragma once

#include "person_picture_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>

namespace ktui {

// PersonPicture 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedPersonPictureStyle {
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

// PersonPicture 主题样式解析器 (Style Layer)
class PersonPictureStyleResolver {
public:
    [[nodiscard]] static ResolvedPersonPictureStyle resolve(const Theme& theme) noexcept;
};

// =========================================================================
// PersonPicture 样式抽象接口 (PersonPicture Pluggable Style Interface)
// =========================================================================
class IPersonPictureStyle {
public:
    virtual ~IPersonPictureStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<IPersonPictureStyle> clone() const = 0;

    [[nodiscard]] virtual Vec2 measure(const PersonPictureData& data,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) const = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const PersonPictureData& data,
                       const Theme& theme) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 PersonPicture 样式 (FluentPersonPictureStyle)
// =========================================================================
class FluentPersonPictureStyle : public IPersonPictureStyle {
public:
    FluentPersonPictureStyle() = default;
    ~FluentPersonPictureStyle() override = default;

    [[nodiscard]] std::unique_ptr<IPersonPictureStyle> clone() const override {
        return std::make_unique<FluentPersonPictureStyle>();
    }

    [[nodiscard]] Vec2 measure(const PersonPictureData& data,
                               const BoxConstraints& constraints,
                               const Theme& theme) const override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const PersonPictureData& data,
               const Theme& theme) override;

private:
    static Color pick_palette_color(const std::string& seed) noexcept;
    static Color presence_color(PersonPresence presence, const Theme& theme) noexcept;
};

} // namespace ktui
