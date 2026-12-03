#pragma once

#include "progress_bar_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <algorithm>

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

} // namespace ktui
