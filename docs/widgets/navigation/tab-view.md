# TabView

<WidgetHeader category="导航与标签" header="<ktui/widgets/tab_view/tab_view_logic.hpp>" render-node="RenderTabView" style-interface="ITabViewStyle" since="v2.0 · v2.3 Pluggable" />

多文档浏览器风格标签页容器，支持标签融底、`×` 关闭按钮、`+` 新建按钮与动态增删标签。

## 何时使用

- **推荐使用**：代码编辑器多文件标签、多会话终端、浏览器式多文档界面。
- **替代方案**：固定不可关闭的局部子视图切换请优先使用更轻量的 [Pivot](/widgets/navigation/pivot)。

## 基础示例

```cpp
ktui::TabView({
    ktui::TabViewItem("main.cpp").is_closable(true),
    ktui::TabViewItem("CMakeLists.txt").is_closable(true)
})
.show_add_button(true)
.on_tab_close([](int idx) { /* 关闭标签 */ })
.on_add_tab([]() { /* 新建标签 */ })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `TabView`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.content_builder(...)` | `Fn<WidgetPtr(const std::string&)>` | 按选中索引动态构建页签/内容视图的回调 |
| `.on_change(...)` | `Fn<void(int)>` | 值或选中状态发生变化时触发的回调 |
| `.on_tab_close(...)` | `Fn<void(int)>` | 点击标签页关闭按钮（×）时触发的回调 |
| `.on_add_tab(...)` | `Fn<void()>` | 点击新建标签页（+）按钮时触发的回调 |

## 完整链式属性参考

### `TabView`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.tabs(...)` | `std::vector<TabViewItem>` | `{}` | 标签页子项集合 |
| `.selected_index(...)` | `int` | `0` | 当前选中项的索引（从 0 开始） |
| `.is_add_tab_button_visible(...)` | `bool` | `true` | 是否显示新建标签页（+）按钮 |
| `.add_tab_button_visible(...)` | `bool` | `true` | 是否显示新建标签页（+）按钮 |
| `.height(...)` | `float` | `260.0f` | 显式高度（逻辑像素） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.tabs(std::initializer_list<TabViewItem> list)` | `std::initializer_list<TabViewItem> list` | — | 设置标签页集合 |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

### `TabViewItem`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.id(...)` | `std::string` | — | 唯一字符串标识符 |
| `.header(...)` | `std::string` | — | 控件上方的标题文案或头部自定义控件 |
| `.svg_path(...)` | `std::string` | — | SVG 路径 data 字符串或内置图标标识 |
| `.svg(...)` | `std::string` | — | SVG 矢量图标路径或数据（svg_path 的简写） |
| `.is_closable(...)` | `bool` | — | 是否显示右侧关闭（×）按钮 |
| `.closable(...)` | `bool` | — | 是否允许关闭 |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ITabViewStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ITabViewStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ITabViewStyle, MyCustomStyle>();
```

## 交互与注意事项

搭配 `WindowBackdrop::MicaAlt` 可获得与 Windows 11 原生记事本/终端一致的顶部融底层次。

<RelatedLinks :items="[
  { title: 'Pivot', description: '固定无边框局部页签', link: '/widgets/navigation/pivot' },
  { title: '自定义标题栏与云母材质', description: '了解 MicaAlt 在多标签应用中的视觉效果', link: '/guides/app/titlebar-and-backdrop' }
]" />
