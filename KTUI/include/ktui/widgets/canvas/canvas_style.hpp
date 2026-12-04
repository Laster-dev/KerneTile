#pragma once

#include <ktui/theme/theme.hpp>

namespace ktui {

struct CanvasStyle {
    static Color resolve_background(Color custom, const Theme& theme) noexcept {
        if (custom.a >= 0.0f) return custom;
        return theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.032f} : Color{1.0f, 1.0f, 1.0f, 0.85f};
    }

    static Color resolve_border(Color custom, const Theme& theme) noexcept {
        if (custom.a >= 0.0f) return custom;
        return theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.08f};
    }
};

} // namespace ktui
