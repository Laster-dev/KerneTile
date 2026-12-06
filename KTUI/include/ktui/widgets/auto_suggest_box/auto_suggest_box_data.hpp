#pragma once

#include "../textbox/textbox_logic.hpp"
#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/core/strings.hpp>
#include <ktui/pal/platform_types.hpp>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

// AutoSuggestBox 数据层契约 (Data Layer)
struct AutoSuggestBoxData {
    std::string text;
    std::string placeholder;
    std::string header;
    float width{280.0f};
    bool disabled{false};
};

// AutoSuggestBox 交互状态模型 (Data Layer)
struct AutoSuggestBoxInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
    bool show_clear{false};
    bool hover_clear{false};
    bool hover_search{false};
};

// AutoSuggestPopup 渲染期只读快照
struct AutoSuggestPopupState {
    int hovered_index{-1};
    int highlighted_index{-1};
    float scroll_offset{0.0f};
};

} // namespace ktui
