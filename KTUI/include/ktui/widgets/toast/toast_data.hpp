#pragma once

#include <ktui/core/fn.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/tree/overlay.hpp>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

enum class ToastSeverity : uint8_t {
    Informational = 0, ///< 普通信息通知
    Success = 1, ///< 成功通知
    Warning = 2, ///< 警告通知
    Error = 3 ///< 错误通知
};

enum class ToastPlacement : uint8_t {
    BottomRight = 0,  // Windows 11 默认右下角通知
    TopRight = 1, ///< 窗口右上角堆叠
    BottomCenter = 2 ///< 窗口底部居中
};

// Toast 数据层契约 (Toast Data Layer)
struct ToastDesc {
    std::string title;
    std::string message;
    ToastSeverity severity{ToastSeverity::Informational};
    ToastPlacement placement{ToastPlacement::BottomRight};
    float duration_sec{3.5f};          // <= 0 表示不自动消失
    float width{340.0f};
    bool directional_rim{false};
    bool acrylic_grain{false};
    std::string action_text{""};
    Fn<void()> on_action{nullptr};
    Fn<void()> on_close{nullptr};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};
};

// Toast 交互与生命周期只读状态快照 (Toast Data Layer)
struct ToastInteractiveState {
    bool is_hovered{false};
    bool is_close_hovered{false};
    bool is_action_hovered{false};
    bool is_closing{false};
    bool is_os_popup{false};
    float alpha{1.0f};
    float slide_x{0.0f};
    float slide_y{0.0f};
    float remaining_fraction{1.0f};    // 倒计时剩余比例 [0, 1]
};

} // namespace ktui
