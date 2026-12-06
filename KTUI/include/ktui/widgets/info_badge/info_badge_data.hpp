#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <memory>
#include <string>

namespace ktui {

enum class InfoBadgeSeverity : uint8_t {
    Attention = 0, ///< 强调关注（主题强调色）
    Informational = 1, ///< 普通信息提示
    Success = 2, ///< 成功/完成状态
    Caution = 3, ///< 警告/需要注意
    Critical = 4 ///< 严重/错误警示
};

// InfoBadge 数据模型 (Data Layer)
struct InfoBadgeData {
    int value{-1}; // < 0 表示圆点或图标模式
    InfoBadgeSeverity severity{InfoBadgeSeverity::Attention};
    std::string svg_path;
    int max_value{99};

    [[nodiscard]] std::string formatted_text() const {
        if (value < 0) return {};
        if (value > max_value) return std::to_string(max_value) + "+";
        return std::to_string(value);
    }
};

} // namespace ktui
