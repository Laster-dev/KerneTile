# Box

<WidgetHeader category="布局与容器" header="<ktui/widgets/box/box_logic.hpp>" render-node="RenderBoxContainer" style-interface="IBoxStyle" since="v2.0 · v2.3 Pluggable" />

通用视觉盒容器，提供背景填充、圆角、边框、Fluent 卡片材质、剪裁、固定/最值尺寸约束及点击交互。

## 何时使用

- **推荐使用**：需要将一组内容包装为 Fluent 2 卡片（`.theme_card(true)`）或带圆角/边框的视觉面板。
- **推荐使用**：需要显式限制子控件的宽高、最小/最大尺寸或开启剪裁（`clip_content`）。
- **替代方案**：仅需要纯内边距或居中对齐且无背景/边框时，优先使用更轻量的 [Padding](/widgets/layout/padding) 或 [Align / Center](/widgets/layout/align)。
- **替代方案**：标准设置页条目优先使用 [SettingsCard](/widgets/collections/settings-card)。

## 基础示例

```cpp
ktui::Box {
    ktui::VStack {
        ktui::Text("性能快照").font_size(15.0f).font_weight(ktui::FontWeight::SemiBold),
        ktui::Text("内存占用 8.2 MB · 静止 CPU 0%").font_size(13.0f)
    }
    .spacing(6.0f)
}
.theme_card(true)
.corner_radius(8.0f)
.padding(14.0f, 16.0f)
.pointer_reveal(true)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_click(...)` | `std::function<void()>` | 点击或键盘激活（Space/Enter）时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.width(...)` | `float` | `-1.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `-1.0f` | 显式高度（逻辑像素） |
| `.background_color(...)` | `Color` | `Color::transparent()` | 背景填充颜色 |
| `.background(...)` | `Color` | `Color::transparent()` | 背景填充颜色 |
| `.border_color(...)` | `Color` | `Color::transparent()` | 边框颜色 |
| `.border_width(...)` | `float` | `0.0f` | 边框描边宽度（逻辑像素） |
| `.corner_radius(...)` | `float` | `0.0f` | 统一圆角半径（逻辑像素） |
| `.theme_card(...)` | `bool` | `false` | 是否一键应用 Fluent 2 自适应深浅色卡片材质 |
| `.directional_rim(...)` | `bool` | `false` | 是否开启光源方向性高光边框 |
| `.rim_light_dir(...)` | `Vec2` | `-0.18f, -0.98f` | 方向性高光光源入射角度 |
| `.rim_intensity(...)` | `float` | `1.0f` | 方向性高光边框亮度系数 |
| `.rim_inner_glow(...)` | `float` | `0.35f` | 方向性高光边框内发光强度 |
| `.acrylic_grain(...)` | `bool` | `false` | 是否启用亚克力微颗粒噪点质感 |
| `.grain_amount(...)` | `float` | `0.028f` | 亚克力微颗粒噪点强度 |
| `.grain_scale(...)` | `float` | `1.0f` | 亚克力微颗粒纹理缩放比例 |
| `.inset_shadow(...)` | `bool` | `false` | 是否启用凹槽内阴影质感 |
| `.inset_shadow_blur(...)` | `float` | `6.0f` | 凹槽内阴影模糊半径 |
| `.inset_shadow_spread(...)` | `float` | `0.0f` | 凹槽内阴影扩散范围 |
| `.inset_shadow_offset(...)` | `Vec2` | `0.0f, 2.0f` | 凹槽内阴影偏移量 |
| `.inset_shadow_color(...)` | `Color` | `Color::transparent()` | 凹槽内阴影颜色 |
| `.tactile_press(...)` | `bool` | `false` | 是否启用触感按压弹簧缩放与倾斜微动效 |
| `.tactile_press_scale(...)` | `float` | `0.968f` | 按压瞬间缩放比例 |
| `.tactile_tilt_shift(...)` | `float` | `3.5f` | 按压点偏移倾斜幅度 |
| `.concentric_inner(...)` | `bool` | `false` | 是否启用同心内圆角计算 |
| `.concentric_min_radius(...)` | `float` | `2.0f` | 同心内圆角最小半径下限 |
| `.clip_content(...)` | `bool` | `true` | 是否按圆角边界裁剪超出容器的子内容 |
| `.min_width(...)` | `float` | `-1.0f` | 最小宽度约束（逻辑像素） |
| `.max_width(...)` | `float` | `-1.0f` | 最大宽度约束（逻辑像素） |
| `.min_height(...)` | `float` | `-1.0f` | 最小高度约束（逻辑像素） |
| `.max_height(...)` | `float` | `-1.0f` | 最大高度约束（逻辑像素） |
| `.alignment(...)` | `std::optional<Alignment>` | `std::nullopt` | 内部子内容对齐方式 |
| `.align(...)` | `std::optional<Alignment>` | `std::nullopt` | 交叉轴对齐方式（align_items 的简写） |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.pointer_reveal(...)` | `bool` | `false` | 是否启用鼠标移动光晕跟随效果（Pointer Reveal） |
| `.corner_radii(...)` | `std::optional<std::array<float, 4>>` | `std::nullopt` | 四角独立圆角半径（左上、右上、右下、左下） |
| `.draw_bottom_border(...)` | `bool` | `true` | 是否绘制底部分割边框 |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.border(Color c, float w = 1.0f)` | `Color c, float w = 1.0f` | — | 同时设置边框颜色与描边宽度 |
| `.padding(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float all)` | `float all` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float v, float h)` | `float v, float h` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float t, float r, float b, float l)` | `float t, float r, float b, float l` | — | 设置内边距（支持单值、双值及四边） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IBoxStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IBoxStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IBoxStyle, MyCustomStyle>();
```

## 交互与注意事项

`Box` 默认 `clip_content(true)`；若内部包含大字号（`>= 28px`）文字，请勿硬编码过小 `.height(...)` 以免上下被裁切。

<RelatedLinks :items="[
  { title: 'SettingsCard', description: 'WinUI 3 标准设置页条目卡片', link: '/widgets/collections/settings-card' },
  { title: '高工艺渲染与表面材质', description: '了解 directional_rim、inset_shadow 等材质参数', link: '/guides/styling/materials-and-polish' }
]" />
