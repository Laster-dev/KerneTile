#pragma once

#include "slider_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <algorithm>

namespace ktui {

// 滑块视觉样式解析 (Slider Style Layer - 严格对齐 WinUI 3 / Windows 11 Fluent 2 规范)
struct ResolvedSliderStyle {
    Color track_inactive;    // 未激活导轨底色 (SliderTrackFill / ControlStrongFillColorDefault)
    Color track_active;      // 激活高亮导轨色 (SliderTrackValueFill / AccentFillColorDefault)
    Color thumb_fill;        // 手柄外圈表面色 (SliderThumbBackground / ControlSolidFillColorDefault)
    Color thumb_border;      // 手柄外圈立体微描边 (ControlElevationBorder)
    Color thumb_core;        // 手柄中心强调色圆点 (SliderThumb Inner Dot)
    Color shadow_color;      // 柔和圆形投影色
    Color tick_color;        // 步进刻度色 (SliderTickBarFill)
    Color focus_ring;        // 键盘焦点环色

    float track_height{4.0f};
    float thumb_radius{10.0f};
    float thumb_scale{1.0f}; // WinUI 3 外圈恒定 20px，仅内圆做悬停扩张 / 按下收缩
    float border_width{1.0f};
    float core_radius{5.5f}; // 静止 11px (5.5r) -> 悬停 14px (7.0r) -> 按下 9px (4.5r)
};

class SliderStyleResolver {
public:
    static ResolvedSliderStyle resolve(const SliderData& data,
                                       const SliderInteractiveState& state,
                                       const Theme& theme,
                                       float hover_progress = 0.0f,
                                       float press_progress = 0.0f);
};

} // namespace ktui
