# Svg

<WidgetHeader category="媒体与图表" header="<ktui/widgets/svg/svg_logic.hpp>" render-node="RenderSvg" style-interface="ISvgStyle" since="v2.0 · v2.3 Pluggable" />

轻量级矢量图形与图标控件，支持直接传入 SVG Path `d` 字符串或完整 SVG XML，任意 DPI 下锐利无锯齿。

## 何时使用

- **推荐使用**：工具栏图标、状态插画、可旋转徽标与随主题色动态着色的矢量图形。
- **替代方案**：复杂照片或位图纹理请使用 [Image](/widgets/media/image)。

## 基础示例

```cpp
ktui::Svg()
    .path("M12 2L2 7l10 5 10-5-10-5z")
    .viewbox_size(24.0f)
    .width(28.0f)
    .height(28.0f)
    .tint(ktui::ThemeContext::current().colors.accent)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.src(...)` | `std::string` | `""` | 图片文件本地路径 |
| `.xml(...)` | `std::string` | `""` | SVG XML 字符串 |
| `.path(...)` | `std::string` | `""` | SVG 矢量路径 data 字符串（d 属性）或文件路径 |
| `.viewbox_size(...)` | `float` | `24.0f` | SVG 坐标系 viewBox 基准尺寸 |
| `.stroke_width(...)` | `float` | `0.0f` | SVG 路径或环形弧线描边宽度 |
| `.fill(...)` | `bool` | `true` | SVG 路径是否采用填充模式（否则为描边模式） |
| `.preserve_color(...)` | `bool` | `false` | 是否保留 SVG 原始多色（不被 tint 覆盖） |
| `.width(...)` | `float` | `20.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `20.0f` | 显式高度（逻辑像素） |
| `.tint(...)` | `Color` | `0.0f, 0.0f, 0.0f, -1.0f` | 图像或矢量图标整体着色颜色 |
| `.rotation(...)` | `float` | `0.0f` | 矢量图形顺时针旋转角度（弧度） |
| `.size(float s)` | `float s` | — | 同时设置控件宽高或预设尺寸规格 |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ISvgStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ISvgStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ISvgStyle, MyCustomStyle>();
```

## 交互与注意事项

支持 `.bind(&RenderSvg::set_rotation, angle_state)` 实现流畅矢量旋转动画。

<RelatedLinks :items="[
  { title: 'Image 位图控件', description: 'PNG/JPG/BMP/GIF 图像渲染', link: '/widgets/media/image' },
  { title: 'Canvas 自由绘图', description: '复杂动态 2D 矢量绘图', link: '/widgets/media/canvas' }
]" />
