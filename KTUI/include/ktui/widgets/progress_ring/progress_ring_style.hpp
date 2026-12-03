#pragma once

#include "progress_ring_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <algorithm>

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

} // namespace ktui
