#pragma once

#include "tab_view_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <chrono>
#include <optional>
#include <vector>

namespace ktui {

class PaintContext;
class RenderBox;

// TabView 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedTabViewStyle {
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

// TabView 主题样式解析器 (Style Layer)
class TabViewStyleResolver {
public:
    [[nodiscard]] static ResolvedTabViewStyle resolve(const Theme& theme) noexcept;
};

// TabView 视觉样式配置 (Style Layer)
struct TabViewStyleConfig {
    bool show_add_button{true};
    float height{260.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
};

// 标签栏布局几何结果（由样式层计算，供逻辑层命中测试与绘制共享）
struct TabViewStripLayout {
    float strip_height{38.0f};
    std::vector<Rect> tab_rects;
    Rect add_btn_rect{};
};

// 可插拔 TabView 样式接口 (Style Layer)
class ITabViewStyle {
public:
    virtual ~ITabViewStyle() = default;

    [[nodiscard]] virtual TabViewStripLayout layout_strip(
        float width,
        const std::vector<TabViewItem>& tabs,
        const TabViewStyleConfig& config) const = 0;

    [[nodiscard]] virtual Rect close_button_rect(const Rect& tab_rect) const noexcept {
        return Rect::from_xywh(tab_rect.max_x - 26.0f,
                               tab_rect.min_y + (tab_rect.height() - 20.0f) * 0.5f,
                               20.0f, 20.0f);
    }

    virtual void on_tab_switched(int old_idx, int new_idx, StyleHost& host) {
        (void)old_idx;
        (void)new_idx;
        (void)host;
    }

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const std::vector<TabViewItem>& tabs,
                       int selected_index,
                       const TabViewStripLayout& strip,
                       const TabViewInteractiveState& state,
                       const TabViewStyleConfig& config,
                       RenderBox* active_content_box,
                       const Theme& theme,
                       StyleHost& host) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 TabView 样式
class FluentTabViewStyle : public ITabViewStyle {
public:
    static constexpr float kStripH = 38.0f;

    [[nodiscard]] TabViewStripLayout layout_strip(
        float width,
        const std::vector<TabViewItem>& tabs,
        const TabViewStyleConfig& config) const override;

    void on_tab_switched(int old_idx, int new_idx, StyleHost& host) override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const std::vector<TabViewItem>& tabs,
               int selected_index,
               const TabViewStripLayout& strip,
               const TabViewInteractiveState& state,
               const TabViewStyleConfig& config,
               RenderBox* active_content_box,
               const Theme& theme,
               StyleHost& host) override;

private:
    float m_ind_x{0.0f};
    float m_ind_y{4.0f};
    float m_ind_w{0.0f};
    float m_ind_h{kStripH - 4.0f};
    bool m_ind_init{false};
    float m_content_slide_x{0.0f};
    bool m_has_anim_time{false};
    std::chrono::steady_clock::time_point m_last_anim_time{};
};

} // namespace ktui
