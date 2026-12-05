#pragma once

#include "../text/text_data.hpp"
#include <cstdint>

namespace ktui {

// TextBlock 水平对齐方式 (对齐 WinUI 3 TextAlignment)
enum class TextAlignment : uint8_t {
    Left = 0,
    Center,
    Right
};

} // namespace ktui
