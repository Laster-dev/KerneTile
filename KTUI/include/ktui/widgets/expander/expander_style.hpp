#pragma once

#include "expander_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <array>
#include <chrono>
#include <optional>

namespace ktui {

class PaintContext;

// Expander 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedExpanderStyle {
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

// Expander 主题样式解析器 (Style Layer)
class ExpanderStyleResolver {
public:
    [[nodiscard]] static ResolvedExpanderStyle resolve(const Theme& theme) noexcept;
};

// Expander 视觉样式配置 (Style Layer)
struct ExpanderStyleConfig {
    bool compact{false};
    EdgeInsets content_padding{14.0f, 16.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    std::optional<std::array<float, 4>> corner_radii{std::nullopt};
};

// 可插拔 Expander 样式接口 (Style Layer)
class IExpanderStyle {
public:
    virtual ~IExpanderStyle() = default;

    [[nodiscard]] virtual float header_height(const ExpanderData& data,
                                              const ExpanderStyleConfig& config) const noexcept = 0;

    [[nodiscard]] virtual float expand_progress() const noexcept = 0;

    virtual void sync_expanded(bool expanded, bool immediate, StyleHost& host) = 0;

    virtual void paint_frame_and_header(PaintContext& ctx,
                                        Vec2 size,
                                        float header_h,
                                        float full_content_h,
                                        const ExpanderData& data,
                                        const ExpanderInteractiveState& state,
                                        const ExpanderStyleConfig& config,
                                        const Theme& theme,
                                        StyleHost& host) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 Expander 样式
class FluentExpanderStyle : public IExpanderStyle {
public:
    [[nodiscard]] float header_height(const ExpanderData& data,
                                      const ExpanderStyleConfig& config) const noexcept override;

    [[nodiscard]] float expand_progress() const noexcept override { return m_expand_anim; }

    void sync_expanded(bool expanded, bool immediate, StyleHost& host) override;

    void paint_frame_and_header(PaintContext& ctx,
                                Vec2 size,
                                float header_h,
                                float full_content_h,
                                const ExpanderData& data,
                                const ExpanderInteractiveState& state,
                                const ExpanderStyleConfig& config,
                                const Theme& theme,
                                StyleHost& host) override;

private:
    void update_animation(StyleHost& host);

    bool m_target_expanded{false};
    float m_expand_anim{0.0f};
    std::chrono::steady_clock::time_point m_anim_time{};
};

} // namespace ktui
