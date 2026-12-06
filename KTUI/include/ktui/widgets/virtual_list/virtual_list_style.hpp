#pragma once

#include "virtual_list_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

namespace ktui {

// VirtualList 通用样式配置 (Style Layer)
struct VirtualListStyleConfig {
    float item_height{36.0f};
    float width{0.0f};
    float height{300.0f};
    bool edge_feather{true};
    float feather_size{20.0f};
};

struct ResolvedVirtualListStyle {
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

class VirtualListStyleResolver {
public:
    [[nodiscard]] static ResolvedVirtualListStyle resolve(const Theme& theme) noexcept;
};

// ==============================================================================
// IVirtualListStyle — 可插拔虚拟列表样式抽象接口
// 掌管：容器尺寸、背景/边框绘制、内容裁剪区与行边距
// ==============================================================================
class IVirtualListStyle {
public:
    virtual ~IVirtualListStyle() = default;

    [[nodiscard]] virtual Vec2 measure(const VirtualListStyleConfig& cfg,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) const = 0;

    virtual void paint_container(PaintContext& ctx,
                                 const Rect& bounds,
                                 const VirtualListStyleConfig& cfg,
                                 const Theme& theme) = 0;

    [[nodiscard]] virtual Rect inner_viewport(const Rect& bounds) const noexcept {
        return Rect::from_xywh(1.0f, 1.0f,
                               bounds.width() > 2.0f ? (bounds.width() - 2.0f) : 0.0f,
                               bounds.height() > 2.0f ? (bounds.height() - 2.0f) : 0.0f);
    }

    [[nodiscard]] virtual float clip_corner_radius() const noexcept { return 5.0f; }
    [[nodiscard]] virtual float row_left_inset() const noexcept { return 2.0f; }
    [[nodiscard]] virtual float row_horizontal_reserve() const noexcept { return 14.0f; }
};

class FluentVirtualListStyle : public IVirtualListStyle {
public:
    FluentVirtualListStyle() = default;
    ~FluentVirtualListStyle() override = default;

    [[nodiscard]] Vec2 measure(const VirtualListStyleConfig& cfg,
                               const BoxConstraints& constraints,
                               const Theme& theme) const override;

    void paint_container(PaintContext& ctx,
                         const Rect& bounds,
                         const VirtualListStyleConfig& cfg,
                         const Theme& theme) override;
};

} // namespace ktui
