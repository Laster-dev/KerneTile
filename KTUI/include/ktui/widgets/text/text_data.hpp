#pragma once

#include "../widget.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/binding/binding.hpp>
#include <optional>
#include <string>

namespace ktui {


// 文本溢出处理策略
enum class TextOverflow : uint8_t {
    Clip,       // 硬裁剪
    Ellipsis,   // 超出宽度自动截断并追加 "..." (UTF-8 安全)
    Wrap        // 超出宽度自动多行折行
};

// 语义化文本角色：当未显式指定颜色时自动跟随当前深浅色主题的语义色板
enum class TextRole : uint8_t {
    Primary = 0,
    Secondary,
    Muted,
    Accent,
    Title,
    Subtitle,
    Caption
};

} // namespace ktui
