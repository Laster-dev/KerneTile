#pragma once

#include "../textbox/textbox_logic.hpp"
#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/core/strings.hpp>
#include <ktui/pal/platform_types.hpp>
#include <cstdint>
#include <memory>
#include <string>

namespace ktui {

// WinUI 3 PasswordRevealMode
enum class PasswordRevealMode : uint8_t {
    Peek = 0,    // 默认：输入非空时右侧显示眼睛按钮，按住可临时预览明文，松开恢复掩码
    Hidden = 1,  // 始终隐藏，不显示眼睛按钮
    Visible = 2  // 始终以明文显示
};

// PasswordBox 数据层契约 (PasswordBox Data Layer)
struct PasswordBoxData {
    std::string password;
    std::string placeholder;
    std::string header;
    PasswordRevealMode reveal_mode{PasswordRevealMode::Peek};
    size_t max_length{0};
    float width{240.0f};
    bool disabled{false};
};

// PasswordBox 交互只读快照
struct PasswordBoxInteractiveState {
    bool is_disabled{false};
    bool is_eye_hovered{false};
    bool is_peeking{false};
    bool has_reveal_button{false};
};

} // namespace ktui
