#pragma once

#include "toast_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>

namespace ktui {

// Toast 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedToastStyle {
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

// Toast 主题样式解析器 (Style Layer)
class ToastStyleResolver {
public:
    [[nodiscard]] static ResolvedToastStyle resolve(const Theme& theme) noexcept;
};

// Toast 交互命中区域快照 (由样式层排版后回传给逻辑层用于点击/悬停命中)
struct ToastHitRegions {
    Rect close_rect{};
    Rect action_rect{};
};

// =========================================================================
// Toast 样式抽象接口 (Toast Pluggable Style Interface)
// =========================================================================
class IToastStyle {
public:
    virtual ~IToastStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<IToastStyle> clone() const = 0;

    [[nodiscard]] virtual Vec2 measure(const ToastDesc& data,
                                       const Theme& theme) const = 0;

    [[nodiscard]] virtual ToastHitRegions compute_hit_regions(
        Vec2 size,
        const ToastDesc& data,
        const Theme& theme) const = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const ToastDesc& data,
                       const ToastInteractiveState& state,
                       const Theme& theme,
                       StyleHost& host,
                       ToastHitRegions& out_hits) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 Toast 样式 (FluentToastStyle)
// =========================================================================
class FluentToastStyle : public IToastStyle {
public:
    FluentToastStyle() = default;
    ~FluentToastStyle() override = default;

    [[nodiscard]] std::unique_ptr<IToastStyle> clone() const override {
        return std::make_unique<FluentToastStyle>();
    }

    [[nodiscard]] Vec2 measure(const ToastDesc& data,
                               const Theme& theme) const override;

    [[nodiscard]] ToastHitRegions compute_hit_regions(
        Vec2 size,
        const ToastDesc& data,
        const Theme& theme) const override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const ToastDesc& data,
               const ToastInteractiveState& state,
               const Theme& theme,
               StyleHost& host,
               ToastHitRegions& out_hits) override;

private:
    [[nodiscard]] static Color severity_color(ToastSeverity severity, bool is_dark) noexcept;
    static void paint_severity_glyph(PaintContext& ctx, ToastSeverity severity, Rect r, Color col);
};

} // namespace ktui
