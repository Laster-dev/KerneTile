#pragma once

#include <ktui/core/fn.hpp>
#include <ktui/core/strings.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/widgets/widget.hpp>
#include <cstdint>
#include <string>

namespace ktui {

// WinUI 3 ContentDialog 返回结果
enum class ContentDialogResult : uint8_t {
    None      = 0, ///< 未选择或外部取消
    Primary   = 1, ///< 点击主确认按钮
    Secondary = 2, ///< 点击次要按钮
    Close     = 3 ///< 点击关闭/取消按钮
};

// 对话框交互状态快照 (由 Logic 层维护，只读提供给 Style 层)
struct ContentDialogInteractiveState {
    int hovered_button{-1};
    int pressed_button{-1};
    bool is_closing{false};
};

// ==============================================================================
// 对话框数据层 (ContentDialog Data Layer)
// 职责：只保存对话框的文本内容与操作按钮文案
// ==============================================================================
struct ContentDialogData {
    std::string title;
    std::string content;
    std::string primary_button_text;
    std::string secondary_button_text;
    std::string close_button_text{FrameworkStrings::current().cancel};
};

// 便捷弹出描述结构（兼容现有 ContentDialog::show(desc) API）
struct ContentDialogDesc {
    std::string title;
    std::string content;
    std::string primary_button_text;
    std::string secondary_button_text;
    std::string close_button_text{FrameworkStrings::current().cancel};
    float width{420.0f};
    bool directional_rim{false};
    bool acrylic_grain{false};
    WidgetPtr content_widget{nullptr};
    Fn<void(ContentDialogResult)> on_result{nullptr};
    bool dismiss_on_outside_click{false};
};

} // namespace ktui
