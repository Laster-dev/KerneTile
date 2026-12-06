#pragma once

#include "scroll_view_data.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <memory>

namespace ktui {

// ScrollView 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedScrollViewStyle {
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

// ScrollView 主题样式解析器 (Style Layer)
class ScrollViewStyleResolver {
public:
    [[nodiscard]] static ResolvedScrollViewStyle resolve(const Theme& theme) noexcept;
};

// ScrollView 可插拔样式接口 (Style Layer)
class IScrollViewStyle {
public:
    virtual ~IScrollViewStyle() = default;
    [[nodiscard]] virtual std::unique_ptr<IScrollViewStyle> clone() const = 0;

    virtual void push_content_clip(
        PaintContext& ctx,
        const Rect& viewport,
        const ScrollViewData& data,
        const SmoothScrollPhysics& physics) const = 0;

    virtual void pop_content_clip(PaintContext& ctx) const = 0;

    virtual void paint_overlay(
        PaintContext& ctx,
        const Rect& viewport,
        const ScrollViewData& data,
        ScrollableController& scroll,
        const Theme& theme,
        StyleHost& host) = 0;
};

// Fluent 2 默认 ScrollView 样式实现 (羽化边缘裁剪 + WinUI 3 自动展开滚动条)
class FluentScrollViewStyle : public IScrollViewStyle {
public:
    FluentScrollViewStyle() = default;
    ~FluentScrollViewStyle() override = default;

    [[nodiscard]] std::unique_ptr<IScrollViewStyle> clone() const override {
        return std::make_unique<FluentScrollViewStyle>();
    }

    void push_content_clip(
        PaintContext& ctx,
        const Rect& viewport,
        const ScrollViewData& data,
        const SmoothScrollPhysics& physics) const override;

    void pop_content_clip(PaintContext& ctx) const override;

    void paint_overlay(
        PaintContext& ctx,
        const Rect& viewport,
        const ScrollViewData& data,
        ScrollableController& scroll,
        const Theme& theme,
        StyleHost& host) override;
};

} // namespace ktui
