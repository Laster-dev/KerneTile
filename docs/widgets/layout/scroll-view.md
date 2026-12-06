# ScrollView

<WidgetHeader category="布局与容器" header="<ktui/widgets/scroll_view/scroll_view_logic.hpp>" render-node="RenderScrollView" style-interface="IScrollViewStyle" since="v2.0 · v2.3 Pluggable" />

平滑物理滚动容器，内置橡皮筋越界回弹、边缘渐变羽化、触控惯性随时打断与 24px 触控滚动条。

## 何时使用

- **推荐使用**：内容高度可能超出窗口视口的表单、设置页、详情文章页。
- **替代方案**：渲染数千至百万级同构列表项时，必须使用按需虚拟化的 [VirtualList](/widgets/collections/virtual-list)。

## 基础示例

```cpp
ktui::ScrollView {
    ktui::VStack {
        // 放置长表单或设置页卡片
        ktui::SettingsCard("常规设置").description("启动与语言偏好"),
        ktui::SettingsCard("快捷键").description("自定义全局热键")
    }
    .spacing(12.0f)
    .padding(20.0f, 28.0f)
}
.rubber_band(true)
.edge_feather(true)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_scroll(...)` | `Fn<void(float, float)>` | 滚动偏移量发生变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.width(...)` | `float` | `0.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `0.0f` | 显式高度（逻辑像素） |
| `.max_height(...)` | `float` | `0.0f` | 最大高度约束（逻辑像素） |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.rubber_band_overscroll(...)` | `bool` | `true` | 滚动越界时是否启用物理橡皮筋回弹 |
| `.edge_feather(...)` | `bool` | `true` | 是否在滚动视口边缘启用柔和渐隐羽化 |
| `.feather_size(...)` | `float` | `20.0f` | 滚动边缘羽化区域高度/宽度（逻辑像素） |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.rubber_band(bool enabled)` | `bool enabled` | — | 开启/关闭滚动越界橡皮筋回弹 |
| `.feather(bool enabled, float size = 28.0f)` | `bool enabled, float size = 28.0f` | — | 开启/关闭滚动边缘羽化效果及尺寸 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IScrollViewStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IScrollViewStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IScrollViewStyle, MyCustomStyle>();
```

## 交互与注意事项

支持高速惯性滑动中途手指触控立即打断定格并无缝续滑；Web 端滚轮增量已归一化为 `36px / notch`。

<RelatedLinks :items="[
  { title: 'VirtualList 虚拟化列表', description: '超大列表高性能按需渲染', link: '/widgets/collections/virtual-list' },
  { title: '触控人体工学', description: '了解惯性打断与触控滚动条机制', link: '/guides/input/touch-and-drag' }
]" />
