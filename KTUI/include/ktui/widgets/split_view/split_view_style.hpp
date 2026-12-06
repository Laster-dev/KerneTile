#pragma once

#include "split_view_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

namespace ktui {

class PaintContext;

// SplitView 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedSplitViewStyle {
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

// SplitView 主题样式解析器 (Style Layer)
class SplitViewStyleResolver {
public:
    [[nodiscard]] static ResolvedSplitViewStyle resolve(const Theme& theme) noexcept;
};

// SplitView 样式配置 (Style Layer)
struct SplitViewStyleConfig {
    bool vertical{false};
    float splitter_size{8.0f};
    bool draw_resting_hairline{false};
};

// 可插拔 SplitView 样式接口 (Style Layer)
class ISplitViewStyle {
public:
    virtual ~ISplitViewStyle() = default;

    virtual void paint_splitter(PaintContext& ctx,
                                Rect splitter_rect,
                                const SplitViewStyleConfig& config,
                                const SplitViewInteractiveState& state,
                                const Theme& theme) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 分隔条样式
class FluentSplitViewStyle : public ISplitViewStyle {
public:
    void paint_splitter(PaintContext& ctx,
                        Rect splitter_rect,
                        const SplitViewStyleConfig& config,
                        const SplitViewInteractiveState& state,
                        const Theme& theme) override;

    static void paint_splitter_bar(PaintContext& ctx,
                                   Rect splitter_rect,
                                   bool vertical,
                                   bool hovered,
                                   bool dragging,
                                   bool draw_resting_hairline,
                                   const Theme& theme);
};

} // namespace ktui
