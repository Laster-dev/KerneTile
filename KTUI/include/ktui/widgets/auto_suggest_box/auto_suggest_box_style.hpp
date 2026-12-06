#pragma once

#include "auto_suggest_box_data.hpp"
#include "../common/fluent_chrome.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>
#include <string>
#include <vector>

namespace ktui {

// AutoSuggestBox 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedAutoSuggestBoxStyle {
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

// AutoSuggestBox 主题样式解析器 (Style Layer)
class AutoSuggestBoxStyleResolver {
public:
    [[nodiscard]] static ResolvedAutoSuggestBoxStyle resolve(const Theme& theme) noexcept;
};

// AutoSuggestBox 布局几何输出
struct AutoSuggestBoxLayoutMetrics {
    Vec2 size{280.0f, 32.0f};
    float header_height{0.0f};
    float input_height{32.0f};
    Rect box_rect{};
    Rect search_btn_rect{};
    Rect clear_btn_rect{};
};

// =========================================================================
// AutoSuggestBox 样式抽象接口 (AutoSuggestBox Pluggable Style Interface)
// =========================================================================
class IAutoSuggestBoxStyle {
public:
    virtual ~IAutoSuggestBoxStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<IAutoSuggestBoxStyle> clone() const = 0;

    [[nodiscard]] virtual AutoSuggestBoxLayoutMetrics layout(
        const AutoSuggestBoxData& data,
        const BoxConstraints& constraints,
        const Theme& theme) const = 0;

    virtual void paint_header(PaintContext& ctx,
                              Vec2 size,
                              const AutoSuggestBoxData& data,
                              const AutoSuggestBoxInteractiveState& state,
                              const Theme& theme) = 0;

    virtual void paint_action_buttons(PaintContext& ctx,
                                      const AutoSuggestBoxLayoutMetrics& metrics,
                                      const AutoSuggestBoxData& data,
                                      const AutoSuggestBoxInteractiveState& state,
                                      const Theme& theme) = 0;

    [[nodiscard]] virtual float popup_item_height() const noexcept { return 34.0f; }

    [[nodiscard]] virtual Vec2 measure_popup(
        const std::vector<std::string>& suggestions,
        float width,
        const Theme& theme) const = 0;

    virtual void paint_popup(PaintContext& ctx,
                             Vec2 size,
                             const std::vector<std::string>& suggestions,
                             const AutoSuggestPopupState& state,
                             const Theme& theme,
                             StyleHost& host) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 AutoSuggestBox 样式 (FluentAutoSuggestBoxStyle)
// =========================================================================
class FluentAutoSuggestBoxStyle : public IAutoSuggestBoxStyle {
public:
    FluentAutoSuggestBoxStyle() = default;
    ~FluentAutoSuggestBoxStyle() override = default;

    [[nodiscard]] std::unique_ptr<IAutoSuggestBoxStyle> clone() const override {
        return std::make_unique<FluentAutoSuggestBoxStyle>();
    }

    [[nodiscard]] AutoSuggestBoxLayoutMetrics layout(
        const AutoSuggestBoxData& data,
        const BoxConstraints& constraints,
        const Theme& theme) const override;

    void paint_header(PaintContext& ctx,
                      Vec2 size,
                      const AutoSuggestBoxData& data,
                      const AutoSuggestBoxInteractiveState& state,
                      const Theme& theme) override;

    void paint_action_buttons(PaintContext& ctx,
                              const AutoSuggestBoxLayoutMetrics& metrics,
                              const AutoSuggestBoxData& data,
                              const AutoSuggestBoxInteractiveState& state,
                              const Theme& theme) override;

    [[nodiscard]] float popup_item_height() const noexcept override { return kItemH; }

    [[nodiscard]] Vec2 measure_popup(
        const std::vector<std::string>& suggestions,
        float width,
        const Theme& theme) const override;

    void paint_popup(PaintContext& ctx,
                     Vec2 size,
                     const std::vector<std::string>& suggestions,
                     const AutoSuggestPopupState& state,
                     const Theme& theme,
                     StyleHost& host) override;

private:
    static constexpr float kItemH = 34.0f;
    static constexpr float kMaxPopupH = 212.0f;
    FluentPopupSurface m_popup_surface;
};

} // namespace ktui
