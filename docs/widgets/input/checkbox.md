# Checkbox

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/checkbox/checkbox_logic.hpp>" render-node="RenderCheckbox" style-interface="ICheckboxStyle" since="v2.0 · v2.3 Pluggable" />

复选框控件，支持标准二态勾选以及面向树形/批量选择的三态半选（`CheckState::Indeterminate`）。

## 何时使用

- **推荐使用**：表单中允许用户独立勾选 0 个、1 个或多个选项，或批量操作中的全选/半选状态。
- **替代方案**：即时生效的物理开关偏好（如「深色模式」「窗口置顶」）优先使用 [ToggleSwitch](/widgets/input/toggle-switch)。

## 基础示例

```cpp
ktui::State<bool> agree{false};

ktui::Checkbox("我已阅读并同意许可协议")
    .bind_two_way(agree)
    .on_change([](bool checked) { /* 状态变化 */ })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(bool)>` | 值或选中状态发生变化时触发的回调 |
| `.on_state_change(...)` | `Fn<void(CheckState)>` | 三态复选框状态（未选/选中/半选）变更回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.label(...)` | `std::string` | `""` | 旁侧说明标签文本 |
| `.checked(...)` | `bool` | `false` | 当前是否处于勾选/选中状态 |
| `.state(...)` | `CheckState` | `CheckState::Unchecked` | 当前状态枚举（如三态复选框或进度条状态） |
| `.three_state(...)` | `bool` | `false` | 是否开启三态模式 |
| `.is_three_state(...)` | `bool` | `false` | 是否启用未选/选中/半选三态切换 |
| `.size(...)` | `float` | `0.0f` | 预设尺寸规格或控件宽高 |
| `.corner_radius(...)` | `float` | `3.0f` | 统一圆角半径（逻辑像素） |
| `.background_color(...)` | `Color` | — | 背景填充颜色 |
| `.checked_background_color(...)` | `Color` | — | 选中状态下的填充背景色 |
| `.border_color(...)` | `Color` | — | 边框颜色 |
| `.check_mark_color(...)` | `Color` | — | 勾选对勾图标颜色 |
| `.text_color(...)` | `Color` | — | 文字前景色 |
| `.font_size(...)` | `float` | `13.0f` | 文本字号（逻辑像素） |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `CheckState` | `Unchecked` / `Checked` / `Indeterminate` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ICheckboxStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ICheckboxStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ICheckboxStyle, MyCustomStyle>();
```

## 交互与注意事项

勾选勾号采用解析胶囊 SDF 路径绘制，任意 DPI 缩放下边缘无锯齿。

<RelatedLinks :items="[
  { title: 'ToggleSwitch', description: '即时生效的开关控件', link: '/widgets/input/toggle-switch' },
  { title: 'Radio 家族', description: '互斥单选控件', link: '/widgets/input/radio' }
]" />
