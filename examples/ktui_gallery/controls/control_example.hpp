#pragma once

#include <ktui/ktui.hpp>
#include <string>

namespace gallery {

// WinUI 3 Gallery 风格可复用控件展示容器 (ControlExample)
// 视觉规范：
// - 上方展示区：左上/右上圆角、左下/右下直角、不绘制底边线
// - 下方源码区：Expander 左上/右上直角、左下/右下圆角，与上方展示区 0px 无缝拼接
struct ControlExample {
    std::string title{""};
    ktui::WidgetPtr content{nullptr};
    ktui::WidgetPtr output{nullptr};
    ktui::WidgetPtr options{nullptr};
    bool stacked_layout{false};
    std::string source_code{""};
    std::string source_header{"源代码"};
    bool source_expanded{false};
    float corner_radius{8.0f};
    ktui::EdgeInsets content_padding{24.0f, 24.0f};

    operator ktui::WidgetPtr() const&;
    operator ktui::WidgetPtr() &&;
};

} // namespace gallery
