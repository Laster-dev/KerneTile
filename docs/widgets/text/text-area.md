# TextArea

<WidgetHeader category="文本与数值输入" header="<ktui/widgets/text_area/text_area_logic.hpp>" render-node="RenderTextArea" style-interface="ITextAreaStyle" since="v2.0 · v2.3 Pluggable" />

多行文本编辑器，内置 Undo/Redo 撤销重做栈、平滑滚动、触控惯性打断与水滴选区手柄。

## 何时使用

- **推荐使用**：备注、描述信息、JSON/Markdown 多行文本编辑框。
- **替代方案**：单行输入请使用 [TextBox](/widgets/text/textbox)；只读长文展示请使用 [TextBlock](/widgets/text/text-block)。

## 基础示例

```cpp
ktui::State<std::string> notes{"第一行备注\n第二行说明"};

ktui::TextArea()
    .header("更新说明")
    .placeholder("输入多行内容...")
    .height(140.0f)
    .smooth_caret(true)
    .bind_two_way(notes)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(const std::string&)>` | 值或选中状态发生变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | — | 显示或编辑的文本内容 |
| `.placeholder(...)` | `std::string` | `FrameworkStrings::current().multi...` | 输入为空时显示的占位提示文本 |
| `.header(...)` | `std::string` | — | 控件上方的标题文案或头部自定义控件 |
| `.width(...)` | `float` | `0.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `120.0f` | 显式高度（逻辑像素） |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.smooth_caret(...)` | `bool` | `true` | 是否启用二阶弹簧平滑移动输入光标 |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ITextAreaStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ITextAreaStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ITextAreaStyle, MyCustomStyle>();
```

## 交互与注意事项

内置 `Ctrl+Z` / `Ctrl+Y` 撤销与重做快捷键支持。

<RelatedLinks :items="[
  { title: 'TextBox', description: '单行文本输入框', link: '/widgets/text/textbox' },
  { title: 'TextBlock', description: '只读可选中复制文本', link: '/widgets/text/text-block' }
]" />
