# 编写自定义 `RenderBox` 控件

如果你需要封装一个拥有独立布局测量、事件处理与 `.bind()` 响应式能力的可复用控件，只需实现 `RenderBox` 子类并配合 `FluentMixin` 暴露流式 DSL。

## 1. 实现渲染节点（`RenderBox`）

```cpp
#include <ktui/tree/render_box.hpp>
#include <ktui/binding/binding.hpp>
#include <algorithm>

class RenderStatusDot : public ktui::RenderBox {
public:
    void set_active(bool active) {
        if (m_active == active) return;
        m_active = active;
        mark_needs_paint(); // 仅标记当前节点瓦片重绘，不触发重排
    }

    void set_diameter(float d) {
        if (m_diameter == d) return;
        m_diameter = d;
        mark_needs_layout(); // 尺寸变化时才请求重排
    }

    void perform_layout(const ktui::BoxConstraints& constraints) override {
        m_size = constraints.constrain({m_diameter, m_diameter});
    }

    void paint(ktui::PaintContext& ctx, const ktui::PointF& offset) override {
        const float r = std::min(m_size.x, m_size.y) * 0.5f;
        const ktui::PointF center{offset.x + r, offset.y + r};
        const ktui::Color col = m_active
            ? ktui::Color{0.18f, 0.82f, 0.45f, 1.0f}
            : ktui::Color{0.55f, 0.58f, 0.62f, 0.65f};
        ctx.draw_circle(center, r, col);
    }

private:
    bool  m_active{false};
    float m_diameter{12.0f};
};
```

## 2. 暴露流式 DSL 描述符（`FluentMixin`）

```cpp
class StatusDot : public ktui::FluentMixin<StatusDot, RenderStatusDot> {
public:
    explicit StatusDot(bool active = false) : m_active(active) {}

    KTUI_FLUENT_PROP(StatusDot, active, bool, m_active)
    KTUI_FLUENT_PROP(StatusDot, diameter, float, m_diameter)

    std::unique_ptr<ktui::RenderNode> create_render_node() const override {
        auto node = std::make_unique<RenderStatusDot>();
        node->set_active(m_active);
        node->set_diameter(m_diameter);
        apply_bindings(*node);
        return node;
    }

private:
    bool  m_active{false};
    float m_diameter{12.0f};
};
```

## 3. 使用自定义控件

```cpp
ktui::State<bool> connected{true};

ktui::HStack {
    StatusDot().diameter(10.0f).bind(&RenderStatusDot::set_active, connected),
    ktui::Text("服务在线")
}
.align_items(ktui::AlignItems::Center)
.spacing(8.0f);
```

## 工程守则

1. **区分 `mark_needs_paint()` 与 `mark_needs_layout()`**：视觉状态改变绝不触发不必要的布局重算。
2. **零异常与零 RTTI**：不要在自定义控件中使用 `try/catch/throw` 或 `dynamic_cast`。
3. **如需多主题换皮**：参照 [v2.3 可插拔样式指南](/guides/styling/pluggable-styles) 抽离 `IMyWidgetStyle` 并通过 `StyleRegistry::create<...>()` 解析。

<RelatedLinks :items="[
  { title: 'Presentation & RenderTree API', description: '查阅 RenderNode、RenderBox 与 PaintContext 签名', link: '/api/presentation' },
  { title: 'v2.3 三层解耦与可插拔样式', description: '将自定义控件接入 StyleRegistry', link: '/guides/styling/pluggable-styles' }
]" />
