#pragma once

#include "number_box_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>

namespace ktui {

// NumberBox 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedNumberBoxStyle {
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

// NumberBox 主题样式解析器 (Style Layer)
class NumberBoxStyleResolver {
public:
    [[nodiscard]] static ResolvedNumberBoxStyle resolve(const Theme& theme) noexcept;
};

// NumberBox 布局几何输出
struct NumberBoxLayoutMetrics {
    Vec2 size{180.0f, 32.0f};
    float header_height{0.0f};
    float input_height{32.0f};
    Rect box_rect{};
    Rect up_button_rect{};
    Rect down_button_rect{};
};

// =========================================================================
// NumberBox 样式抽象接口 (NumberBox Pluggable Style Interface)
// =========================================================================
class INumberBoxStyle {
public:
    virtual ~INumberBoxStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<INumberBoxStyle> clone() const = 0;

    [[nodiscard]] virtual NumberBoxLayoutMetrics layout(
        const NumberBoxData& data,
        const BoxConstraints& constraints,
        const Theme& theme) const = 0;

    virtual void paint_header(PaintContext& ctx,
                              Vec2 size,
                              const NumberBoxData& data,
                              const NumberBoxInteractiveState& state,
                              const Theme& theme) = 0;

    virtual void paint_spin_buttons(PaintContext& ctx,
                                    const NumberBoxLayoutMetrics& metrics,
                                    const NumberBoxData& data,
                                    const NumberBoxInteractiveState& state,
                                    const Theme& theme) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 NumberBox 样式 (FluentNumberBoxStyle)
// =========================================================================
class FluentNumberBoxStyle : public INumberBoxStyle {
public:
    FluentNumberBoxStyle() = default;
    ~FluentNumberBoxStyle() override = default;

    [[nodiscard]] std::unique_ptr<INumberBoxStyle> clone() const override {
        return std::make_unique<FluentNumberBoxStyle>();
    }

    [[nodiscard]] NumberBoxLayoutMetrics layout(
        const NumberBoxData& data,
        const BoxConstraints& constraints,
        const Theme& theme) const override;

    void paint_header(PaintContext& ctx,
                      Vec2 size,
                      const NumberBoxData& data,
                      const NumberBoxInteractiveState& state,
                      const Theme& theme) override;

    void paint_spin_buttons(PaintContext& ctx,
                            const NumberBoxLayoutMetrics& metrics,
                            const NumberBoxData& data,
                            const NumberBoxInteractiveState& state,
                            const Theme& theme) override;
};

} // namespace ktui
