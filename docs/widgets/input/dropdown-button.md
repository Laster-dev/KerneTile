# DropDownButton / SplitButton

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/dropdown_button/dropdown_button_logic.hpp>" render-node="RenderDropDownButton / RenderSplitButton" style-interface="IDropDownButtonStyle / ISplitButtonStyle" since="v2.0 · v2.3 Pluggable" />

`DropDownButton` 点击后展开下拉菜单；`SplitButton` 将左侧主执行动作与右侧下拉扩展菜单分离。

## 何时使用

- **推荐使用**：一组同源导出/创建命令（如「导出为 PNG / SVG / PDF」）适合 `DropDownButton`。
- **推荐使用**：存在高频默认动作但同时提供次选变体（如「运行」+ 下拉「以调试模式运行」）适合 `SplitButton`。
- **替代方案**：用于表单枚举值选择并回显当前选中项时，请使用 [ComboBox](/widgets/input/combobox)。

## 基础示例

```cpp
ktui::SplitButton("构建并运行")
    .accent(true)
    .on_click([]() { /* 默认构建 */ })
    .items({
        ktui::MenuFlyoutItem("仅构建 (Release)").on_click([]() {}),
        ktui::MenuFlyoutItem("清理并重新构建").on_click([]() {})
    })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.items_builder(...)` | `Fn<std::vector<MenuFlyoutItem>()>` | 弹出时动态生成菜单项列表的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | `FrameworkStrings::current().save` | 显示或编辑的文本内容 |
| `.svg_path(...)` | `std::string` | `""` | SVG 路径 data 字符串或内置图标标识 |
| `.items(...)` | `std::vector<MenuFlyoutItem>` | — | 下拉选项、菜单项或子卡片集合 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.tactile_press(...)` | `bool` | `false` | 是否启用触感按压弹簧缩放与倾斜微动效 |
| `.variant(...)` | `ButtonVariant` | `ButtonVariant::Standard` | 控件视觉外观变体枚举 |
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

## 可插拔样式（v2.3）

本控件支持通过 `IDropDownButtonStyle / ISplitButtonStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IDropDownButtonStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IDropDownButtonStyle, MyCustomStyle>();
```

## 交互与注意事项

弹出菜单自动复用 `MenuFlyout` 渲染与重度背景模糊。

<RelatedLinks :items="[
  { title: 'MenuFlyout', description: '查阅 MenuFlyoutItem 快捷键、复选与子菜单用法', link: '/widgets/menus/menu-flyout' },
  { title: 'Button / ToggleButton', description: '标准触发按钮', link: '/widgets/input/button' }
]" />
