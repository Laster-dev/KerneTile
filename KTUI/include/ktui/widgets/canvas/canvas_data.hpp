#pragma once

#include <ktui/pal/platform_types.hpp>
#include <ktui/event/event_types.hpp>
#include <cstdint>
#include <functional>

namespace ktui {

class PaintContext;

struct CanvasData {
    float width{-1.0f};
    float height{240.0f};
    Color background_color{Color{0.0f, 0.0f, 0.0f, -1.0f}}; // alpha < 0 自动跟随主题卡片底色
    Color border_color{Color{0.0f, 0.0f, 0.0f, -1.0f}};     // alpha < 0 自动跟随主题边框色
    float border_width{1.0f};
    float corner_radius{8.0f};
    bool clip_content{true};
    bool auto_repaint_on_input{true};
    CursorShape cursor{CursorShape::Arrow};
    uint64_t revision{0};
    std::function<void(PaintContext&, Vec2)> on_paint{nullptr};
    std::function<void(const PointerEvent&, Vec2)> on_pointer_down{nullptr};
    std::function<void(const PointerEvent&, Vec2)> on_pointer_move{nullptr};
    std::function<void(const PointerEvent&, Vec2)> on_pointer_up{nullptr};
    std::function<void(const PointerEvent&, Vec2)> on_pointer_hover{nullptr};
    std::function<void()> on_pointer_exit{nullptr};
};

} // namespace ktui
