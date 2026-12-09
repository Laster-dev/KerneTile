#pragma once

#include "pivot_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <chrono>
#include <memory>
#include <vector>

namespace ktui {

// Pivot 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedPivotStyle {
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

// Pivot 主题样式解析器 (Style Layer)
class PivotStyleResolver {
public:
    [[nodiscard]] static ResolvedPivotStyle resolve(const Theme& theme) noexcept;
};

// Pivot 页签栏排版输出
struct PivotStripLayout {
    float width{0.0f};
    float content_width{0.0f};
    float strip_total_h{40.0f};
    std::vector<Rect> item_rects;
    std::vector<PivotIndSpan> ind_spans;
};

// =========================================================================
// Pivot 样式抽象接口 (Pivot Pluggable Style Interface)
// =========================================================================
class IPivotStyle {
public:
    virtual ~IPivotStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<IPivotStyle> clone() const = 0;

    [[nodiscard]] virtual PivotStripLayout layout_strip(
        const PivotData& data,
        const BoxConstraints& constraints,
        const Theme& theme) const = 0;

    virtual void on_selection_changed(int /*old_idx*/, int /*new_idx*/, bool /*has_content*/, StyleHost& /*host*/) {}

    [[nodiscard]] virtual float content_slide_offset_x() const noexcept { return 0.0f; }

    virtual void paint_strip(PaintContext& ctx,
                             Vec2 size,
                             const PivotData& data,
                             const PivotInteractiveState& state,
                             const PivotStripLayout& strip_layout,
                             const Theme& theme,
                             StyleHost& host) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 Pivot 样式 (FluentPivotStyle)
// =========================================================================
class FluentPivotStyle : public IPivotStyle {
public:
    FluentPivotStyle() = default;
    ~FluentPivotStyle() override = default;

    [[nodiscard]] std::unique_ptr<IPivotStyle> clone() const override {
        return std::make_unique<FluentPivotStyle>();
    }

    [[nodiscard]] PivotStripLayout layout_strip(
        const PivotData& data,
        const BoxConstraints& constraints,
        const Theme& theme) const override;

    void on_selection_changed(int old_idx, int new_idx, bool has_content, StyleHost& host) override;

    [[nodiscard]] float content_slide_offset_x() const noexcept override { return m_content_slide_x; }

    void paint_strip(PaintContext& ctx,
                     Vec2 size,
                     const PivotData& data,
                     const PivotInteractiveState& state,
                     const PivotStripLayout& strip_layout,
                     const Theme& theme,
                     StyleHost& host) override;

private:
    [[nodiscard]] static float item_content_width(const PivotItem& it, float font_size);

    bool m_ind_init{false};
    float m_ind_x{0.0f};
    float m_ind_y{40.0f};
    float m_ind_w{0.0f};
    float m_content_slide_x{0.0f};
    bool m_has_last_frame{false};
    std::chrono::steady_clock::time_point m_last_frame{};
};

} // namespace ktui
