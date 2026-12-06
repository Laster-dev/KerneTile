#pragma once

#include "command_bar_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace ktui {

class PaintContext;
struct BoxConstraints;

// CommandBar 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedCommandBarStyle {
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

// CommandBar 主题样式解析器 (Style Layer)
class CommandBarStyleResolver {
public:
    [[nodiscard]] static ResolvedCommandBarStyle resolve(const Theme& theme) noexcept;
};

// CommandBar 视觉样式配置 (Style Layer)
struct CommandBarStyleConfig {
    CommandBarDefaultLabelPosition label_position{CommandBarDefaultLabelPosition::Right};
    float width{0.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
};

// CommandBar 排版输出结果
struct CommandBarLayoutResult {
    Vec2 size{0.0f, 40.0f};
    std::vector<CommandBarSlot> slots;
    size_t visible_primary_count{0};
    float content_max_x{0.0f};
};

// 可插拔 CommandBar 样式接口 (Style Layer)
class ICommandBarStyle {
public:
    virtual ~ICommandBarStyle() = default;

    [[nodiscard]] virtual CommandBarLayoutResult layout(
        const std::string& content_text,
        const std::vector<CommandBarItem>& primary,
        const std::vector<CommandBarItem>& secondary,
        const CommandBarStyleConfig& config,
        const BoxConstraints& constraints) const = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const std::string& content_text,
                       const std::vector<CommandBarItem>& primary,
                       const CommandBarLayoutResult& layout_res,
                       const CommandBarInteractiveState& state,
                       const CommandBarStyleConfig& config,
                       const Theme& theme) = 0;
};

// 默认内置 Fluent 2 / WinUI 3 CommandBar 样式
class FluentCommandBarStyle : public ICommandBarStyle {
public:
    [[nodiscard]] CommandBarLayoutResult layout(
        const std::string& content_text,
        const std::vector<CommandBarItem>& primary,
        const std::vector<CommandBarItem>& secondary,
        const CommandBarStyleConfig& config,
        const BoxConstraints& constraints) const override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const std::string& content_text,
               const std::vector<CommandBarItem>& primary,
               const CommandBarLayoutResult& layout_res,
               const CommandBarInteractiveState& state,
               const CommandBarStyleConfig& config,
               const Theme& theme) override;
};

} // namespace ktui
