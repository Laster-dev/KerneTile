#pragma once

#include "progress_bar_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <algorithm>
#include <chrono>
#include <memory>

namespace ktui {

// 进度条视觉样式解析 (ProgressBar Style Layer - 严格对齐 WinUI 3 / Windows 11 Fluent 2 规范)
struct ResolvedProgressBarStyle {
    Color track_bg;          // 1px 极细背景底线色 (ControlStrongStrokeColorDefault)
    Color indicator_color;   // 3px 药丸进度指示色 (Accent / Caution / Critical)
    Color glow_color;        // 保留字段兼容外部访问

    float rail_height{1.0f};   // WinUI 3 底槽为 1px 极细水平线，居中于指示条背后
    float track_height{3.0f};  // WinUI 3 前景指示条默认 3px 胶囊
    float corner_radius{1.5f};
    bool show_rail{true};      // WinUI 3 不确定模式隐藏 1px 底线，确定模式显示
};

class ProgressBarStyleResolver {
public:
    static ResolvedProgressBarStyle resolve(const ProgressBarData& data,
                                            const ProgressBarInteractiveState& state,
                                            const Theme& theme);
};

// =========================================================================
// 进度条样式抽象接口 (ProgressBar Pluggable Style Interface)
// =========================================================================
class IProgressBarStyle {
public:
    virtual ~IProgressBarStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<IProgressBarStyle> clone() const = 0;

    [[nodiscard]] virtual Vec2 measure(const ProgressBarData& data,
                                       const ProgressBarInteractiveState& state,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) const = 0;

    virtual void on_value_changed(float /*new_value*/, bool /*animate*/, StyleHost& /*host*/) {}
    virtual void on_indeterminate_changed(bool /*indeterminate*/, StyleHost& /*host*/) {}
    virtual void on_disabled_changed(bool /*disabled*/, StyleHost& /*host*/) {}

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const ProgressBarData& data,
                       const ProgressBarInteractiveState& state,
                       const Theme& theme,
                       StyleHost& host) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 进度条样式 (FluentProgressBarStyle)
// =========================================================================
class FluentProgressBarStyle : public IProgressBarStyle {
public:
    FluentProgressBarStyle() = default;
    ~FluentProgressBarStyle() override = default;

    [[nodiscard]] std::unique_ptr<IProgressBarStyle> clone() const override {
        return std::make_unique<FluentProgressBarStyle>();
    }

    [[nodiscard]] Vec2 measure(const ProgressBarData& data,
                               const ProgressBarInteractiveState& state,
                               const BoxConstraints& constraints,
                               const Theme& theme) const override;

    void on_value_changed(float new_value, bool animate, StyleHost& host) override;
    void on_indeterminate_changed(bool indeterminate, StyleHost& host) override;
    void on_disabled_changed(bool disabled, StyleHost& host) override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const ProgressBarData& data,
               const ProgressBarInteractiveState& state,
               const Theme& theme,
               StyleHost& host) override;

private:
    void update_animations(const ProgressBarData& data,
                           const ProgressBarInteractiveState& state,
                           StyleHost& host);

    float m_displayed_val{0.0f};
    float m_phase{0.0f};
    std::chrono::steady_clock::time_point m_last_anim_time{};
};

} // namespace ktui
