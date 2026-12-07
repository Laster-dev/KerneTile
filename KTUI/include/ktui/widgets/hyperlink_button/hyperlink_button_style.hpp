#pragma once

#include "hyperlink_button_data.hpp"
#include <ktui/animation/tactile_press.hpp>
#include <ktui/layout/box_constraints.hpp>
#include <ktui/material/surface_material.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <ktui/widgets/button/button_style.hpp>

#include <optional>
#include <string>
#include <vector>

namespace ktui {

class RenderBox;

// ==============================================================================
// HyperlinkButton 样式配置与覆写参数 (Style Layer)
// ==============================================================================
struct HyperlinkButtonStyleConfig {
    ButtonSize size{ButtonSize::Normal};
    ButtonIconPlacement icon_placement{ButtonIconPlacement::Leading};
    float icon_gap{-1.0f};
    HyperlinkUnderline underline{HyperlinkUnderline::OnHover};
    bool text_wrap{false};
    float max_width{-1.0f};

    float image_size{0.0f};
    bool svg_preserve_color{false};

    std::optional<bool> enable_pointer_reveal{std::nullopt};
    bool tactile_press{false};
    float tactile_press_scale{0.97f};
    float tactile_tilt_shift{2.0f};

    std::optional<Color> custom_bg;
    std::optional<Color> custom_hover;
    std::optional<Color> custom_active;
    std::optional<Color> custom_text;
    std::optional<Color> custom_hover_text;
    std::optional<Color> custom_pressed_text;
    std::optional<Color> custom_visited_text;
    std::optional<Color> custom_border;
    std::optional<float> custom_height;
    std::optional<float> custom_radius;
    std::optional<EdgeInsets> custom_padding;
    std::optional<float> custom_font_size;
    float border_width{0.0f};
    bool border_width_explicit{false};
};

// ==============================================================================
// 逻辑层 -> 样式层的语义事件通知
// ==============================================================================
struct HyperlinkButtonStyleEvent {
    enum class Kind {
        PointerEnter,
        PointerHover,
        PointerExit,
        PointerCancel,
        PressDown,
        PressUp,
        Activate,
        FocusChanged,
        StateReset
    };

    Kind kind{Kind::StateReset};
    PointF local_pos{0.0f, 0.0f};
    Vec2 bounds_size{0.0f, 0.0f};
    bool is_touch{false};
    bool gained_focus{false};
};

// ==============================================================================
// WinUI 3 / Fluent 2 HyperlinkButton 视觉令牌快照与解析器
// ==============================================================================
struct ResolvedHyperlinkButtonStyle {
    Color background{Color::transparent()};
    Color border{Color::transparent()};
    Color text{Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f}};
    Color focus_ring{Color::white()};

    float height{32.0f};
    float corner_radius{4.0f};
    float border_width{0.0f};
    float font_size{13.5f};
    float icon_gap{6.0f};
    EdgeInsets padding{EdgeInsets(5.0f, 11.0f)};
    bool draw_underline{false};
};

class HyperlinkButtonStyleResolver {
public:
    static ResolvedHyperlinkButtonStyle resolve(const HyperlinkButtonStyleConfig& cfg,
                                                const HyperlinkButtonInteractiveState& state,
                                                const Theme& theme);
};

// ==============================================================================
// IHyperlinkButtonStyle — 可插拔 HyperlinkButton 样式抽象接口
// ==============================================================================
class IHyperlinkButtonStyle {
public:
    virtual ~IHyperlinkButtonStyle() = default;

    [[nodiscard]] virtual Vec2 measure(const HyperlinkButtonData& data,
                                       const HyperlinkButtonInteractiveState& state,
                                       const HyperlinkButtonStyleConfig& cfg,
                                       const BoxConstraints& constraints,
                                       const Theme& theme,
                                       RenderBox* child_box) = 0;

    virtual void paint(PaintContext& context,
                       const Rect& bounds,
                       const HyperlinkButtonData& data,
                       const HyperlinkButtonInteractiveState& state,
                       const HyperlinkButtonStyleConfig& cfg,
                       const Theme& theme,
                       const SurfaceMaterial* material_override,
                       RenderBox* child_box,
                       StyleHost& host) = 0;

    virtual void on_event(const HyperlinkButtonStyleEvent& ev,
                          const HyperlinkButtonData& data,
                          const HyperlinkButtonInteractiveState& state,
                          const HyperlinkButtonStyleConfig& cfg,
                          const Theme& theme,
                          StyleHost& host) {
        (void)ev; (void)data; (void)state; (void)cfg; (void)theme; (void)host;
    }

    [[nodiscard]] virtual float surface_corner_radius(const HyperlinkButtonStyleConfig& cfg,
                                                      const HyperlinkButtonInteractiveState& state,
                                                      const Theme& theme) const noexcept {
        (void)state; (void)theme;
        return cfg.custom_radius.value_or(4.0f);
    }

    [[nodiscard]] virtual ResolvedHyperlinkButtonStyle resolve_tokens(const HyperlinkButtonStyleConfig& cfg,
                                                                       const HyperlinkButtonInteractiveState& state,
                                                                       const Theme& theme) const {
        return HyperlinkButtonStyleResolver::resolve(cfg, state, theme);
    }
};

// ==============================================================================
// FluentHyperlinkButtonStyle — 框架内置默认 WinUI 3 / Fluent 2 超链接按钮样式
// ==============================================================================
class FluentHyperlinkButtonStyle : public IHyperlinkButtonStyle {
public:
    FluentHyperlinkButtonStyle() = default;
    ~FluentHyperlinkButtonStyle() override = default;

    [[nodiscard]] Vec2 measure(const HyperlinkButtonData& data,
                               const HyperlinkButtonInteractiveState& state,
                               const HyperlinkButtonStyleConfig& cfg,
                               const BoxConstraints& constraints,
                               const Theme& theme,
                               RenderBox* child_box) override;

    void paint(PaintContext& context,
               const Rect& bounds,
               const HyperlinkButtonData& data,
               const HyperlinkButtonInteractiveState& state,
               const HyperlinkButtonStyleConfig& cfg,
               const Theme& theme,
               const SurfaceMaterial* material_override,
               RenderBox* child_box,
               StyleHost& host) override;

    void on_event(const HyperlinkButtonStyleEvent& ev,
                  const HyperlinkButtonData& data,
                  const HyperlinkButtonInteractiveState& state,
                  const HyperlinkButtonStyleConfig& cfg,
                  const Theme& theme,
                  StyleHost& host) override;

    [[nodiscard]] float surface_corner_radius(const HyperlinkButtonStyleConfig& cfg,
                                              const HyperlinkButtonInteractiveState& state,
                                              const Theme& theme) const noexcept override;

    [[nodiscard]] ResolvedHyperlinkButtonStyle resolve_tokens(const HyperlinkButtonStyleConfig& cfg,
                                                               const HyperlinkButtonInteractiveState& state,
                                                               const Theme& theme) const override;

private:
    void sync_tactile_config(const HyperlinkButtonStyleConfig& cfg);

    std::vector<std::string> m_wrapped_lines;
    float m_cached_line_height{0.0f};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    TactilePressPhysics m_tactile_press;
};

} // namespace ktui
