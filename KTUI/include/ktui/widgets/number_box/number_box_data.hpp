#pragma once

#include "../textbox/textbox_logic.hpp"
#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/core/strings.hpp>
#include <ktui/pal/platform_types.hpp>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>

namespace ktui {

// WinUI 3 NumberBoxSpinButtonPlacementMode
enum class NumberBoxSpinButtonPlacementMode : uint8_t {
    Inline = 0,   // 默认：右侧内嵌上下步进微调按钮
    Compact = 1,  // 悬停或聚焦时显示步进按钮
    Hidden = 2    // 隐藏步进按钮，仅纯数字输入
};

enum class NumberBoxSpinPart : uint8_t {
    None = 0,
    Up = 1,
    Down = 2
};

// NumberBox 数据层契约 (Data Layer)
struct NumberBoxData {
    double value{0.0};
    double minimum{-1e9};
    double maximum{1e9};
    double small_change{1.0};
    double large_change{10.0};
    int precision{0};
    bool accepts_expression{true};
    NumberBoxSpinButtonPlacementMode spin_mode{NumberBoxSpinButtonPlacementMode::Inline};
    std::string placeholder;
    std::string header;
    float width{180.0f};
    bool disabled{false};
};

// NumberBox 交互状态快照
struct NumberBoxInteractiveState {
    bool is_disabled{false};
    bool spin_visible{true};
    NumberBoxSpinPart hover_spin{NumberBoxSpinPart::None};
    NumberBoxSpinPart press_spin{NumberBoxSpinPart::None};
    bool at_max{false};
    bool at_min{false};
};

} // namespace ktui
