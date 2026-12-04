#pragma once

#include <ktui/core/strings.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/widgets/widget.hpp>

#include <ktui/core/fn.hpp>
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

    KTUI_FLUENT_PROP(ComboBoxItem, m_props.label, label, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBoxItem, m_props.disabled, disabled, bool)

    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] bool disabled() const noexcept { return m_props.disabled; }

private:
    struct Props {
        std::string label;
        bool disabled{false};
    } m_props;
};

// 下拉框数据层契约 (ComboBox Data Layer - WinUI 3 / Fluent 2 规范)
struct ComboBoxData {
    std::vector<ComboBoxItem> items;
    int selected_index{-1};            // 当前选中索引 (-1 代表未选中，显示 placeholder)
    std::string placeholder{FrameworkStrings::current().select_placeholder};
    float width{180.0f};               // 默认控件宽度
    float height{32.0f};               // WinUI 3 ComboBoxMinHeight = 32px
    float item_height{32.0f};          // WinUI 3 ComboBoxItem 高度 = 32px
    float font_size{13.0f};
    int max_visible_items{8};          // 下拉面板最大可见条数 (默认 8 项)
    float max_dropdown_height{280.0f}; // WinUI 3 下拉最大高度上限 (并自动受窗口可用空间约束，绝不溢出窗口)
    bool disabled{false};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};

    Fn<void(int, const std::string&)> on_change{nullptr};
};

// 下拉框交互状态层
struct ComboBoxInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_open{false};
    bool is_focused{false};
    bool is_disabled{false};
};

} // namespace ktui
