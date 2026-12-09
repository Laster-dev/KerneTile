#pragma once

#include "box_data.hpp"
#include <ktui/animation/spring_curve.hpp>
#include <ktui/animation/tactile_press.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <chrono>
#include <memory>

namespace ktui {

// Box 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedBoxStyle {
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

// Box 主题样式解析器 (Style Layer)
class BoxStyleResolver {
public:
    [[nodiscard]] static ResolvedBoxStyle resolve(const Theme& theme) noexcept;
};

struct BoxPaintResult {
    Rect paint_rect{};
    float eff_radius{0.0f};
    bool tactile_active{false};
    bool culled{false};
};

// Box 可插拔样式接口 (Style Layer)
class IBoxStyle {
public:
    virtual ~IBoxStyle() = default;
    [[nodiscard]] virtual std::unique_ptr<IBoxStyle> clone() const = 0;

    virtual void set_tactile_press(bool /*enabled*/, float /*press_scale*/, float /*tilt_shift*/) {}
    [[nodiscard]] virtual bool tactile_press_enabled() const noexcept { return false; }

    virtual void on_pointer_enter(const BoxData& /*data*/, StyleHost& /*host*/) {}
    virtual void on_pointer_hover(PointF /*local_pos*/, Vec2 /*box_size*/, const BoxData& /*data*/, StyleHost& /*host*/) {}
    virtual void on_pointer_down(PointF /*local_pos*/, Vec2 /*box_size*/, const BoxData& /*data*/, StyleHost& /*host*/) {}
    virtual void on_pointer_up(const BoxData& /*data*/, StyleHost& /*host*/) {}
    virtual void on_pointer_exit(const BoxData& /*data*/, StyleHost& /*host*/) {}
    virtual void on_pointer_cancel(const BoxData& /*data*/, StyleHost& /*host*/) {}
    virtual void reset_hover() {}

    virtual BoxPaintResult paint_background(
        PaintContext& context,
        const Rect& base_rect,
        float effective_corner_radius,
        const BoxData& data,
        const BoxInteractiveState& state,
        const Theme& theme,
        StyleHost& host) = 0;
};

// Fluent 2 默认 Box 样式实现 (含触觉按压物理、悬停弹簧、毛玻璃、内阴影、方向高光边框与指针柔光)
class FluentBoxStyle : public IBoxStyle {
public:
    FluentBoxStyle() = default;
    ~FluentBoxStyle() override = default;

    [[nodiscard]] std::unique_ptr<IBoxStyle> clone() const override;

    void set_tactile_press(bool enabled, float press_scale, float tilt_shift) override;
    [[nodiscard]] bool tactile_press_enabled() const noexcept override { return m_tactile_press.enabled(); }

    void on_pointer_enter(const BoxData& data, StyleHost& host) override;
    void on_pointer_hover(PointF local_pos, Vec2 box_size, const BoxData& data, StyleHost& host) override;
    void on_pointer_down(PointF local_pos, Vec2 box_size, const BoxData& data, StyleHost& host) override;
    void on_pointer_up(const BoxData& data, StyleHost& host) override;
    void on_pointer_exit(const BoxData& data, StyleHost& host) override;
    void on_pointer_cancel(const BoxData& data, StyleHost& host) override;
    void reset_hover() override;

    BoxPaintResult paint_background(
        PaintContext& context,
        const Rect& base_rect,
        float effective_corner_radius,
        const BoxData& data,
        const BoxInteractiveState& state,
        const Theme& theme,
        StyleHost& host) override;

private:
    TactilePressPhysics m_tactile_press;
    float m_tactile_press_scale{0.968f};
    float m_tactile_tilt_shift{3.5f};
    SpringSolver m_hover_spring{0.0f, SpringConfig(260.0f, 34.0f)};
    bool m_has_hover_tick{false};
    std::chrono::steady_clock::time_point m_last_hover_tick{};
    bool m_has_last_reveal_pos{false};
    PointF m_last_reveal_pos{0.0f, 0.0f};
};

} // namespace ktui
