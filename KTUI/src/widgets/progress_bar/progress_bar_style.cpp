#include <ktui/widgets/progress_bar/progress_bar_style.hpp>

namespace ktui {

ResolvedProgressBarStyle ProgressBarStyleResolver::resolve(const ProgressBarData& data,
                                            const ProgressBarInteractiveState& state,
                                            const Theme& theme) {
    ResolvedProgressBarStyle style;
    style.track_height = data.track_height > 0.0f ? data.track_height : 3.0f;
    style.rail_height = 1.0f;
    style.corner_radius = data.corner_radius >= 0.0f ? data.corner_radius : (style.track_height * 0.5f);
    style.show_rail = !data.indeterminate;

    if (theme.is_dark) {
        // WinUI 3 Dark Theme Tokens
        style.track_bg = Color{1.0f, 1.0f, 1.0f, 0.42f}; // ControlStrongStrokeColorDefault
        switch (data.state) {
            case ProgressBarState::Paused:
                style.indicator_color = Color{252.0f / 255.0f, 225.0f / 255.0f, 0.0f, 1.0f};           // #FCE100 Caution
                break;
            case ProgressBarState::Error:
                style.indicator_color = Color{255.0f / 255.0f, 153.0f / 255.0f, 164.0f / 255.0f, 1.0f}; // #FF99A4 Critical
                break;
            case ProgressBarState::Normal:
            default:
                style.indicator_color = Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f};  // #60CDFF Accent
                break;
        }
        style.glow_color = style.indicator_color;
    } else {
        // WinUI 3 Light Theme Tokens
        style.track_bg = Color{0.0f, 0.0f, 0.0f, 0.38f}; // ControlStrongStrokeColorDefault
        switch (data.state) {
            case ProgressBarState::Paused:
                style.indicator_color = Color{157.0f / 255.0f, 93.0f / 255.0f, 0.0f, 1.0f};            // #9D5D00 Caution
                break;
            case ProgressBarState::Error:
                style.indicator_color = Color{196.0f / 255.0f, 43.0f / 255.0f, 28.0f / 255.0f, 1.0f};  // #C42B1C Critical
                break;
            case ProgressBarState::Normal:
            default:
                style.indicator_color = Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};            // #005FB8 Accent
                break;
        }
        style.glow_color = style.indicator_color;
    }

    if (state.is_disabled) {
        if (theme.is_dark) {
            style.track_bg        = Color{1.0f, 1.0f, 1.0f, 0.158f};
            style.indicator_color = Color{1.0f, 1.0f, 1.0f, 0.25f};
        } else {
            style.track_bg        = Color{0.0f, 0.0f, 0.0f, 0.217f};
            style.indicator_color = Color{0.0f, 0.0f, 0.0f, 0.25f};
        }
        style.glow_color = style.indicator_color;
    }

    return style;
}

} // namespace ktui
