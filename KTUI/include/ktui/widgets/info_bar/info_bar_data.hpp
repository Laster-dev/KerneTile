#pragma once

#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/widgets/widget.hpp>
#include <cstdint>
#include <memory>
#include <string>

namespace ktui {

// WinUI 3 InfoBar 严重级别
enum class InfoBarSeverity : uint8_t {
    Informational = 0, ///< 普通信息
    Success       = 1, ///< 成功提示
    Warning       = 2, ///< 警告提示
    Error         = 3 ///< 错误警示
};

struct InfoBarData {
    std::string title;
    std::string message;
    InfoBarSeverity severity{InfoBarSeverity::Informational};
    bool is_open{true};
    bool is_closable{true};
    std::string action_text;
    Fn<void()> on_action{nullptr};
    Fn<void()> on_close{nullptr};
};

// InfoBar 交互状态模型 (Data Layer)
struct InfoBarInteractiveState {
    bool close_hovered{false};
    bool action_hovered{false};
};

// InfoBar 按钮命中区域（由样式层计算输出，供逻辑层处理悬停与点击）
struct InfoBarHitRegions {
    Rect close_rect{};
    Rect action_rect{};
};

} // namespace ktui
