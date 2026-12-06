#pragma once

#include "../widget.hpp"
#include <ktui/core/fn.hpp>
#include <cstddef>

namespace ktui {

// VirtualList 交互状态快照 (由 Logic 层维护，只读提供给 Style 层)
struct VirtualListInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
};

// ==============================================================================
// 虚拟列表数据层 (VirtualList Data Layer)
// 职责：只保存条目总数、预渲染缓冲数与条目构建器
// ==============================================================================
struct VirtualListData {
    size_t item_count{0};
    size_t overscan{3};
    Fn<WidgetPtr(size_t)> item_builder{nullptr};
};

} // namespace ktui
