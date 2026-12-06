#pragma once

#include <ktui/core/fn.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/widgets/widget.hpp>
#include <string>
#include <vector>

namespace ktui {

class PaintContext;

// ==============================================================================
// 单选交互状态快照 (由 Logic 层维护，只读提供给 Style 层)
// ==============================================================================
struct RadioButtonInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
};

// ==============================================================================
// 单选按钮 / 单选卡片数据层 (Data Layer)
// 职责：只保存内容数据与业务状态（标签、图标内容、选项值、选中态、禁用态）
// ==============================================================================
struct RadioButtonData {
    std::string label{""};
    std::string icon_text{""};
    Fn<void(PaintContext&, Rect, Color)> icon_painter{nullptr};
    int value{0};
    bool checked{false};
    bool disabled{false};
};

using RadioCardData = RadioButtonData;

// 单选项描述 (通用用于 RadioGroup 与 RadioCardGroup)
class RadioOption {
public:
    RadioOption() = default;
    RadioOption(int val, std::string text) {
        m_props.label = std::move(text);
        m_props.value = val;
    }
    RadioOption(std::string text, int val = 0) {
        m_props.label = std::move(text);
        m_props.value = val;
    }

    KTUI_FLUENT_PROP(RadioOption, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP_NOEXCEPT(RadioOption, m_props.value, value, int) ///< 当前数值或单选项对应的整数值
    KTUI_FLUENT_PROP(RadioOption, m_props.icon_text, icon_text, std::string) ///< 显示在控件或图卡内的文字图标
    KTUI_FLUENT_PROP(RadioOption, m_props.icon_text, icon, std::string) ///< 图标字符或图标标识
    KTUI_FLUENT_PROP(RadioOption, m_props.icon_painter, icon_painter, Fn<void(PaintContext&, Rect, Color)>) ///< 自定义矢量图标绘制回调
    KTUI_FLUENT_PROP_NOEXCEPT(RadioOption, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）

    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] int value() const noexcept { return m_props.value; }
    [[nodiscard]] const std::string& icon_text() const noexcept { return m_props.icon_text; }
    [[nodiscard]] const Fn<void(PaintContext&, Rect, Color)>& icon_painter() const noexcept { return m_props.icon_painter; }
    [[nodiscard]] bool disabled() const noexcept { return m_props.disabled; }

private:
    struct Props {
        std::string label;
        int value{0};
        std::string icon_text{""};
        Fn<void(PaintContext&, Rect, Color)> icon_painter{nullptr};
        bool disabled{false};
    } m_props;
};

using RadioCardOption = RadioOption;

} // namespace ktui
