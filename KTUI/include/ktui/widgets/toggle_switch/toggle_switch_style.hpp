#pragma once

// From Uiverse.io by Galahhad - https://uiverse.io/Galahhad/modern-quail-75
// MIT License, Copyright (c) Galahhad (Galahad)

#include "toggle_switch_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <algorithm>

namespace ktui {

// 开关解析后的视觉样式快照 (ToggleSwitch Style Layer)
// 颜色与尺寸全面对接 KTUI 主题体系，动画曲线与交互效果对齐 Galahhad/modern-quail-75
struct ResolvedToggleSwitchStyle {
    Color track_off{Color{1.0f, 1.0f, 1.0f, 0.22f}};
    Color track_on{Color{0.0f, 0.525f, 0.941f, 1.0f}};
    Color thumb{Color::white()};
    Color cross_color{Color{0.28f, 0.30f, 0.34f, 0.90f}};
    Color check_color{Color{0.0f, 0.525f, 0.941f, 1.0f}};
    Color label_color{Color{0.95f, 0.95f, 0.98f, 1.0f}};

    float track_width{40.0f};
    float track_height{20.0f};
    float thumb_diameter{14.0f};
    float thumb_offset{3.0f};
    float font_size{13.0f};
    float gap{8.0f};
};

class ToggleSwitchStyleResolver {
public:
    static ResolvedToggleSwitchStyle resolve(const ToggleSwitchData& data,
                                             const ToggleSwitchInteractiveState& state,
                                             const Theme& theme);
};

} // namespace ktui
