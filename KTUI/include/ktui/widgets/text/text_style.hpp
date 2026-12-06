#pragma once

#include "text_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>
#include <string>
#include <vector>

namespace ktui {

// Text 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedTextStyle {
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

// Text 主题样式解析器 (Style Layer)
class TextStyleResolver {
public:
    [[nodiscard]] static ResolvedTextStyle resolve(const Theme& theme) noexcept;
};

// =========================================================================
// Text 样式抽象接口 (Text Pluggable Style Interface)
// =========================================================================
class ITextStyle {
public:
    virtual ~ITextStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<ITextStyle> clone() const = 0;

    [[nodiscard]] virtual Vec2 layout(const TextData& data,
                                      const BoxConstraints& constraints,
                                      const Theme& theme) = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const TextData& data,
                       const Theme& theme) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 Text 样式 (FluentTextStyle)
// =========================================================================
class FluentTextStyle : public ITextStyle {
public:
    FluentTextStyle() = default;
    ~FluentTextStyle() override = default;

    [[nodiscard]] std::unique_ptr<ITextStyle> clone() const override {
        return std::make_unique<FluentTextStyle>();
    }

    [[nodiscard]] Vec2 layout(const TextData& data,
                              const BoxConstraints& constraints,
                              const Theme& theme) override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const TextData& data,
               const Theme& theme) override;

private:
    float m_cached_line_height{0.0f};
    std::string m_elided_text;
    std::vector<std::string> m_wrapped_lines;
};

} // namespace ktui
