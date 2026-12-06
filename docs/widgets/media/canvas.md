# Canvas

<WidgetHeader category="媒体与图表" header="<ktui/widgets/canvas/canvas_logic.hpp>" render-node="RenderCanvas" since="v1.6" />

2D 自由矢量绘图画布，直接暴露 `PaintContext` 绘制原语与指针事件回调，在 GPU Compute 与 CPU 瓦片光栅器上同源渲染。

## 何时使用

- **推荐使用**：自定义波形图、节点连线编辑器、涂鸦画板、游戏小地图或特殊可视化组件。
- **替代方案**：标准折线/柱状/饼图/环形/波形图表请直接使用开箱即用的 [Chart](/widgets/media/chart)。

## 基础示例

```cpp
ktui::Canvas([](ktui::PaintContext& ctx, const ktui::Rect& b) {
    ctx.draw_rounded_rect(b, 8.0f, ktui::Color{0.10f, 0.11f, 0.14f, 1.0f});
    ctx.draw_circle({b.x + b.width * 0.5f, b.y + b.height * 0.5f},
                    36.0f, ktui::Color{0.0f, 0.55f, 0.95f, 0.9f});
})
.width(320.0f)
.height(180.0f)
.corner_radius(8.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_paint(...)` | `std::function<void(PaintContext&, Vec2)>` | 画布重绘时执行的 2D 矢量绘制回调 |
| `.on_pointer_down(...)` | `std::function<void(const PointerEvent&, Vec2)>` | 指针（鼠标/触控）按下时触发的回调 |
| `.on_pointer_move(...)` | `std::function<void(const PointerEvent&, Vec2)>` | 指针在控件内移动时触发的回调 |
| `.on_pointer_up(...)` | `std::function<void(const PointerEvent&, Vec2)>` | 指针释放时触发的回调 |
| `.on_pointer_hover(...)` | `std::function<void(const PointerEvent&, Vec2)>` | 指针在控件内悬停移动时触发的回调 |
| `.on_pointer_exit(...)` | `std::function<void()>` | 指针移出控件区域时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.width(...)` | `float` | `-1.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `240.0f` | 显式高度（逻辑像素） |
| `.background_color(...)` | `Color` | — | 背景填充颜色 |
| `.background(...)` | `Color` | — | 背景填充颜色 |
| `.border_color(...)` | `Color` | — | 边框颜色 |
| `.border_width(...)` | `float` | `1.0f` | 边框描边宽度（逻辑像素） |
| `.corner_radius(...)` | `float` | `8.0f` | 统一圆角半径（逻辑像素） |
| `.clip_content(...)` | `bool` | `true` | 是否按圆角边界裁剪超出容器的子内容 |
| `.auto_repaint_on_input(...)` | `bool` | `true` | 指针输入变化时是否自动触发重绘 |
| `.cursor(...)` | `CursorShape` | `CursorShape::Arrow` | 鼠标悬停时显示的光标形状 |
| `.revision(...)` | `uint64_t` | `0` | 图像帧版本号（用于原地复用纹理图集槽位防频闪） |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |

<!-- @ktui-auto-api-end -->

## 交互与注意事项

详见 [2D Canvas 与 SDF 矢量绘图指南](/guides/graphics/canvas-and-sdf)。

<RelatedLinks :items="[
  { title: 'Chart 图表控件', description: '开箱即用的 5 合 1 矢量图表', link: '/widgets/media/chart' },
  { title: '2D Canvas 绘图指南', description: '了解 PaintContext 全部绘制原语', link: '/guides/graphics/canvas-and-sdf' }
]" />
