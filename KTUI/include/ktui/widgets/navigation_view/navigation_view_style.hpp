#pragma once

#include "navigation_view_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace ktui {

class RenderBox;
class ScrollableController;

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

// NavigationView 绘制期状态快照 (由逻辑层构造传递给样式层)
struct NavigationViewPaintState {
    Vec2 size{};
    NavigationPaneDisplayMode eff_mode{NavigationPaneDisplayMode::Left};
    const NavigationViewData& data;
    const std::vector<NavigationFlatRow>& main_rows;
    const std::vector<NavigationFlatRow>& footer_rows;
    const std::vector<std::pair<std::string, float>>& expand_anims;
    std::vector<NavigationTopItemLayout> top_layouts;
    Rect content_surface_rect{};
    Rect content_body_rect{};
    RenderBox* content_box{nullptr};
    RenderBox* search_box{nullptr};
    float left_search_top{46.0f};
    float pane_width{0.0f};
    float pane_open_anim{1.0f};
    bool is_overlay_pane{false};
    bool can_go_back{false};
    bool is_submenu_open{false};
    Rect left_menu_viewport{};
    float left_menu_total_height{0.0f};
    ScrollableController* menu_scroll_ctrl{nullptr};
    NavigationChromeButton hovered_chrome{NavigationChromeButton::None};
    NavigationChromeButton pressed_chrome{NavigationChromeButton::None};
    int hovered_row{-1};
    bool hovered_in_footer{false};
    int pressed_row{-1};
    bool pressed_in_footer{false};
    int hovered_top{-1};
    int pressed_top{-1};
    bool has_reveal_cursor{false};
    PointF reveal_cursor{0.0f, 0.0f};
    Fn<bool(const NavigationViewItem&, bool)> is_item_or_child_selected;
};

// 可插拔 NavigationView 样式接口 (Style Layer)
class INavigationViewStyle {
public:
    virtual ~INavigationViewStyle() = default;

    [[nodiscard]] virtual ResolvedNavigationViewStyle resolve_tokens(const Theme& theme) const {
        return NavigationViewStyleResolver::resolve(theme);
    }

    virtual void paint_content_area(PaintContext& ctx,
                                    const NavigationViewPaintState& state,
                                    const ResolvedNavigationViewStyle& tokens,
                                    const Theme& theme) = 0;

    virtual void paint_left_pane(PaintContext& ctx,
                                 const NavigationViewPaintState& state,
                                 const ResolvedNavigationViewStyle& tokens,
                                 const Theme& theme,
                                 StyleHost& host) = 0;

    virtual void paint_top_nav(PaintContext& ctx,
                               const NavigationViewPaintState& state,
                               const ResolvedNavigationViewStyle& tokens,
                               const Theme& theme,
                               StyleHost& host) = 0;

    virtual void on_selection_changed(StyleHost& host) { (void)host; }
    virtual void on_settings_activated(StyleHost& host) { (void)host; }
    virtual void on_scroll_delta(float dscroll) noexcept { (void)dscroll; }
    virtual void reset_pill() noexcept {}
    virtual bool tick_visual_animations(float dt, bool settings_hovered) noexcept {
        (void)dt;
        (void)settings_hovered;
        return false;
    }
};

// 默认内置 Fluent 2 / WinUI 3 NavigationView 样式
class FluentNavigationViewStyle : public INavigationViewStyle {
public:
    void paint_content_area(PaintContext& ctx,
                            const NavigationViewPaintState& state,
                            const ResolvedNavigationViewStyle& tokens,
                            const Theme& theme) override;

    void paint_left_pane(PaintContext& ctx,
                         const NavigationViewPaintState& state,
                         const ResolvedNavigationViewStyle& tokens,
                         const Theme& theme,
                         StyleHost& host) override;

    void paint_top_nav(PaintContext& ctx,
                       const NavigationViewPaintState& state,
                       const ResolvedNavigationViewStyle& tokens,
                       const Theme& theme,
                       StyleHost& host) override;

    void on_selection_changed(StyleHost& host) override;
    void on_settings_activated(StyleHost& host) override;
    void on_scroll_delta(float dscroll) noexcept override;
    void reset_pill() noexcept override;
    bool tick_visual_animations(float dt, bool settings_hovered) noexcept override;

private:
    static float get_expand_anim(const std::vector<std::pair<std::string, float>>& anims,
                                 const std::string& id,
                                 bool fallback_expanded) noexcept;

    void paint_item_pointer_reveal(PaintContext& ctx,
                                   const NavigationViewPaintState& state,
                                   const Theme& theme,
                                   Rect r,
                                   float corner_radius,
                                   bool enabled,
                                   float alpha_mul = 1.0f) const;

    void paint_chrome_button(PaintContext& ctx,
                             const NavigationViewPaintState& state,
                             const Theme& theme,
                             Rect r,
                             NavigationChromeButton btn,
                             const ResolvedNavigationViewStyle& style,
                             bool enabled) const;

    void paint_compact_tooltip(PaintContext& ctx,
                               const Theme& theme,
                               float pane_w,
                               float item_cy,
                               const std::string& label,
                               const ResolvedNavigationViewStyle& style) const;

    void paint_left_row(PaintContext& ctx,
                        const NavigationViewPaintState& state,
                        const Theme& theme,
                        Rect r,
                        const NavigationFlatRow& row,
                        const ResolvedNavigationViewStyle& style,
                        bool is_selected,
                        bool is_hov,
                        bool is_prs,
                        float label_alpha) const;

    bool m_pill_initialized{false};
    bool m_pill_in_menu{true};
    float m_pill_last_menu_top{0.0f};
    float m_pill_head{0.0f};
    float m_pill_tail{0.0f};
    float m_pill_size{16.0f};
    float m_pill_target_pos{0.0f};
    float m_pill_target_size{16.0f};
    float m_settings_spin_base{0.0f};
    float m_settings_gear_angle{0.0f};
    float m_page_enter_progress{1.0f};
};

} // namespace ktui
