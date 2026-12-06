#pragma once

#include "radio_data.hpp"
#include <ktui/animation/cubic_bezier.hpp>
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace ktui {

// ==============================================================================
// 1. RadioButton 样式配置、事件与可插拔接口
// ==============================================================================
struct RadioButtonStyleConfig {
    float font_size{13.0f};
    float gap{8.0f};
};

struct RadioStyleEvent {
    enum class Kind {
        CheckedChanged,
        PointerEnter,
        PointerHover,
        PointerExit,
        PointerCancel,
        PressDown,
        PressUp,
        DisabledChanged
    };

    Kind kind{Kind::CheckedChanged};
    bool checked{false};
    bool animate{true};
    bool is_touch{false};
    PointF local_pos{0.0f, 0.0f};
};

struct ResolvedWinUIRadioStyle {
    Color outer_fill;
    Color outer_border;
    Color inner_dot;
    Color text;

    float outer_diameter{20.0f};
    float inner_radius{5.0f};
    float border_width{1.0f};
    float font_size{13.0f};
    float gap{8.0f};
    float row_height{28.0f};
};

class WinUIRadioStyleResolver {
public:
    static ResolvedWinUIRadioStyle resolve(const RadioButtonData& data,
                                           const RadioButtonInteractiveState& state,
                                           const RadioButtonStyleConfig& cfg,
                                           const Theme& theme,
                                           float hover_progress = 0.0f,
                                           float press_progress = 0.0f);
};

class IRadioButtonStyle {
public:
    virtual ~IRadioButtonStyle() = default;

    [[nodiscard]] virtual Vec2 measure(const RadioButtonData& data,
                                       const RadioButtonInteractiveState& state,
                                       const RadioButtonStyleConfig& cfg,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) = 0;

    virtual void paint(PaintContext& ctx,
                       const Rect& bounds,
                       const RadioButtonData& data,
                       const RadioButtonInteractiveState& state,
                       const RadioButtonStyleConfig& cfg,
                       const Theme& theme,
                       StyleHost& host) = 0;

    virtual void on_event(const RadioStyleEvent& ev,
                          const RadioButtonData& data,
                          const RadioButtonInteractiveState& state,
                          const RadioButtonStyleConfig& cfg,
                          const Theme& theme,
                          StyleHost& host) {
        (void)ev; (void)data; (void)state; (void)cfg; (void)theme; (void)host;
    }
};

class FluentRadioButtonStyle : public IRadioButtonStyle {
public:
    FluentRadioButtonStyle() = default;
    ~FluentRadioButtonStyle() override = default;

    [[nodiscard]] Vec2 measure(const RadioButtonData& data,
                               const RadioButtonInteractiveState& state,
                               const RadioButtonStyleConfig& cfg,
                               const BoxConstraints& constraints,
                               const Theme& theme) override;

    void paint(PaintContext& ctx,
               const Rect& bounds,
               const RadioButtonData& data,
               const RadioButtonInteractiveState& state,
               const RadioButtonStyleConfig& cfg,
               const Theme& theme,
               StyleHost& host) override;

    void on_event(const RadioStyleEvent& ev,
                  const RadioButtonData& data,
                  const RadioButtonInteractiveState& state,
                  const RadioButtonStyleConfig& cfg,
                  const Theme& theme,
                  StyleHost& host) override;

private:
    void update_animations(const RadioButtonData& data,
                           const RadioButtonInteractiveState& state,
                           StyleHost& host);

    bool m_initialized{false};
    float m_hover_progress{0.0f};
    float m_press_progress{0.0f};
    float m_check_progress{0.0f};
    std::chrono::steady_clock::time_point m_last_anim_time{};
    std::vector<std::string> m_wrapped_lines;
};

// ==============================================================================
// 2. RadioCard 样式配置、事件与可插拔接口
// ==============================================================================
struct RadioCardStyleConfig {
    float tile_width{84.0f};
    float tile_height{68.0f};
    float corner_radius{8.0f};
    float font_size{13.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
};

struct ResolvedRadioStyle {
    Color background{Color{1.0f, 1.0f, 1.0f, 0.045f}};
    Color border_idle{Color{1.0f, 1.0f, 1.0f, 0.14f}};
    Color accent{Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f}};
    Color dot_bg{Color{0.14f, 0.15f, 0.18f, 1.0f}};
    Color icon_idle{Color{0.78f, 0.80f, 0.84f, 1.0f}};
    Color label_idle{Color{0.72f, 0.75f, 0.80f, 1.0f}};

    float tile_width{84.0f};
    float tile_height{68.0f};
    float corner_radius{8.0f};
    float border_width{1.5f};
    float dot_diameter{10.0f};
    float dot_margin{6.0f};
    float font_size{13.0f};
};

class RadioStyleResolver {
public:
    static ResolvedRadioStyle resolve(const RadioCardStyleConfig& cfg,
                                      const RadioButtonInteractiveState& state,
                                      const Theme& theme);
};

class IRadioCardStyle {
public:
    virtual ~IRadioCardStyle() = default;

    [[nodiscard]] virtual Vec2 measure(const RadioCardData& data,
                                       const RadioButtonInteractiveState& state,
                                       const RadioCardStyleConfig& cfg,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) = 0;

    virtual void paint(PaintContext& ctx,
                       const Rect& bounds,
                       const RadioCardData& data,
                       const RadioButtonInteractiveState& state,
                       const RadioCardStyleConfig& cfg,
                       const Theme& theme,
                       StyleHost& host) = 0;

    virtual void on_event(const RadioStyleEvent& ev,
                          const RadioCardData& data,
                          const RadioButtonInteractiveState& state,
                          const RadioCardStyleConfig& cfg,
                          const Theme& theme,
                          StyleHost& host) {
        (void)ev; (void)data; (void)state; (void)cfg; (void)theme; (void)host;
    }
};

class FluentRadioCardStyle : public IRadioCardStyle {
public:
    FluentRadioCardStyle() = default;
    ~FluentRadioCardStyle() override = default;

    [[nodiscard]] Vec2 measure(const RadioCardData& data,
                               const RadioButtonInteractiveState& state,
                               const RadioCardStyleConfig& cfg,
                               const BoxConstraints& constraints,
                               const Theme& theme) override;

    void paint(PaintContext& ctx,
               const Rect& bounds,
               const RadioCardData& data,
               const RadioButtonInteractiveState& state,
               const RadioCardStyleConfig& cfg,
               const Theme& theme,
               StyleHost& host) override;

    void on_event(const RadioStyleEvent& ev,
                  const RadioCardData& data,
                  const RadioButtonInteractiveState& state,
                  const RadioCardStyleConfig& cfg,
                  const Theme& theme,
                  StyleHost& host) override;

private:
    static bool step_track(float from, float to, float& val, float& elapsed, float dur, float dt) noexcept;
    void sync_targets_immediate(const RadioCardData& data, const RadioButtonInteractiveState& state) noexcept;
    void update_anim_targets(const RadioCardData& data, const RadioButtonInteractiveState& state);

    static constexpr float kBorderDurSec = 0.15f;
    static constexpr float kDotDurSec = 0.22f;
    static constexpr float kLabelDurSec = 0.28f;
    static constexpr CubicBezier kEaseCurve{0.25f, 0.10f, 0.25f, 1.00f};

    bool m_initialized{false};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    float m_border_from{0.0f}, m_border_to{0.0f}, m_border_val{0.0f}, m_border_elapsed{kBorderDurSec};
    float m_dot_from{0.0f}, m_dot_to{0.0f}, m_dot_val{0.0f}, m_dot_elapsed{kDotDurSec};
    float m_checked_from{0.0f}, m_checked_to{0.0f}, m_checked_val{0.0f}, m_checked_elapsed{kLabelDurSec};
    std::chrono::steady_clock::time_point m_last_tick_time{};
};

} // namespace ktui
