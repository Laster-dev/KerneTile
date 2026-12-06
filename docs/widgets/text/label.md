# Label

<WidgetHeader category="文本与数值输入" header="<ktui/widgets/label/label_logic.hpp>" render-node="RenderLabel" style-interface="ILabelStyle" since="v2.0 · v2.3 Pluggable" />

语义化标签与药丸（Pill）徽标控件，支持图标前缀、必填星号标记与多种语义变体。

## 何时使用

- **推荐使用**：表单字段名称（可配 `.required(true)` 显示必填标记）或标签云里的药丸分类标签（`.pill(true)`）。
- **替代方案**：纯数字未读红点请使用 [InfoBadge](/widgets/feedback/info-badge)。

## 基础示例

```cpp
ktui::HStack {
    ktui::Label("项目名称").required(true),
    ktui::Label("C++20").pill(true)
}
.spacing(10.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | `""` | 显示或编辑的文本内容 |
| `.variant(...)` | `LabelVariant` | `LabelVariant::Body` | 控件视觉外观变体枚举 |
| `.pill(...)` | `bool` | `false` | 是否以药丸全圆角胶囊外观渲染 |
| `.required(...)` | `bool` | `false` | 是否在标签旁显示必填标记（*） |
| `.svg_path(...)` | `std::string` | `""` | SVG 路径 data 字符串或内置图标标识 |
| `.font_size(...)` | `float` | `0.0f` | 文本字号（逻辑像素） |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.font_weight(...)` | `FontWeight` | `FontWeight::Regular` | 字体粗细字重 |
| `.bold(...)` | `bool` | `false` | 是否以粗体显示文本 |
| `.italic(...)` | `bool` | `false` | 是否以斜体显示文本 |
| `.underline(...)` | `bool` | `false` | 是否添加下划线 |
| `.strikethrough(...)` | `bool` | `false` | 是否添加删除线 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `LabelVariant` | `Body` / `Caption` / `Subtitle` / `Title` / `Accent` / `Success` / `Warning` / `Error` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ILabelStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ILabelStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ILabelStyle, MyCustomStyle>();
```

## 交互与注意事项

常与 `Wrap` 容器组合展示动态筛选标签。

<RelatedLinks :items="[
  { title: 'InfoBadge', description: '数字未读红点与状态小徽章', link: '/widgets/feedback/info-badge' },
  { title: 'Wrap 流式容器', description: '自动换行标签云容器', link: '/widgets/layout/wrap' }
]" />
