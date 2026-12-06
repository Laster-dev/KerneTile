# ToggleButton

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/button/button_logic.hpp>" render-node="RenderToggleButton" style-interface="IButtonStyle" since="v2.0 · v2.3 Pluggable" />

带按下选中锁存状态的开关按钮（基于 `RenderButton` 共享三层架构与 `IButtonStyle`），适合格式工具栏（`B / I / U`）或科学计算器功能锁存键。

## 何时使用

- **推荐使用**：工具栏内需要清晰表达「当前已开启/按下」状态的锁存按钮。
- **替代方案**：设置页中的即时功能开关请使用 [ToggleSwitch](/widgets/input/toggle-switch)。

## 基础示例

```cpp
ktui::State<bool> is_bold{false};

ktui::ToggleButton("加粗")
    .tactile_press(true)
    .bind_two_way(is_bold)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(bool)>` | 值或选中状态发生变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | `""` | 显示或编辑的文本内容 |
| `.checked(...)` | `bool` | `false` | 当前是否处于勾选/选中状态 |
| `.svg_path(...)` | `std::string` | `""` | SVG 路径 data 字符串或内置图标标识 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.tactile_press(...)` | `bool` | `false` | 是否启用触感按压弹簧缩放与倾斜微动效 |
| `.size(...)` | `ButtonSize` | `ButtonSize::Normal` | 预设尺寸规格或控件宽高 |
| `.height(...)` | `float` | `0.0f` | 显式高度（逻辑像素） |
| `.corner_radius(...)` | `float` | `-1.0f` | 统一圆角半径（逻辑像素） |
| `.font_size(...)` | `float` | `0.0f` | 文本字号（逻辑像素） |
| `.svg_xml(...)` | `std::string` | `""` | 完整 SVG XML 字符串 |
| `.svg_file(...)` | `std::string` | `""` | SVG 矢量图标文件路径 |
| `.svg_preserve_color(...)` | `bool` | `false` | 是否保留 SVG 原始多色不被主题覆盖 |
| `.image(...)` | `std::shared_ptr<ImageBuffer>` | `{}` | 已解码的内存图像缓冲区（ImageBuffer） |
| `.image_src(...)` | `std::string` | `""` | 图片文件路径或资源标识 |
| `.image_size(...)` | `float` | `0.0f` | 按钮内配图显示尺寸 |
| `.image_corner_radius(...)` | `float` | `0.0f` | 内部配图圆角半径 |
| `.icon_placement(...)` | `ButtonIconPlacement` | `ButtonIconPlacement::Leading` | 图标相对按钮文字的排布方位（左/右/上/下） |
| `.icon_gap(...)` | `float` | `-1.0f` | 图标与文本之间的像素间距 |
| `.text_wrap(...)` | `bool` | `false` | 按钮文字过长时是否允许自动换行 |
| `.max_width(...)` | `float` | `-1.0f` | 最大宽度约束（逻辑像素） |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.padding(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float all)` | `float all` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float v, float h)` | `float v, float h` | — | 设置内边距（支持单值、双值及四边） |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `ButtonVariant` | `Standard` / `Accent` / `Subtle` / `Danger` |
| `ButtonSize` | `Compact` / `Normal` / `Large` |
| `ButtonIconPlacement` | `Leading` / `Trailing` / `Top` / `Bottom` |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'Button', description: '标准即时触发按钮', link: '/widgets/input/button' },
  { title: 'ToggleSwitch', description: 'Windows 11 设置页开关控件', link: '/widgets/input/toggle-switch' }
]" />
