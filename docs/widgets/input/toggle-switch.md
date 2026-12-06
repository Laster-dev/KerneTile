# ToggleSwitch

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/toggle_switch/toggle_switch_logic.hpp>" render-node="RenderToggleSwitch" style-interface="IToggleSwitchStyle" since="v2.0 · v2.3 Pluggable" />

Windows 11 设置页标准物理开关控件，带凹槽内阴影、按压拉长弹簧动画与自定义开/关文案。

## 何时使用

- **推荐使用**：切换后**立即生效**的二元功能开关（如深色模式、硬件加速、消息通知）。
- **替代方案**：需要点击底部「提交/保存」按钮才生效的表单勾选项，请使用 [Checkbox](/widgets/input/checkbox)。

## 基础示例

```cpp
ktui::State<bool> auto_update{true};

ktui::ToggleSwitch("自动检查更新")
    .on_content("已开启")
    .off_content("已关闭")
    .bind_two_way(auto_update)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(bool)>` | 值或选中状态发生变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.checked(...)` | `bool` | `false` | 当前是否处于勾选/选中状态 |
| `.label(...)` | `std::string` | `""` | 旁侧说明标签文本 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.track_width(...)` | `float` | `40.0f` | 开关轨道宽度 |
| `.track_height(...)` | `float` | `20.0f` | 滑动条或进度条轨道高度 |
| `.font_size(...)` | `float` | `13.0f` | 文本字号（逻辑像素） |
| `.gap(...)` | `float` | `8.0f` | 图标与文字或控件内部元素的间距（逻辑像素） |
| `.inset_shadow(...)` | `bool` | `false` | 是否启用凹槽内阴影质感 |
| `.header(...)` | `std::string` | `""` | 控件上方的标题文案或头部自定义控件 |
| `.on_content(...)` | `std::string` | `""` | 开关开启状态旁显示的辅助文案 |
| `.off_content(...)` | `std::string` | `""` | 开关关闭状态旁显示的辅助文案 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.track_size(float w, float h)` | `float w, float h` | — | 同时设置开关轨道宽度与高度 |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IToggleSwitchStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IToggleSwitchStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IToggleSwitchStyle, MyCustomStyle>();
```

## 交互与注意事项

支持左右滑动手势切换以及点击切换。

<RelatedLinks :items="[
  { title: 'SettingsCard', description: '常与 ToggleSwitch 搭配构建设置页条目', link: '/widgets/collections/settings-card' },
  { title: 'Checkbox', description: '多选与三态勾选框', link: '/widgets/input/checkbox' }
]" />
