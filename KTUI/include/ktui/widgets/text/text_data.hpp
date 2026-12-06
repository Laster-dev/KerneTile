#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <cstdint>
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
    Primary = 0, ///< 主正文色
    Secondary, ///< 次要说明色
    Muted, ///< 弱化/禁用提示色
    Accent, ///< 主题强调色
    Title, ///< 标题样式
    Subtitle, ///< 副标题样式
    Caption ///< 小号说明文字
};

// 文本数据层契约 (Text Data Layer)
struct TextData {
    std::string text;
    float font_size{13.0f};
    Color color{0.0f, 0.0f, 0.0f, -1.0f};
    FontWeight font_weight{FontWeight::Regular};
    TextOverflow overflow{TextOverflow::Ellipsis};
    bool tabular_nums{false};
    std::string font_family;
    TextRole role{TextRole::Primary};
    uint32_t max_lines{0};
};

} // namespace ktui
