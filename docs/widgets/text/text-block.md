# TextBlock

<WidgetHeader category="文本与数值输入" header="<ktui/widgets/text_block/text_block_logic.hpp>" render-node="RenderTextBlock" style-interface="ITextBlockStyle" since="v2.1 · v2.3 Pluggable" />

可选中复制的富展示文本控件，支持鼠标拖拽选区、双击选词、三击选段、`Ctrl+C` / `Ctrl+A` 与右键复制菜单。

## 何时使用

- **推荐使用**：日志输出栏、错误详情、文档段落、版本号/密钥展示等用户可能需要复制文本的场景。
- **替代方案**：纯界面标题或无需选中的高频数值指标，使用更轻量的 [Text](/widgets/text/text)。

## 基础示例

```cpp
ktui::TextBlock("运行成功：已生成 dist/app.exe (542 KB)")
    .font_size(13.5f)
    .overflow(ktui::TextOverflow::Wrap)
    .max_lines(4)
    .selectable(true)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_selection_changed(...)` | `Fn<void(const std::string&)>` | 选中项/选区发生变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | `""` | 显示或编辑的文本内容 |
| `.font_size(...)` | `float` | `13.5f` | 文本字号（逻辑像素） |
| `.color(...)` | `Color` | `0.0f, 0.0f, 0.0f, -1.0f` | 前景色 / 文本或分割线颜色 |
| `.selection_highlight_color(...)` | `Color` | `0.0f, 0.0f, 0.0f, -1.0f` | 选中文本的高亮背景色 |
| `.role(...)` | `TextRole` | `TextRole::Primary` | 文本语义排版角色（Title / Body / Caption 等） |
| `.font_weight(...)` | `FontWeight` | `FontWeight::Regular` | 字体粗细字重 |
| `.bold(...)` | `bool` | `false` | 是否以粗体显示文本 |
| `.italic(...)` | `bool` | `false` | 是否以斜体显示文本 |
| `.underline(...)` | `bool` | `false` | 是否添加下划线 |
| `.strikethrough(...)` | `bool` | `false` | 是否添加删除线 |
| `.font_family(...)` | `std::string` | `""` | 自定义字体族名称 |
| `.tabular_nums(...)` | `bool` | `false` | 是否启用等宽数字（防止实时刷新数字左右抖动） |
| `.overflow(...)` | `TextOverflow` | `TextOverflow::Wrap` | 文本超出边界时的处理方式（Clip / Ellipsis / Wrap） |
| `.max_lines(...)` | `uint32_t` | `0` | 文本最大显示行数（超出按 overflow 裁切） |
| `.line_height(...)` | `float` | `0.0f` | 文本行高倍率 |
| `.text_alignment(...)` | `TextAlignment` | `TextAlignment::Left` | 多行文本水平对齐方式 |
| `.is_text_selection_enabled(...)` | `bool` | `false` | 是否允许鼠标拖拽选中并复制文本 |
| `.selectable(...)` | `bool` | `false` | 是否启用文本拖拽选中与复制功能 |
| `.padding(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float all)` | `float all` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float v, float h)` | `float v, float h` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float t, float r, float b, float l)` | `float t, float r, float b, float l` | — | 设置内边距（支持单值、双值及四边） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `TextAlignment` | `Left` / `Center` / `Right` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ITextBlockStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ITextBlockStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ITextBlockStyle, MyCustomStyle>();
```

## 交互与注意事项

官方 Gallery 全部 52 个页面的输出栏均采用 `TextBlock` 构建。

<RelatedLinks :items="[
  { title: 'Text 轻量文本', description: '无需选中复制时的轻量文本', link: '/widgets/text/text' },
  { title: 'TextArea 多行编辑器', description: '需要用户编辑多行文本时使用', link: '/widgets/text/text-area' }
]" />
