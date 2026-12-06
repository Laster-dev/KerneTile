#pragma once

#include "segmented_control_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <chrono>
#include <optional>
#include <vector>

namespace ktui {

// 分段选择器通用样式配置 (Style Layer)
struct SegmentedControlStyleConfig {
    float width{0.0f};
    bool inset_shadow{false};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
};

// 逻辑层 -> 样式层的语义事件
struct SegmentedControlStyleEvent {
    enum class Kind {
        PointerHover,
        PointerExit,
        PointerCancel,
        SelectionChanged,
        StateReset
    };
    Kind kind{Kind::StateReset};
    PointF local_pos{0.0f, 0.0f};
    bool is_touch{false};
};

struct ResolvedSegmentedControlStyle {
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

class SegmentedControlStyleResolver {
public:
    [[nodiscard]] static ResolvedSegmentedControlStyle resolve(const Theme& theme) noexcept;
};

// ==============================================================================
// ISegmentedControlStyle — 可插拔分段选择器样式抽象接口
// ==============================================================================
class ISegmentedControlStyle {
public:
    virtual ~ISegmentedControlStyle() = default;

    [[nodiscard]] virtual Vec2 measure(const SegmentedControlData& data,
                                       const SegmentedControlInteractiveState& state,
                                       const SegmentedControlStyleConfig& cfg,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) = 0;

    virtual void paint(PaintContext& ctx,
                       const Rect& bounds,
                       const SegmentedControlData& data,
                       const SegmentedControlInteractiveState& state,
                       const SegmentedControlStyleConfig& cfg,
                       const Theme& theme,
                       StyleHost& host) = 0;

    virtual void on_event(const SegmentedControlStyleEvent& ev,
                          const SegmentedControlData& data,
                          const SegmentedControlInteractiveState& state,
                          const SegmentedControlStyleConfig& cfg,
                          const Theme& theme,
                          StyleHost& host) {
        (void)ev; (void)data; (void)state; (void)cfg; (void)theme; (void)host;
    }

    // 命中检测某个局部坐标落在哪一个分段（样式层掌握分段排版矩形）
    [[nodiscard]] virtual int hit_test_segment(Vec2 local_pos,
                                               Vec2 bounds_size,
                                               const SegmentedControlData& data) const noexcept = 0;

    [[nodiscard]] virtual float surface_corner_radius() const noexcept { return 6.0f; }
};

// ==============================================================================
// FluentSegmentedControlStyle — 框架内置默认 WinUI 3 / Fluent 2 分段选择器样式
// ==============================================================================
class FluentSegmentedControlStyle : public ISegmentedControlStyle {
public:
    FluentSegmentedControlStyle() = default;
    ~FluentSegmentedControlStyle() override = default;

    [[nodiscard]] Vec2 measure(const SegmentedControlData& data,
                               const SegmentedControlInteractiveState& state,
                               const SegmentedControlStyleConfig& cfg,
                               const BoxConstraints& constraints,
                               const Theme& theme) override;

    void paint(PaintContext& ctx,
               const Rect& bounds,
               const SegmentedControlData& data,
               const SegmentedControlInteractiveState& state,
               const SegmentedControlStyleConfig& cfg,
               const Theme& theme,
               StyleHost& host) override;

    void on_event(const SegmentedControlStyleEvent& ev,
                  const SegmentedControlData& data,
                  const SegmentedControlInteractiveState& state,
                  const SegmentedControlStyleConfig& cfg,
                  const Theme& theme,
                  StyleHost& host) override;

    [[nodiscard]] int hit_test_segment(Vec2 local_pos,
                                       Vec2 bounds_size,
                                       const SegmentedControlData& data) const noexcept override;

private:
    [[nodiscard]] Rect segment_rect(int idx, Vec2 bounds_size, const SegmentedControlData& data) const noexcept;

    std::vector<Rect> m_item_rects;
    bool m_pill_init{false};
    float m_pill_x{2.0f};
    float m_pill_y{2.0f};
    float m_pill_w{60.0f};
    float m_pill_h{28.0f};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    bool m_has_last_frame{false};
    std::chrono::steady_clock::time_point m_last_frame{};
};

} // namespace ktui
