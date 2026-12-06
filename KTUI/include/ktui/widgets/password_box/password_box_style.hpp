#pragma once

#include "password_box_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>

namespace ktui {

// PasswordBox 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedPasswordBoxStyle {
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

// PasswordBox 主题样式解析器 (Style Layer)
class PasswordBoxStyleResolver {
public:
    [[nodiscard]] static ResolvedPasswordBoxStyle resolve(const Theme& theme) noexcept;
};

// PasswordBox 布局几何输出
struct PasswordBoxLayoutMetrics {
    Vec2 size{240.0f, 32.0f};
    float header_height{0.0f};
    float input_height{32.0f};
    Rect eye_button_rect{};
};

// =========================================================================
// PasswordBox 样式抽象接口 (PasswordBox Pluggable Style Interface)
// =========================================================================
class IPasswordBoxStyle {
public:
    virtual ~IPasswordBoxStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<IPasswordBoxStyle> clone() const = 0;

    [[nodiscard]] virtual PasswordBoxLayoutMetrics layout(
        const PasswordBoxData& data,
        const BoxConstraints& constraints,
        const Theme& theme) const = 0;

    virtual void paint_header(PaintContext& ctx,
                              Vec2 size,
                              const PasswordBoxData& data,
                              const PasswordBoxInteractiveState& state,
                              const Theme& theme) = 0;

    virtual void paint_reveal_button(PaintContext& ctx,
                                     const Rect& eye_rect,
                                     const PasswordBoxData& data,
                                     const PasswordBoxInteractiveState& state,
                                     const Theme& theme) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 PasswordBox 样式 (FluentPasswordBoxStyle)
// =========================================================================
class FluentPasswordBoxStyle : public IPasswordBoxStyle {
public:
    FluentPasswordBoxStyle() = default;
    ~FluentPasswordBoxStyle() override = default;

    [[nodiscard]] std::unique_ptr<IPasswordBoxStyle> clone() const override {
        return std::make_unique<FluentPasswordBoxStyle>();
    }

    [[nodiscard]] PasswordBoxLayoutMetrics layout(
        const PasswordBoxData& data,
        const BoxConstraints& constraints,
        const Theme& theme) const override;

    void paint_header(PaintContext& ctx,
                      Vec2 size,
                      const PasswordBoxData& data,
                      const PasswordBoxInteractiveState& state,
                      const Theme& theme) override;

    void paint_reveal_button(PaintContext& ctx,
                             const Rect& eye_rect,
                             const PasswordBoxData& data,
                             const PasswordBoxInteractiveState& state,
                             const Theme& theme) override;
};

} // namespace ktui
