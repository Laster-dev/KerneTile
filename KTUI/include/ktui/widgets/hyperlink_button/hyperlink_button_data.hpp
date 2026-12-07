#pragma once

#include <string>

namespace ktui {

// ==============================================================================
// HyperlinkButton 下划线策略 (WinUI 3 HyperlinkButton Style)
// ==============================================================================
enum class HyperlinkUnderline : uint8_t {
    OnHover = 0, // 仅指针悬停或按压时显示下划线
    Always = 1,  // 始终显示下划线
    Never = 2    // 不显示下划线
};

// ==============================================================================
// HyperlinkButton 交互状态快照 (由 Logic 层维护，只读提供给 Style 层)
// ==============================================================================
struct HyperlinkButtonInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
    bool is_visited{false};
};

// ==============================================================================
// HyperlinkButton 数据层 (Data Layer)
// 职责：只保存文本、目标 URI、可选图标以及启用/访问状态
// ==============================================================================
struct HyperlinkButtonData {
    std::string text{""};
    std::string navigate_uri{""};
    std::string icon{""};
    std::string svg_path{""};
    std::string svg_xml{""};
    std::string svg_file{""};

    bool disabled{false};
    bool focusable{true};
    bool visited{false};
    bool track_visited{false};
};

} // namespace ktui
