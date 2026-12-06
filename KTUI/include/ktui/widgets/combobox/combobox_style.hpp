#pragma once

#include "combobox_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <chrono>
#include <optional>
#include <vector>

namespace ktui {

class WinUIScrollBar;

// 下拉框通用样式配置 (Style Layer)
struct ComboBoxStyleConfig {
    float width{180.0f};
    float height{32.0f};
    float item_height{32.0f};
    float font_size{13.0f};
    int max_visible_items{8};
    float max_dropdown_height{280.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
};

// 逻辑层 -> 样式层的语义事件
struct ComboBoxStyleEvent {
    enum class Kind {
        PointerHover,
        PointerExit,
        PointerCancel,
        InteractionChanged,
        OpenChanged,
        StateReset
    };
    Kind kind{Kind::InteractionChanged};
    PointF local_pos{0.0f, 0.0f};
    bool is_touch{false};
};

// 弹出面板绘制状态快照（由 RenderComboBoxPopup 提供给 IComboBoxStyle::paint_popup）
struct ComboBoxPopupPaintState {
    const std::vector<ComboBoxItem>* items{nullptr};
    int selected_index{-1};
    int hovered_index{-1};
    int pressed_index{-1};
    float item_height{32.0f};
    float font_size{13.0f};
    bool open_upward{false};
    float open_progress{1.0f};
    float scroll_offset{0.0f};
    bool scrollbar_active{false};
    WinUIScrollBar* scrollbar{nullptr};
};

struct ResolvedComboBoxStyle {
    Color background;
    Color border;
    Color bottom_border;
    Color text;
    Color placeholder_text;
    Color chevron;

    Color popup_bg;
    Color popup_border;
    Color popup_shadow;

    Color item_hover_bg;
    Color item_selected_bg;
    Color item_pressed_bg;
    Color item_text;
    Color item_disabled_text;
    Color accent_pill;
    Color scrollbar_thumb;

    float height{32.0f};
    float item_height{32.0f};
    float font_size{13.0f};
    float corner_radius{4.0f};
    float popup_corner_radius{8.0f};
    float item_corner_radius{4.0f};
    float border_width{1.0f};
    float padding_x{11.0f};
    float popup_padding{4.0f};
};

class ComboBoxStyleResolver {
public:
    static ResolvedComboBoxStyle resolve(const ComboBoxStyleConfig& cfg,
                                         const ComboBoxInteractiveState& state,
                                         const Theme& theme);
};

// ==============================================================================
// IComboBoxStyle — 可插拔下拉框样式抽象接口（同时掌管触发框与弹出面板视觉）
// ==============================================================================
class IComboBoxStyle {
public:
    virtual ~IComboBoxStyle() = default;

    [[nodiscard]] virtual Vec2 measure(const ComboBoxData& data,
                                       const ComboBoxInteractiveState& state,
                                       const ComboBoxStyleConfig& cfg,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) = 0;

    virtual void paint_trigger(PaintContext& ctx,
                               const Rect& bounds,
                               const ComboBoxData& data,
                               const ComboBoxInteractiveState& state,
                               const ComboBoxStyleConfig& cfg,
                               const Theme& theme,
                               StyleHost& host) = 0;

    virtual void paint_popup(PaintContext& ctx,
                             const Rect& bounds,
                             const ComboBoxPopupPaintState& popup_state,
                             const ComboBoxStyleConfig& cfg,
                             const Theme& theme) = 0;

    virtual void on_event(const ComboBoxStyleEvent& ev,
                          const ComboBoxData& data,
                          const ComboBoxInteractiveState& state,
                          const ComboBoxStyleConfig& cfg,
                          const Theme& theme,
                          StyleHost& host) {
        (void)ev; (void)data; (void)state; (void)cfg; (void)theme; (void)host;
    }
};

// ==============================================================================
// FluentComboBoxStyle — 框架内置默认 WinUI 3 / Fluent 2 下拉框样式
// ==============================================================================
class FluentComboBoxStyle : public IComboBoxStyle {
public:
    FluentComboBoxStyle() = default;
    ~FluentComboBoxStyle() override = default;

    [[nodiscard]] Vec2 measure(const ComboBoxData& data,
                               const ComboBoxInteractiveState& state,
                               const ComboBoxStyleConfig& cfg,
                               const BoxConstraints& constraints,
                               const Theme& theme) override;

    void paint_trigger(PaintContext& ctx,
                       const Rect& bounds,
                       const ComboBoxData& data,
                       const ComboBoxInteractiveState& state,
                       const ComboBoxStyleConfig& cfg,
                       const Theme& theme,
                       StyleHost& host) override;

    void paint_popup(PaintContext& ctx,
                     const Rect& bounds,
                     const ComboBoxPopupPaintState& popup_state,
                     const ComboBoxStyleConfig& cfg,
                     const Theme& theme) override;

    void on_event(const ComboBoxStyleEvent& ev,
                  const ComboBoxData& data,
                  const ComboBoxInteractiveState& state,
                  const ComboBoxStyleConfig& cfg,
                  const Theme& theme,
                  StyleHost& host) override;

private:
    void update_animations(const ComboBoxInteractiveState& state, StyleHost& host);

    float m_open_anim{0.0f};
    float m_chevron_offset{0.0f};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    std::chrono::steady_clock::time_point m_last_anim_time{};
};

} // namespace ktui
