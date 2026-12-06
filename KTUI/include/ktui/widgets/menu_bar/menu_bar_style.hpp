#pragma once

#include "menu_bar_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <chrono>
#include <vector>

namespace ktui {

class PaintContext;
struct BoxConstraints;

// MenuBar 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedMenuBarStyle {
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

// MenuBar 主题样式解析器 (Style Layer)
class MenuBarStyleResolver {
public:
    [[nodiscard]] static ResolvedMenuBarStyle resolve(const Theme& theme) noexcept;
};

// MenuBar 排版结果
struct MenuBarLayoutResult {
    Vec2 size{0.0f, 32.0f};
    std::vector<Rect> item_rects;
};

// 可插拔 MenuBar 样式接口 (Style Layer)
class IMenuBarStyle {
public:
    virtual ~IMenuBarStyle() = default;

    [[nodiscard]] virtual float bar_height() const noexcept { return 32.0f; }

    [[nodiscard]] virtual MenuBarLayoutResult layout(
        const std::vector<MenuBarItem>& items,
        const BoxConstraints& constraints) const = 0;

    virtual void on_active_changed(StyleHost& host) { (void)host; }

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const std::vector<MenuBarItem>& items,
                       const std::vector<Rect>& item_rects,
                       const MenuBarInteractiveState& state,
                       const Theme& theme,
                       StyleHost& host) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 MenuBar 样式
class FluentMenuBarStyle : public IMenuBarStyle {
public:
    static constexpr float kBarH = 32.0f;

    [[nodiscard]] float bar_height() const noexcept override { return kBarH; }

    [[nodiscard]] MenuBarLayoutResult layout(
        const std::vector<MenuBarItem>& items,
        const BoxConstraints& constraints) const override;

    void on_active_changed(StyleHost& host) override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const std::vector<MenuBarItem>& items,
               const std::vector<Rect>& item_rects,
               const MenuBarInteractiveState& state,
               const Theme& theme,
               StyleHost& host) override;

private:
    float m_pill_x{0.0f};
    float m_pill_y{2.0f};
    float m_pill_w{0.0f};
    float m_pill_h{28.0f};
    float m_pill_alpha{0.0f};
    bool m_pill_init{false};
    bool m_has_anim_time{false};
    std::chrono::steady_clock::time_point m_last_anim_time{};
};

} // namespace ktui
