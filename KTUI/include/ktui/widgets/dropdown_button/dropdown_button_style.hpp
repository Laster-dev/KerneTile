#pragma once

#include "dropdown_button_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

namespace ktui {

struct ResolvedDropdownButtonStyle {
    Color background{Color::transparent()};
    Color surface{Color::transparent()};
    Color border{Color::transparent()};
    Color text_primary{Color::white()};
    Color text_secondary{Color::white()};
    Color accent{Color::transparent()};
    Color hover_overlay{Color::transparent()};
    Color active_overlay{Color::transparent()};
    Color focus_ring{Color::transparent()};
    float corner_radius{4.0f};
    float font_size{13.0f};
    EdgeInsets padding{EdgeInsets(4.0f, 8.0f)};
};

class DropdownButtonStyleResolver {
public:
    [[nodiscard]] static ResolvedDropdownButtonStyle resolve(const Theme& theme) noexcept;
};

// ==============================================================================
// IDropDownButtonStyle — 可插拔下拉按钮附加样式抽象接口（箭头、内边距、最小宽度）
// ==============================================================================
class IDropDownButtonStyle {
public:
    virtual ~IDropDownButtonStyle() = default;

    [[nodiscard]] virtual EdgeInsets content_padding(bool icon_only) const noexcept {
        return icon_only ? EdgeInsets{5.0f, 26.0f, 5.0f, 10.0f} : EdgeInsets{5.0f, 28.0f, 5.0f, 12.0f};
    }

    [[nodiscard]] virtual float min_width(bool icon_only) const noexcept {
        return icon_only ? 48.0f : 64.0f;
    }

    virtual void paint_chevron(PaintContext& ctx,
                               const Rect& bounds,
                               Color fg,
                               bool icon_only,
                               bool pressed_or_open,
                               const Theme& theme) = 0;
};

class FluentDropDownButtonStyle : public IDropDownButtonStyle {
public:
    FluentDropDownButtonStyle() = default;
    ~FluentDropDownButtonStyle() override = default;

    void paint_chevron(PaintContext& ctx,
                       const Rect& bounds,
                       Color fg,
                       bool icon_only,
                       bool pressed_or_open,
                       const Theme& theme) override;
};

// ==============================================================================
// ISplitButtonStyle — 可插拔拆分按钮样式抽象接口（一体化外框、分隔线、下拉箭头）
// ==============================================================================
class ISplitButtonStyle {
public:
    virtual ~ISplitButtonStyle() = default;

    [[nodiscard]] virtual float drop_width() const noexcept { return 30.0f; }

    virtual void paint_chrome(PaintContext& ctx,
                              const Rect& bounds,
                              float split_x,
                              const ResolvedButtonStyle& main_style,
                              Color drop_fg,
                              bool accent,
                              bool disabled,
                              bool any_pressed,
                              bool drop_pressed_or_open,
                              const Theme& theme) = 0;
};

class FluentSplitButtonStyle : public ISplitButtonStyle {
public:
    FluentSplitButtonStyle() = default;
    ~FluentSplitButtonStyle() override = default;

    void paint_chrome(PaintContext& ctx,
                      const Rect& bounds,
                      float split_x,
                      const ResolvedButtonStyle& main_style,
                      Color drop_fg,
                      bool accent,
                      bool disabled,
                      bool any_pressed,
                      bool drop_pressed_or_open,
                      const Theme& theme) override;
};

} // namespace ktui
