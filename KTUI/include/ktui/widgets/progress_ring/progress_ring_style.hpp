#pragma once

#include "progress_ring_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

namespace ktui {

// 环形加载圈视觉样式快照 (ProgressRing Style Layer)
// 严格对齐 Windows 11 Fluent 2 / WinUI 3 Design Tokens
struct ResolvedProgressRingStyle {
    Color track_color;       // 底槽环颜色 (ProgressRingTrackBackground)
    Color indicator_color;   // 进度/旋转高亮弧颜色 (ProgressRingForeground / SystemAccentColor)

    float size{32.0f};
    float stroke_width{3.5f};
    bool show_track{false};
};

class ProgressRingStyleResolver {
public:
    static ResolvedProgressRingStyle resolve(const ProgressRingData& data,
                                            const ProgressRingInteractiveState& state,
                                            const Theme& theme);
};

// =========================================================================
// 环形加载圈样式抽象接口 (ProgressRing Pluggable Style Interface)
// =========================================================================
class IProgressRingStyle {
public:
    virtual ~IProgressRingStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<IProgressRingStyle> clone() const = 0;

    [[nodiscard]] virtual Vec2 measure(const ProgressRingData& data,
                                       const ProgressRingInteractiveState& state,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) const = 0;

    virtual void on_value_changed(float /*new_value*/, bool /*animate*/, StyleHost& /*host*/) {}
    virtual void on_indeterminate_changed(bool /*indeterminate*/, StyleHost& /*host*/) {}
    virtual void on_disabled_changed(bool /*disabled*/, StyleHost& /*host*/) {}

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const ProgressRingData& data,
                       const ProgressRingInteractiveState& state,
                       const Theme& theme,
                       StyleHost& host) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 环形加载圈样式 (FluentProgressRingStyle)
// 包含流动伸缩高亮弧动画与解析圆形有向距离场 (Exact Euclidean Circular SDF)
// =========================================================================
class FluentProgressRingStyle : public IProgressRingStyle {
public:
    FluentProgressRingStyle() noexcept;
    ~FluentProgressRingStyle() override = default;

    [[nodiscard]] std::unique_ptr<IProgressRingStyle> clone() const override {
        return std::make_unique<FluentProgressRingStyle>();
    }

    [[nodiscard]] Vec2 measure(const ProgressRingData& data,
                               const ProgressRingInteractiveState& state,
                               const BoxConstraints& constraints,
                               const Theme& theme) const override;

    void on_value_changed(float new_value, bool animate, StyleHost& host) override;
    void on_indeterminate_changed(bool indeterminate, StyleHost& host) override;
    void on_disabled_changed(bool disabled, StyleHost& host) override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const ProgressRingData& data,
               const ProgressRingInteractiveState& state,
               const Theme& theme,
               StyleHost& host) override;

private:
    void update_animations(const ProgressRingData& data,
                           const ProgressRingInteractiveState& state,
                           StyleHost& host);

    struct CachedRingKey {
        uint32_t box_px{0};
        float scale{0.0f};
        float radius{0.0f};
        float stroke_width{0.0f};
        bool show_track{false};
        Color track_color{};
        bool has_arc{false};
        Color indicator_color{};
        float start_ang{0.0f};
        float span{0.0f};
    };

    float m_displayed_val{0.0f};
    float m_time{0.0f};
    std::chrono::steady_clock::time_point m_last_anim_time{};
    uint64_t m_ring_cache_key{0};
    uint32_t m_ring_rev{1};
    uint32_t m_ring_cap_px{0};
    std::vector<uint8_t> m_ring_rgba;
    CachedRingKey m_cached_key{};
    bool m_ring_valid{false};
};

} // namespace ktui
