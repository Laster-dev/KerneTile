# Button / ToggleButton

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/button/button_logic.hpp>" render-node="RenderButton / RenderToggleButton" style-interface="IButtonStyle" since="v2.0 · v2.3 Pluggable" />

触发即时命令的标准按钮（`Button`）与带选中锁存状态的开关按钮（`ToggleButton`），支持 4 种 Fluent 2 视觉变体、图文混排、加载态与触感按压。

## 何时使用

- **推荐使用**：主提交操作使用 `ButtonVariant::Accent`（每个视野区域建议仅保留 1 个主操作按钮）。
- **推荐使用**：次要操作使用 `Standard`，工具栏密集按键使用无边框 `Subtle`，删除/格式化等高危操作使用 `Danger`。
- **推荐使用**：需要保持按下选中态（如编辑器 `B / I / U`、科学计算器 `2nd`）使用 `ToggleButton`。
- **替代方案**：设置页里的即时功能开关请使用 [ToggleSwitch](/widgets/input/toggle-switch)。
- **替代方案**：需要附带下拉扩展菜单请使用 [DropDownButton / SplitButton](/widgets/input/dropdown-button)。

## 基础示例

```cpp
ktui::State<bool> is_saving{false};
ktui::State<bool> is_bold{false};

ktui::HStack {
    ktui::Button("保存更改")
        .variant(ktui::ButtonVariant::Accent)
        .tactile_press(true)
        .bind(&ktui::RenderButton::set_loading, is_saving)
        .on_click([is_saving]() mutable { is_saving.set(true); }),

    ktui::Button("取消").variant(ktui::ButtonVariant::Standard),
    ktui::Button("删除").variant(ktui::ButtonVariant::Danger),
    ktui::ToggleButton("加粗").bind_two_way(is_bold)
}
.spacing(8.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_click(...)` | `Fn<void()>` | 点击或键盘激活（Space/Enter）时触发的回调 |
| `.on_double_click(...)` | `Fn<void()>` | 鼠标双击时触发的回调 |
| `.on_press(...)` | `Fn<void()>` | 指针按下瞬间触发的回调 |
| `.on_release(...)` | `Fn<void()>` | 指针按压释放时触发的回调 |
| `.on_checked_change(...)` | `Fn<void(bool)>` | 勾选/选中状态变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | `""` | 显示或编辑的文本内容 |
| `.icon(...)` | `std::string` | `""` | 图标字符或图标标识 |
| `.variant(...)` | `ButtonVariant` | `ButtonVariant::Standard` | 控件视觉外观变体枚举 |
| `.size(...)` | `ButtonSize` | `ButtonSize::Normal` | 预设尺寸规格或控件宽高 |
| `.height(...)` | `float` | `0.0f` | 显式高度（逻辑像素） |
| `.corner_radius(...)` | `float` | `-1.0f` | 统一圆角半径（逻辑像素） |
| `.background_color(...)` | `Color` | — | 背景填充颜色 |
| `.hover_color(...)` | `Color` | — | 鼠标悬停态背景色 |
| `.active_color(...)` | `Color` | — | 鼠标按压激活态背景色 |
| `.text_color(...)` | `Color` | — | 文字前景色 |
| `.border_color(...)` | `Color` | — | 边框颜色 |
| `.border_width(...)` | `float` | `1.0f` | 边框描边宽度（逻辑像素） |
| `.font_size(...)` | `float` | `0.0f` | 文本字号（逻辑像素） |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.loading(...)` | `bool` | `false` | 是否处于加载中状态（禁用点击并显示加载指示） |
| `.focusable(...)` | `bool` | `true` | 是否允许通过 Tab 键或点击获得键盘焦点 |
| `.enable_ripple(...)` | `bool` | `true` | 是否启用点击水波纹动效 |
| `.tactile_press(...)` | `bool` | `false` | 是否启用触感按压弹簧缩放与倾斜微动效 |
| `.tactile_press_scale(...)` | `float` | `0.962f` | 按压瞬间缩放比例 |
| `.tactile_tilt_shift(...)` | `float` | `3.0f` | 按压点偏移倾斜幅度 |
| `.svg_path(...)` | `std::string` | `""` | SVG 路径 data 字符串或内置图标标识 |
| `.toggleable(...)` | `bool` | `false` | 是否允许作为开关锁存按钮切换选中态 |
| `.checked(...)` | `bool` | `false` | 当前是否处于勾选/选中状态 |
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
| `.style_factory(StyleFactory<IButtonStyle> factory)` | `StyleFactory<IButtonStyle> factory` | — | 为当前单控件注入自定义样式工厂函数 |
| `.padding(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float all)` | `float all` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float v, float h)` | `float v, float h` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float t, float r, float b, float l)` | `float t, float r, float b, float l` | — | 设置内边距（支持单值、双值及四边） |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `ButtonVariant` | `Standard` / `Accent` / `Subtle` / `Danger` |
| `ButtonSize` | `Compact` / `Normal` / `Large` |
| `ButtonIconPlacement` | `Leading` / `Trailing` / `Top` / `Bottom` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IButtonStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IButtonStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IButtonStyle, MyCustomStyle>();
```

## 交互与注意事项

支持完整键盘无障碍：`Tab` 聚焦后按 `Space` 或 `Enter` 触发 `ButtonStyleEvent::Kind::Activate` 并播放按压反馈。

<RelatedLinks :items="[
  { title: '实战：编写自定义 IButtonStyle', description: '手把手定制全新按钮几何与动画风格', link: '/guides/styling/custom-style-tutorial' },
  { title: 'DropDownButton / SplitButton', description: '带下拉菜单的操作按钮', link: '/widgets/input/dropdown-button' }
]" />
