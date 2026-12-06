# 实战：编写自定义 `IButtonStyle`

本教程带你从零实现一个**全圆角胶囊按钮样式（`PillButtonStyle`）**，演示如何接入 `measure`、`paint` 与 `on_event` 三个核心生命周期钩子。

## 1. 继承 `ktui::IButtonStyle`

```cpp
#include <ktui/ktui.hpp>
#include <algorithm>

class PillButtonStyle : public ktui::IButtonStyle {
public:
    float border_thickness = 1.5f;

    // 步骤 1：决定按钮尺寸
    [[nodiscard]] ktui::Vec2 measure(
        const ktui::ButtonData& data,
        const ktui::ButtonInteractiveState& state,
        const ktui::ButtonStyleConfig& cfg,
        const ktui::BoxConstraints& constraints,
        const ktui::Theme& theme,
        ktui::RenderBox* child_box) override
    {
        (void)state; (void)theme; (void)child_box;
        const float font_sz = cfg.custom_font_size.value_or(14.0f);
        const float h = cfg.custom_height.value_or(38.0f);
        const float text_w = static_cast<float>(data.text.size()) * (font_sz * 0.55f);
        return constraints.constrain({std::max(88.0f, text_w + 36.0f), h});
    }

    // 步骤 2：绘制胶囊背景、描边与居中文字
    void paint(
        ktui::PaintContext& context,
        const ktui::Rect& bounds,
        const ktui::ButtonData& data,
        const ktui::ButtonInteractiveState& state,
        const ktui::ButtonStyleConfig& cfg,
        const ktui::Theme& theme,
        const ktui::SurfaceMaterial* material_override,
        ktui::RenderBox* child_box,
        ktui::StyleHost& host) override
    {
        (void)material_override; (void)child_box; (void)host;

        const bool is_accent = (cfg.variant == ktui::ButtonVariant::Accent);
        ktui::Color bg = is_accent
            ? theme.colors.accent
            : ktui::Color{0.16f, 0.17f, 0.20f, 1.0f};

        if (state.disabled) {
            bg.a *= 0.4f;
        } else if (state.pressed) {
            bg.r *= 0.85f; bg.g *= 0.85f; bg.b *= 0.85f;
        } else if (state.hovered) {
            bg.r = std::min(1.0f, bg.r * 1.12f);
            bg.g = std::min(1.0f, bg.g * 1.12f);
            bg.b = std::min(1.0f, bg.b * 1.12f);
        }

        const float radius = bounds.height * 0.5f;
        context.draw_rounded_rect(bounds, radius, bg);

        if (!is_accent) {
            context.draw_rounded_rect_stroke(
                bounds, radius, ktui::Color{1.0f, 1.0f, 1.0f, 0.18f}, border_thickness);
        }

        if (!data.text.empty()) {
            const float font_sz = cfg.custom_font_size.value_or(14.0f);
            context.draw_text_centered(bounds, data.text, font_sz, ktui::Color::white());
        }
    }

    // 步骤 3：响应逻辑层交互事件并按需驱动动画重绘
    void on_event(
        const ktui::ButtonStyleEvent& ev,
        const ktui::ButtonData& data,
        const ktui::ButtonInteractiveState& state,
        const ktui::ButtonStyleConfig& cfg,
        const ktui::Theme& theme,
        ktui::StyleHost& host) override
    {
        (void)data; (void)state; (void)cfg; (void)theme;
        if (ev.kind == ktui::ButtonStyleEvent::Kind::PressDown ||
            ev.kind == ktui::ButtonStyleEvent::Kind::PointerEnter ||
            ev.kind == ktui::ButtonStyleEvent::Kind::PointerExit) {
            host.request_paint();
        }
    }

    [[nodiscard]] float surface_corner_radius(
        const ktui::ButtonStyleConfig&,
        const ktui::ButtonInteractiveState&,
        const ktui::Theme&) const noexcept override {
        return 999.0f;
    }
};
```

## 2. 注入到应用

```cpp
// 方式 A：全局所有 Button 采用 PillButtonStyle
ktui::use_style<ktui::IButtonStyle, PillButtonStyle>();

// 方式 B：局部作用域内生效
{
    ktui::StyleScopeGuard scope;
    scope.use<ktui::IButtonStyle>(PillButtonStyle{ .border_thickness = 2.0f });
    toolbar = build_toolbar();
}

// 方式 C：仅针对单个按钮覆盖
ktui::Button("开始体验")
    .variant(ktui::ButtonVariant::Accent)
    .style(PillButtonStyle{ .border_thickness = 2.0f });
```

<RelatedLinks :items="[
  { title: 'Button / ToggleButton 控件手册', description: '查阅 ButtonData、ButtonStyleConfig 与完整属性', link: '/widgets/input/button' },
  { title: 'v2.3 三层解耦与可插拔样式', description: '查看全部 45 个可插拔 I*Style 接口清单', link: '/guides/styling/pluggable-styles' }
]" />
