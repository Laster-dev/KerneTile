#pragma once

#include "content_dialog_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <chrono>
#include <vector>

namespace ktui {

// 对话框通用样式配置 (Style Layer)
struct ContentDialogStyleConfig {
    float width{420.0f};
    bool directional_rim{false};
    bool acrylic_grain{false};
    float content_widget_height{0.0f};
};

// 对话框按钮命中区域（由样式层排版输出，供逻辑层处理点击与悬停）
struct ContentDialogButtonHit {
    Rect rect;
    ContentDialogResult result{ContentDialogResult::None};
};

struct ResolvedContentDialogStyle {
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

class ContentDialogStyleResolver {
public:
    [[nodiscard]] static ResolvedContentDialogStyle resolve(const Theme& theme) noexcept;
};

// ==============================================================================
// IContentDialogStyle — 可插拔对话框样式抽象接口
// 掌管：尺寸测量、入场/退场动效、Smoke 遮罩、阴影、标题正文排版与底部按钮区绘制
// ==============================================================================
class IContentDialogStyle {
public:
    virtual ~IContentDialogStyle() = default;

    [[nodiscard]] virtual Vec2 measure(const ContentDialogData& data,
                                       const ContentDialogStyleConfig& cfg,
                                       const BoxConstraints& constraints,
                                       Vec2 window_size,
                                       const Theme& theme) const = 0;

    // 返回 true 表示关闭动画已结束、可安全卸载浮层
    virtual bool paint(PaintContext& ctx,
                       const Rect& bounds,
                       Vec2 live_dialog_pos,
                       Vec2 live_window_size,
                       const ContentDialogData& data,
                       const ContentDialogInteractiveState& state,
                       const ContentDialogStyleConfig& cfg,
                       const Theme& theme,
                       std::vector<ContentDialogButtonHit>& out_buttons,
                       StyleHost& host) = 0;

    virtual void on_begin_close(StyleHost& host) { host.request_paint(); }
};

// ==============================================================================
// FluentContentDialogStyle — 框架内置默认 WinUI 3 / Fluent 2 模态对话框样式
// ==============================================================================
class FluentContentDialogStyle : public IContentDialogStyle {
public:
    FluentContentDialogStyle() : m_open_start(std::chrono::steady_clock::now()) {}
    ~FluentContentDialogStyle() override = default;

    [[nodiscard]] Vec2 measure(const ContentDialogData& data,
                               const ContentDialogStyleConfig& cfg,
                               const BoxConstraints& constraints,
                               Vec2 window_size,
                               const Theme& theme) const override;

    bool paint(PaintContext& ctx,
               const Rect& bounds,
               Vec2 live_dialog_pos,
               Vec2 live_window_size,
               const ContentDialogData& data,
               const ContentDialogInteractiveState& state,
               const ContentDialogStyleConfig& cfg,
               const Theme& theme,
               std::vector<ContentDialogButtonHit>& out_buttons,
               StyleHost& host) override;

    void on_begin_close(StyleHost& host) override;

private:
    static std::vector<std::string> wrap_lines(const std::string& text, float font_size, float max_w);

    float m_open_progress{0.0f};
    std::chrono::steady_clock::time_point m_open_start;
    bool m_closing{false};
    bool m_close_finished{false};
    std::chrono::steady_clock::time_point m_close_start{};
};

} // namespace ktui
