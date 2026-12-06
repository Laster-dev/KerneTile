# SplitView

<WidgetHeader category="布局与容器" header="<ktui/widgets/split_view/split_view_logic.hpp>" render-node="RenderSplitView" style-interface="ISplitViewStyle" since="v2.0 · v2.3 Pluggable" />

可拖拽分割线动态调整两栏比例的双栏分屏容器，支持水平左右分屏与垂直上下分屏。

## 何时使用

- **推荐使用**：主从视图（Master-Detail）、文件树 + 编辑器、代码 + 实时预览分屏。
- **替代方案**：应用级全局侧边导航栏请使用 [NavigationView](/widgets/navigation/navigation-view)。
- **替代方案**：需要 IDE 级多面板拖拽停靠与拖出独立窗口请使用 `KTUI-Extras` 中的 `DockPanel`。

## 基础示例

```cpp
ktui::SplitView(
    ktui::Box { ktui::Text("左侧目录区") }.padding(12.0f),
    ktui::Box { ktui::Text("右侧内容区") }.padding(12.0f)
)
.ratio(0.28f)
.min_first(180.0f)
.min_second(320.0f)
.on_ratio_changed([](float r) { /* 持久化分屏比例 */ })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_ratio_changed(...)` | `Fn<void(float)>` | 拖拽分屏线导致比例变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.vertical(...)` | `bool` | `false` | 是否切换为垂直方向布局 |
| `.ratio(...)` | `float` | `0.35f` | 分屏比例或固定宽高比（width / height） |
| `.min_first(...)` | `float` | `80.0f` | 分屏第一栏允许缩小的最小尺寸 |
| `.min_second(...)` | `float` | `80.0f` | 分屏第二栏允许缩小的最小尺寸 |
| `.splitter_size(...)` | `float` | `8.0f` | 分屏分割线拖拽热区宽度（逻辑像素） |
| `.first(...)` | `WidgetPtr` | `nullptr` | 分屏容器第一栏（左侧或上方）子控件 |
| `.second(...)` | `WidgetPtr` | `nullptr` | 分屏容器第二栏（右侧或下方）子控件 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ISplitViewStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ISplitViewStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ISplitViewStyle, MyCustomStyle>();
```

## 交互与注意事项

可通过 `ISplitViewStyle` 自定义分割线悬停高亮色与拖拽抓手样式。

<RelatedLinks :items="[
  { title: 'NavigationView', description: '响应式应用主导航容器', link: '/widgets/navigation/navigation-view' },
  { title: 'TreeView 树形目录', description: '常放于 SplitView 左侧作为资源管理器', link: '/widgets/collections/tree-view' }
]" />
