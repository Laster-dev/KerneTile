#pragma once

#include <ktui/binding/binding.hpp>
#include <ktui/widgets/widget.hpp>
#include <limits>
#include <memory>
#include <ktui/pal/platform_types.hpp>

namespace ktui {

// ScrollView 数据快照 (Data Layer)
struct ScrollViewData {
    float content_height{0.0f};
    float viewport_height{0.0f};
    float scroll_offset{0.0f};
    float max_scroll{0.0f};
    bool edge_feather{true};
    float feather_size{20.0f};
    float h_scroll_offset{0.0f};
    float h_max_scroll{0.0f};
};

// ScrollView 交互状态模型 (Data Layer)
struct ScrollViewInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
};
} // namespace ktui
