# 2D `Canvas` 与 SDF 矢量绘图

当内置控件无法直接满足自定义可视化（如示波器、音频频谱、CAD 画板、自定义仪表盘或节点连线图）时，可直接使用 **`Canvas`** 控件调用 `PaintContext` 底层 2D 矢量与解析 SDF 绘制原语。

## 交互式 `Canvas` 示例

```cpp
ktui::State<ktui::PointF> cursor{{120.0f, 80.0f}};

ktui::Canvas([cursor](ktui::PaintContext& ctx, const ktui::Rect& bounds) {
    // 1. 圆角底板
    ctx.draw_rounded_rect(bounds, 8.0f, ktui::Color{0.09f, 0.10f, 0.13f, 1.0f});

    // 2. 网格辅助线
    const ktui::Color grid{1.0f, 1.0f, 1.0f, 0.06f};
    for (float x = bounds.x + 24.0f; x < bounds.x + bounds.width; x += 24.0f) {
        ctx.draw_line({x, bounds.y}, {x, bounds.y + bounds.height}, grid, 1.0f);
    }

    // 3. 解析抗锯齿圆形与居中文本
    const ktui::PointF p = cursor.get();
    ctx.draw_circle({bounds.x + p.x, bounds.y + p.y}, 16.0f, ktui::Color{0.0f, 0.58f, 0.96f, 0.85f});
})
.width(380.0f)
.height(220.0f)
.corner_radius(8.0f)
.on_pointer_move([cursor](const ktui::PointerEvent& ev) mutable {
    cursor.set(ev.local_pos);
});
```

## 常用 `PaintContext` 绘制原语

- `draw_rect` / `draw_rounded_rect` / `draw_rounded_rect_stroke`（内置 G2 超椭圆连续圆角）
- `draw_circle` / `draw_line` / `draw_path_fill` / `draw_path_stroke`（解析胶囊 SDF 描边）
- `draw_text` / `draw_text_centered`（线性空间亚像素字体与彩色 Emoji）
- `draw_image`（支持 `frame_revision` 原地复用图集槽位，消除高频离屏刷新频闪）
- `push_clip_rect` / `pop_clip_rect`、`push_opacity` / `pop_opacity`

<RelatedLinks :items="[
  { title: 'Canvas 控件页', description: '查阅 Canvas 完整属性与事件表', link: '/widgets/media/canvas' },
  { title: 'Chart 图表控件', description: '内置折线、柱状、饼图、环形与实时波形', link: '/widgets/media/chart' },
  { title: '编写自定义 RenderBox 控件', description: '封装带布局测量与 .bind() 的可复用控件', link: '/guides/graphics/custom-widgets' }
]" />
