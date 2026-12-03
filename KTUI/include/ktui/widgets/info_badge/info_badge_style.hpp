#pragma once

#include "info_badge_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>

namespace ktui {

// InfoBadge 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedInfoBadgeStyle {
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

// InfoBadge 主题样式解析器 (Style Layer)
class InfoBadgeStyleResolver {
public:
    [[nodiscard]] static ResolvedInfoBadgeStyle resolve(const Theme& theme) noexcept;
};

} // namespace ktui
