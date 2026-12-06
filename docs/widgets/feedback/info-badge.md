# InfoBadge

<WidgetHeader category="弹窗与状态反馈" header="<ktui/widgets/info_badge/info_badge_logic.hpp>" render-node="RenderInfoBadge" style-interface="IInfoBadgeStyle" since="v2.0 · v2.3 Pluggable" />

紧凑状态徽章与数字未读红点，支持超过 `max_value` 自动格式化为 `99+`。

## 何时使用

- **推荐使用**：未读消息数、待处理任务角标、导航项旁的新功能标记。
- **替代方案**：带文字说明的分类标签云请使用 [Label](/widgets/text/label)。

## 基础示例

```cpp
ktui::HStack {
    ktui::InfoBadge(128).max_value(99).severity(ktui::InfoBadgeSeverity::Critical),
    ktui::InfoBadge("BETA").severity(ktui::InfoBadgeSeverity::Attention)
}
.spacing(8.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.value(...)` | `int` | `-1` | 当前数值或单选项对应的整数值 |
| `.severity(...)` | `InfoBadgeSeverity` | `InfoBadgeSeverity::Attention` | 语义严重程度级别（信息 / 成功 / 警告 / 错误） |
| `.svg_path(...)` | `std::string` | — | SVG 路径 data 字符串或内置图标标识 |
| `.max_value(...)` | `int` | `99` | 数值上限或角标溢出显示阈值（如 99+） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `InfoBadgeSeverity` | `Attention` / `Informational` / `Success` / `Caution` / `Critical` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IInfoBadgeStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IInfoBadgeStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IInfoBadgeStyle, MyCustomStyle>();
```

## 交互与注意事项

常放于 `ZStack + Positioned` 右上角或 `NavigationViewItem::badge(...)` 中。

<RelatedLinks :items="[
  { title: 'ZStack / Positioned', description: '在图片或按钮右上角叠加角标', link: '/widgets/layout/zstack' },
  { title: 'Label', description: '表单与分类标签', link: '/widgets/text/label' }
]" />
