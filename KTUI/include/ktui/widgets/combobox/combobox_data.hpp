#pragma once

#include <ktui/core/strings.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/widgets/widget.hpp>

#include <string>
#include <vector>

namespace ktui {

// 下拉框选项条目 (ComboBox Option)
class ComboBoxItem {
public:
    ComboBoxItem() = default;
    ComboBoxItem(std::string text, bool is_disabled = false) {
        m_props.label = std::move(text);
        m_props.disabled = is_disabled;
    }
    ComboBoxItem(const char* text, bool is_disabled = false) {
        m_props.label = text ? text : "";
        m_props.disabled = is_disabled;
    }

    KTUI_FLUENT_PROP(ComboBoxItem, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBoxItem, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）

    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] bool disabled() const noexcept { return m_props.disabled; }

private:
    struct Props {
        std::string label;
        bool disabled{false};
    } m_props;
};

// 下拉框交互状态快照 (由 Logic 层维护，只读提供给 Style 层)
struct ComboBoxInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_open{false};
    bool is_focused{false};
    bool is_disabled{false};
    bool is_editable{false};
    bool is_chevron_hovered{false};
    bool is_chevron_pressed{false};
};

// ==============================================================================
// 下拉框数据层 (ComboBox Data Layer)
// 职责：只保存选项列表、当前选中索引、可编辑文本、占位文本、禁用态与弹出呈现模式
// ==============================================================================
struct ComboBoxData {
    std::vector<ComboBoxItem> items;
    int selected_index{-1};
    std::string placeholder{FrameworkStrings::current().select_placeholder};
    bool disabled{false};
    bool is_editable{false};
    std::string text;
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};
};

} // namespace ktui
