#pragma once

#include "menu_flyout_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <ktui/widgets/common/fluent_chrome.hpp>
#include <memory>
#include <vector>

namespace ktui {

class PaintContext;
class RenderBox;

// MenuFlyout 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedMenuFlyoutStyle {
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

// 右键菜单全局尺寸系数 (1.0 = Fluent 标准: 行高 29px, 字号 13px)
// 所有几何量按同一系数等比缩放，行高、字号、图标、内边距、分隔线保持一致比例
struct MenuFlyoutMetrics {
    static constexpr float kMinScale = 0.7f;
    static constexpr float kMaxScale = 2.0f;
    static void set_scale(float scale) noexcept;
    [[nodiscard]] static float scale() noexcept;
    [[nodiscard]] static float px(float logical_px) noexcept;
};

// MenuFlyout 主题样式解析器 (Style Layer)
class MenuFlyoutStyleResolver {
public:
    [[nodiscard]] static ResolvedMenuFlyoutStyle resolve(const Theme& theme) noexcept;
};

// MenuFlyout 排版结果
struct MenuFlyoutLayoutResult {
    Vec2 size{172.0f, 40.0f};
    std::vector<Rect> row_rects;
};

// 可插拔 MenuFlyout 样式接口 (Style Layer)
class IMenuFlyoutStyle {
public:
    virtual ~IMenuFlyoutStyle() = default;

    [[nodiscard]] virtual Vec2 measure_ideal_size(
        const std::vector<MenuFlyoutItem>& items,
        bool has_leading_col,
        const std::vector<std::shared_ptr<RenderBox>>& custom_boxes,
        const std::vector<std::shared_ptr<RenderBox>>& trailing_boxes) const = 0;

    [[nodiscard]] virtual MenuFlyoutLayoutResult layout(
        const std::vector<MenuFlyoutItem>& items,
        bool has_leading_col,
        const std::vector<std::shared_ptr<RenderBox>>& custom_boxes,
        const std::vector<std::shared_ptr<RenderBox>>& trailing_boxes) const = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const std::vector<MenuFlyoutItem>& items,
                       bool has_leading_col,
                       const std::vector<Rect>& row_rects,
                       const std::vector<std::shared_ptr<RenderBox>>& custom_boxes,
                       const std::vector<std::shared_ptr<RenderBox>>& trailing_boxes,
                       const MenuFlyoutInteractiveState& state,
                       const Theme& theme,
                       StyleHost& host) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 MenuFlyout 样式
class FluentMenuFlyoutStyle : public IMenuFlyoutStyle {
public:
    static constexpr float kItemH = 29.0f;
    static constexpr float kSepH = 8.0f;

    [[nodiscard]] Vec2 measure_ideal_size(
        const std::vector<MenuFlyoutItem>& items,
        bool has_leading_col,
        const std::vector<std::shared_ptr<RenderBox>>& custom_boxes,
        const std::vector<std::shared_ptr<RenderBox>>& trailing_boxes) const override;

    [[nodiscard]] MenuFlyoutLayoutResult layout(
        const std::vector<MenuFlyoutItem>& items,
        bool has_leading_col,
        const std::vector<std::shared_ptr<RenderBox>>& custom_boxes,
        const std::vector<std::shared_ptr<RenderBox>>& trailing_boxes) const override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const std::vector<MenuFlyoutItem>& items,
               bool has_leading_col,
               const std::vector<Rect>& row_rects,
               const std::vector<std::shared_ptr<RenderBox>>& custom_boxes,
               const std::vector<std::shared_ptr<RenderBox>>& trailing_boxes,
               const MenuFlyoutInteractiveState& state,
               const Theme& theme,
               StyleHost& host) override;

private:
    FluentPopupSurface m_surface;
};

} // namespace ktui
