# Image

<WidgetHeader category="媒体与图表" header="<ktui/widgets/image/image_logic.hpp>" render-node="RenderImage" style-interface="IImageStyle" since="v2.0 · v2.3 Pluggable" />

原生内置位图与动图展示控件，零外部图形库依赖，直接解码 PNG、JPG、BMP 与 GIF 动图。

## 何时使用

- **推荐使用**：展示本地或内存中的图片资源、缩略图、封面图与 GIF 动画。
- **替代方案**：单色/多色矢量图标请优先使用无损缩放的 [Svg](/widgets/media/svg)。

## 基础示例

```cpp
ktui::Image("assets/banner.png")
    .width(320.0f)
    .height(180.0f)
    .stretch(ktui::ImageStretch::UniformToFill)
    .corner_radius(8.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.source(...)` | `std::shared_ptr<ImageBuffer>` | `{}` | 图片路径或数据源 |
| `.src(...)` | `std::string` | `""` | 图片文件本地路径 |
| `.bmp_path(...)` | `std::string` | `""` | BMP 位图文件路径 |
| `.max_dim(...)` | `uint32_t` | `2048` | 加载大图时的最大边长限制（超出自动降采样） |
| `.auto_play(...)` | `bool` | `true` | GIF 动图加载后是否自动播放 |
| `.width(...)` | `float` | `0.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `0.0f` | 显式高度（逻辑像素） |
| `.stretch(...)` | `ImageStretch` | `ImageStretch::Uniform` | 图片在容器内的缩放与裁剪模式 |
| `.corner_radius(...)` | `float` | `0.0f` | 统一圆角半径（逻辑像素） |
| `.tint(...)` | `Color` | `1.0f, 1.0f, 1.0f, 1.0f` | 图像或矢量图标整体着色颜色 |
| `.opacity(...)` | `float` | `1.0f` | 控件整体不透明度（0.0 ~ 1.0） |
| `.border_color(...)` | `Color` | `0.0f, 0.0f, 0.0f, 0.0f` | 边框颜色 |
| `.border_width(...)` | `float` | `0.0f` | 边框描边宽度（逻辑像素） |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.border(Color c, float w = 1.0f)` | `Color c, float w = 1.0f` | — | 同时设置边框颜色与描边宽度 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `ImageStretch` | `None` / `Fill` / `Uniform` / `UniformToFill` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IImageStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IImageStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IImageStyle, MyCustomStyle>();
```

## 交互与注意事项

借助 `max_dim` 自动降采样，加载超高分辨率相机照片时不会撑爆应用内存。

<RelatedLinks :items="[
  { title: 'Svg 矢量图形', description: '无损矢量图标与路径渲染', link: '/widgets/media/svg' },
  { title: 'PersonPicture', description: '带在线状态角标的用户头像', link: '/widgets/media/person-picture' }
]" />
