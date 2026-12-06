# SplitButton

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/dropdown_button/dropdown_button_logic.hpp>" render-node="RenderSplitButton" style-interface="ISplitButtonStyle" since="v2.0 · v2.3 Pluggable" />

双区拆分按钮：左侧为高频默认主操作区，右侧为独立下拉扩展菜单触发区。

## 何时使用

- **推荐使用**：存在明确默认动作且附带多种执行变体（如「构建」+ 下拉「清理并构建 / 仅生成 SDK」）。
- **替代方案**：无默认主动作、点击整体仅弹出菜单请使用 [DropDownButton](/widgets/input/dropdown-button)。

## 基础示例

```cpp
ktui::SplitButton("运行")
    .accent(true)
    .on_click([]() { /* 默认运行 */ })
    .items({
        ktui::MenuFlyoutItem("调试运行").on_click([]() {}),
        ktui::MenuFlyoutItem("性能分析").on_click([]() {})
    })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_click(...)` | `Fn<void()>` | 点击或键盘激活（Space/Enter）时触发的回调 |
| `.items_builder(...)` | `Fn<std::vector<MenuFlyoutItem>()>` | 弹出时动态生成菜单项列表的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | `FrameworkStrings::current().save` | 显示或编辑的文本内容 |
| `.svg_path(...)` | `std::string` | `""` | SVG 路径 data 字符串或内置图标标识 |
| `.accent(...)` | `bool` | `false` | 是否以主题强调色（Accent）样式渲染 |
| `.items(...)` | `std::vector<MenuFlyoutItem>` | — | 下拉选项、菜单项或子卡片集合 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.tactile_press(...)` | `bool` | `false` | 是否启用触感按压弹簧缩放与倾斜微动效 |
| `.size(...)` | `ButtonSize` | `ButtonSize::Normal` | 预设尺寸规格或控件宽高 |
| `.svg_xml(...)` | `std::string` | `""` | 完整 SVG XML 字符串 |
| `.svg_file(...)` | `std::string` | `""` | SVG 矢量图标文件路径 |
| `.svg_preserve_color(...)` | `bool` | `false` | 是否保留 SVG 原始多色不被主题覆盖 |
| `.image(...)` | `std::shared_ptr<ImageBuffer>` | `{}` | 已解码的内存图像缓冲区（ImageBuffer） |
| `.image_src(...)` | `std::string` | `""` | 图片文件路径或资源标识 |
| `.image_size(...)` | `float` | `0.0f` | 按钮内配图显示尺寸 |
| `.image_corner_radius(...)` | `float` | `0.0f` | 内部配图圆角半径 |
| `.icon_placement(...)` | `ButtonIconPlacement` | `ButtonIconPlacement::Leading` | 图标相对按钮文字的排布方位（左/右/上/下） |
| `.icon_gap(...)` | `float` | `-1.0f` | 图标与文本之间的像素间距 |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.items(std::initializer_list<MenuFlyoutItem> list)` | `std::initializer_list<MenuFlyoutItem> list` | — | 设置子项/下拉选项/菜单项列表 |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'DropDownButton', description: '纯下拉菜单按钮', link: '/widgets/input/dropdown-button' },
  { title: 'MenuFlyout', description: '菜单项与快捷键配置', link: '/widgets/menus/menu-flyout' }
]" />
