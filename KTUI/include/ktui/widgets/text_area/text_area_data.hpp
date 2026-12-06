#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

// TextArea 视觉行快照 (供逻辑层与样式层共享)
struct TextAreaVisualLine {
    size_t start{0};
    size_t end{0};
    std::string text;
};

// TextArea 数据层契约 (Data Layer)
struct TextAreaData {
    std::string text;
    std::string placeholder;
    std::string header;
    float width{0.0f};
    float height{120.0f};
    bool disabled{false};
};

// TextArea 交互状态模型 (Data Layer)
struct TextAreaInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
};

} // namespace ktui
