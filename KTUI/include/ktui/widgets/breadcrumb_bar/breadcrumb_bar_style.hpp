#pragma once

#include "breadcrumb_bar_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <cstddef>
#include <vector>

namespace ktui {

class PaintContext;
struct BoxConstraints;

// BreadcrumbBar 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedBreadcrumbBarStyle {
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

// BreadcrumbBar 主题样式解析器 (Style Layer)
class BreadcrumbBarStyleResolver {
public:
    [[nodiscard]] static ResolvedBreadcrumbBarStyle resolve(const Theme& theme) noexcept;
};

// BreadcrumbBar 视觉样式配置 (Style Layer)
struct BreadcrumbBarStyleConfig {
    float font_size{14.0f};
};

// BreadcrumbBar 排版输出结果
struct BreadcrumbBarLayoutResult {
    Vec2 size{0.0f, 32.0f};
    std::vector<BreadcrumbSlot> slots;
    size_t collapsed_count{0};
};

// 可插拔 BreadcrumbBar 样式接口 (Style Layer)
class IBreadcrumbBarStyle {
public:
    virtual ~IBreadcrumbBarStyle() = default;

    [[nodiscard]] virtual BreadcrumbBarLayoutResult layout(
        const std::vector<BreadcrumbItem>& items,
        const BreadcrumbBarStyleConfig& config,
        const BoxConstraints& constraints) const = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const std::vector<BreadcrumbItem>& items,
                       const std::vector<BreadcrumbSlot>& slots,
                       const BreadcrumbBarInteractiveState& state,
                       const BreadcrumbBarStyleConfig& config,
                       const Theme& theme) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 面包屑样式
class FluentBreadcrumbBarStyle : public IBreadcrumbBarStyle {
public:
    static constexpr float kChevGap = 18.0f;

    [[nodiscard]] BreadcrumbBarLayoutResult layout(
        const std::vector<BreadcrumbItem>& items,
        const BreadcrumbBarStyleConfig& config,
        const BoxConstraints& constraints) const override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const std::vector<BreadcrumbItem>& items,
               const std::vector<BreadcrumbSlot>& slots,
               const BreadcrumbBarInteractiveState& state,
               const BreadcrumbBarStyleConfig& config,
               const Theme& theme) override;
};

} // namespace ktui
