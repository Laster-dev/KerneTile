#pragma once

#include "navigation_view_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/theme/theme.hpp>
#include <cmath>

namespace ktui {

// WinUI 3 NavigationView 样式快照 (严格对齐 Windows 11 Settings / WinUI 3 Gallery)
struct ResolvedNavigationViewStyle {
    Color pane_bg;               // 侧边栏背景 (展开嵌入态透明透出 Mica，浮层态为实色/亚克力面板)
    Color pane_overlay_bg;       // 浮层滑出态侧边栏底色
    Color pane_overlay_border;
    Color pane_overlay_shadow;
    Color content_surface_bg;    // 右侧内容区 LayerFillColorDefault 圆角卡片底色
    Color content_surface_border;// 内容区顶部/左侧 1px 柔和分割描边

    Color item_hover_bg;         // SubtleFillColorSecondary
    Color item_pressed_bg;       // SubtleFillColorTertiary
    Color item_selected_bg;      // SubtleFillColorSecondary
    Color item_text;
    Color item_selected_text;
    Color item_disabled_text;
    Color icon_color;
    Color icon_selected_color;
    Color header_text;           // 分组标题色
    Color separator_color;       // 分割线色
    Color accent_pill;           // WinUI 3 标志性 3px 强调色滑动选中条
    Color badge_bg;              // InfoBadge 徽标背景
    Color badge_text;            // InfoBadge 徽标文字
    Color page_header_text;      // 右侧页面大标题色

    float item_height{36.0f};    // WinUI 3 NavigationViewItem 高 36px
    float top_bar_height{44.0f}; // Top 模式水平导航栏高度 44px
    float item_radius{4.0f};     // 4px 圆角
    float content_radius{8.0f};  // 内容区左上角 8px 圆角
    float font_size{13.0f};
    float header_font_size{11.5f};
    float page_header_font_size{22.0f};
};

class NavigationViewStyleResolver {
public:
    static ResolvedNavigationViewStyle resolve(const Theme& theme);

    // 使用 NanoSVG 渲染 WinUI 3 Fluent 24x24 设置齿轮 SVG (支持旋转角 angle_rad 与按压缩放)
    static void paint_settings_gear(PaintContext& ctx, Rect r, Color col, float angle_rad = 0.0f, float scale = 1.0f);

    // 使用 NanoSVG 渲染内置 Fluent UI System Icons 24x24 矢量图标
    static void paint_builtin_icon(PaintContext& ctx, NavigationIcon icon, Rect r, Color col, float angle_rad = 0.0f);
};

} // namespace ktui
