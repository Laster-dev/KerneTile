#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ktui {

// SettingsCard 数据模型 (Data Layer)
struct SettingsCardData {
    std::string header;
    std::string description;
    std::string header_icon_svg;
    std::string action_icon_svg;
    bool is_click_enabled{false};
    bool disabled{false};
    bool is_nested{false};
};

// SettingsCard 交互状态模型 (Data Layer)
struct SettingsCardInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
    bool pointer_active{false};
    PointF pointer_local_pos{0.0f, 0.0f};
};

// SettingsExpander 数据模型 (Data Layer)
struct SettingsExpanderData {
    std::string header;
    std::string description;
    std::string header_icon_svg;
    bool is_expanded{false};
    bool disabled{false};
};

// SettingsExpander 交互状态模型 (Data Layer)
struct SettingsExpanderInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
    bool pointer_in_header{false};
    PointF pointer_local_pos{0.0f, 0.0f};
};

} // namespace ktui
