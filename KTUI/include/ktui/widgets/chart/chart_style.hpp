#pragma once

#include <ktui/theme/theme.hpp>
#include <cstddef>

namespace ktui {

struct ChartStyle {
    static Color palette_color(size_t index, bool is_dark) noexcept {
        static constexpr Color kDarkPalette[8] = {
            {0.28f, 0.72f, 1.00f, 1.0f}, // Fluent Blue
            {0.20f, 0.82f, 0.72f, 1.0f}, // Teal
            {0.66f, 0.52f, 1.00f, 1.0f}, // Purple
            {0.98f, 0.70f, 0.28f, 1.0f}, // Amber
            {0.96f, 0.44f, 0.58f, 1.0f}, // Rose
            {0.34f, 0.84f, 0.48f, 1.0f}, // Green
            {1.00f, 0.56f, 0.34f, 1.0f}, // Coral
            {0.58f, 0.74f, 0.96f, 1.0f}  // Steel
        };
        static constexpr Color kLightPalette[8] = {
            {0.00f, 0.47f, 0.84f, 1.0f},
            {0.02f, 0.56f, 0.50f, 1.0f},
            {0.46f, 0.30f, 0.82f, 1.0f},
            {0.82f, 0.48f, 0.04f, 1.0f},
            {0.82f, 0.18f, 0.38f, 1.0f},
            {0.10f, 0.58f, 0.26f, 1.0f},
            {0.84f, 0.36f, 0.10f, 1.0f},
            {0.24f, 0.46f, 0.72f, 1.0f}
        };
        return is_dark ? kDarkPalette[index % 8] : kLightPalette[index % 8];
    }

    static Color resolve_color(Color custom, size_t index, bool is_dark) noexcept {
        return (custom.a >= 0.0f) ? custom : palette_color(index, is_dark);
    }

    static Color grid_color(bool is_dark) noexcept {
        return is_dark ? Color{1.0f, 1.0f, 1.0f, 0.07f} : Color{0.0f, 0.0f, 0.0f, 0.07f};
    }

    static Color axis_color(bool is_dark) noexcept {
        return is_dark ? Color{1.0f, 1.0f, 1.0f, 0.16f} : Color{0.0f, 0.0f, 0.0f, 0.16f};
    }

    static Color card_bg(bool is_dark) noexcept {
        return is_dark ? Color{1.0f, 1.0f, 1.0f, 0.032f} : Color{1.0f, 1.0f, 1.0f, 0.72f};
    }

    static Color card_border(bool is_dark) noexcept {
        return is_dark ? Color{1.0f, 1.0f, 1.0f, 0.075f} : Color{0.0f, 0.0f, 0.0f, 0.065f};
    }
};

} // namespace ktui
