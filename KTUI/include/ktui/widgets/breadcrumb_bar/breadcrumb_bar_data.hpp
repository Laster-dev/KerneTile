#pragma once

#include "../menu_flyout/menu_flyout_logic.hpp"
#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

class BreadcrumbItem {
public:
    BreadcrumbItem() = default;
    BreadcrumbItem(std::string label) { m_props.label = std::move(label); }
    BreadcrumbItem(const char* label) { m_props.label = label ? label : ""; }

    KTUI_FLUENT_PROP(BreadcrumbItem, m_props.id, id, std::string)
    KTUI_FLUENT_PROP(BreadcrumbItem, m_props.label, label, std::string)
    KTUI_FLUENT_PROP(BreadcrumbItem, m_props.svg_path, svg_path, std::string)
    KTUI_FLUENT_PROP(BreadcrumbItem, m_props.svg_path, svg, std::string)
    KTUI_FLUENT_PROP(BreadcrumbItem, m_props.siblings, siblings, std::vector<std::string>)

    BreadcrumbItem& siblings(std::initializer_list<std::string> list) & {
        m_props.siblings.assign(list.begin(), list.end());
        return *this;
    }
    BreadcrumbItem&& siblings(std::initializer_list<std::string> list) && {
        m_props.siblings.assign(list.begin(), list.end());
        return std::move(*this);
    }

    [[nodiscard]] const std::string& id() const noexcept { return m_props.id; }
    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] const std::string& svg_path() const noexcept { return m_props.svg_path; }
    [[nodiscard]] const std::vector<std::string>& siblings() const noexcept { return m_props.siblings; }

    bool operator==(const BreadcrumbItem&) const = default;

private:
    struct Props {
        std::string id;
        std::string label;
        std::string svg_path;
        std::vector<std::string> siblings{};

        bool operator==(const Props&) const = default;
    } m_props;
};

} // namespace ktui
