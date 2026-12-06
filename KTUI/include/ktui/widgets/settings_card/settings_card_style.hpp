#pragma once

#include "settings_card_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ktui {

class PaintContext;
class RenderBox;
struct BoxConstraints;

// SettingsCard 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedSettingsCardStyle {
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

// SettingsCard 主题样式解析器 (Style Layer)
class SettingsCardStyleResolver {
public:
    [[nodiscard]] static ResolvedSettingsCardStyle resolve(const Theme& theme) noexcept;
};

// SettingsCard 样式配置 (Style Layer)
struct SettingsCardStyleConfig {
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    bool directional_rim{false};
};

// SettingsCard 排版度量缓存 (由样式层计算并回传绘制期)
struct SettingsCardLayoutMetrics {
    Vec2 total_size{0.0f, 56.0f};
    bool stacked{false};
    float row1_h{56.0f};
    float text_block_h{18.0f};
    float header_line_h{18.0f};
    float desc_line_h{16.0f};
    std::vector<std::string> header_lines;
    std::vector<std::string> desc_lines;
};

// 可插拔 SettingsCard 样式接口 (Style Layer)
class ISettingsCardStyle {
public:
    virtual ~ISettingsCardStyle() = default;

    [[nodiscard]] virtual float corner_radius(const SettingsCardData& data) const noexcept {
        return data.is_nested ? 0.0f : 4.0f;
    }

    [[nodiscard]] virtual SettingsCardLayoutMetrics layout(const SettingsCardData& data,
                                                           const SettingsCardStyleConfig& config,
                                                           const BoxConstraints& constraints,
                                                           RenderBox* content_box) const = 0;

    virtual void paint(PaintContext& ctx,
                       const Rect& bounds,
                       const SettingsCardData& data,
                       const SettingsCardInteractiveState& state,
                       const SettingsCardStyleConfig& config,
                       const SettingsCardLayoutMetrics& metrics,
                       RenderBox* content_box,
                       const Theme& theme) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 SettingsCard 样式
class FluentSettingsCardStyle : public ISettingsCardStyle {
public:
    static constexpr float kPadX = 16.0f;
    static constexpr float kPadY = 12.0f;
    static constexpr float kIconSize = 20.0f;
    static constexpr float kIconGap = 16.0f;

    [[nodiscard]] SettingsCardLayoutMetrics layout(const SettingsCardData& data,
                                                   const SettingsCardStyleConfig& config,
                                                   const BoxConstraints& constraints,
                                                   RenderBox* content_box) const override;

    void paint(PaintContext& ctx,
               const Rect& bounds,
               const SettingsCardData& data,
               const SettingsCardInteractiveState& state,
               const SettingsCardStyleConfig& config,
               const SettingsCardLayoutMetrics& metrics,
               RenderBox* content_box,
               const Theme& theme) override;
};

// SettingsExpander 样式配置 (Style Layer)
struct SettingsExpanderStyleConfig {
    std::optional<bool> enable_pointer_reveal{std::nullopt};
};

// SettingsExpander 排版度量缓存
struct SettingsExpanderLayoutMetrics {
    Vec2 total_size{0.0f, 66.0f};
    float header_h{66.0f};
    float full_body_h{0.0f};
    bool header_stacked{false};
    float header_row1_h{66.0f};
    float text_block_h{18.0f};
    float header_line_h{18.0f};
    float desc_line_h{16.0f};
    std::vector<std::string> header_lines;
    std::vector<std::string> desc_lines;
};

// 可插拔 SettingsExpander 样式接口 (Style Layer)
class ISettingsExpanderStyle {
public:
    virtual ~ISettingsExpanderStyle() = default;

    [[nodiscard]] virtual float expand_progress() const noexcept = 0;

    virtual void sync_expanded(bool expanded, bool immediate, StyleHost& host) = 0;

    [[nodiscard]] virtual SettingsExpanderLayoutMetrics layout(
        const SettingsExpanderData& data,
        const SettingsExpanderStyleConfig& config,
        const BoxConstraints& constraints,
        RenderBox* header_content_box,
        const std::vector<std::shared_ptr<RenderBox>>& item_boxes) const = 0;

    virtual void paint(PaintContext& ctx,
                       const Rect& bounds,
                       const SettingsExpanderData& data,
                       const SettingsExpanderInteractiveState& state,
                       const SettingsExpanderStyleConfig& config,
                       const SettingsExpanderLayoutMetrics& metrics,
                       RenderBox* header_content_box,
                       const std::vector<std::shared_ptr<RenderBox>>& item_boxes,
                       const Theme& theme,
                       StyleHost& host) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 SettingsExpander 样式
class FluentSettingsExpanderStyle : public ISettingsExpanderStyle {
public:
    static constexpr float kPadX = 16.0f;
    static constexpr float kPadY = 12.0f;
    static constexpr float kIconSize = 20.0f;
    static constexpr float kIconGap = 16.0f;

    [[nodiscard]] float expand_progress() const noexcept override { return m_expand_anim; }

    void sync_expanded(bool expanded, bool immediate, StyleHost& host) override;

    [[nodiscard]] SettingsExpanderLayoutMetrics layout(
        const SettingsExpanderData& data,
        const SettingsExpanderStyleConfig& config,
        const BoxConstraints& constraints,
        RenderBox* header_content_box,
        const std::vector<std::shared_ptr<RenderBox>>& item_boxes) const override;

    void paint(PaintContext& ctx,
               const Rect& bounds,
               const SettingsExpanderData& data,
               const SettingsExpanderInteractiveState& state,
               const SettingsExpanderStyleConfig& config,
               const SettingsExpanderLayoutMetrics& metrics,
               RenderBox* header_content_box,
               const std::vector<std::shared_ptr<RenderBox>>& item_boxes,
               const Theme& theme,
               StyleHost& host) override;

private:
    void update_animation(StyleHost& host);

    bool m_target_expanded{false};
    float m_expand_anim{0.0f};
    std::chrono::steady_clock::time_point m_anim_time{std::chrono::steady_clock::now()};
};

} // namespace ktui
