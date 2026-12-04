#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

class SegmentedItem {
public:
    SegmentedItem() = default;
    SegmentedItem(std::string text, std::string icon = "", bool is_disabled = false) {
        m_props.label = std::move(text);
        m_props.svg_path = std::move(icon);
        m_props.disabled = is_disabled;
    }
    SegmentedItem(const char* text, std::string icon = "", bool is_disabled = false) {
        m_props.label = text ? text : "";
        m_props.svg_path = std::move(icon);
        m_props.disabled = is_disabled;
    }

    KTUI_FLUENT_PROP(SegmentedItem, m_props.label, label, std::string)
    KTUI_FLUENT_PROP(SegmentedItem, m_props.svg_path, svg_path, std::string)
    KTUI_FLUENT_PROP(SegmentedItem, m_props.svg_path, svg, std::string)
    KTUI_FLUENT_PROP(SegmentedItem, m_props.svg_path, icon, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(SegmentedItem, m_props.disabled, disabled, bool)

    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] const std::string& svg_path() const noexcept { return m_props.svg_path; }
    [[nodiscard]] bool disabled() const noexcept { return m_props.disabled; }

private:
    struct Props {
        std::string label;
        std::string svg_path;
        bool disabled{false};
    } m_props;
};

} // namespace ktui
