# SettingsExpander

<WidgetHeader category="集合与设置" header="<ktui/widgets/settings_card/settings_card_logic.hpp>" render-node="RenderSettingsExpander" style-interface="ISettingsExpanderStyle" since="v2.0 · v2.3 Pluggable" />

Windows 11 设置页专用可折叠分组卡片，头部支持图标、标题、说明与右侧控件，展开后可嵌套一组 `.is_nested(true)` 的 `SettingsCard`。

## 基础示例

```cpp
ktui::SettingsExpander("关于 KerneTile")
    .description("v2.3.0 — C++20 跨平台声明式 UI 框架")
    .expanded(true)
    .items({
        ktui::SettingsCard("双后端渲染")
            .description("D3D12 / Vulkan / Metal / WebGPU + SIMD CPU 瓦片光栅器")
            .is_nested(true)
    })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_expanded_changed(...)` | `Fn<void(bool)>` | 展开/折叠状态变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.header(...)` | `std::string` | — | 控件上方的标题文案或头部自定义控件 |
| `.description(...)` | `std::string` | — | 标题下方的辅助说明描述文本 |
| `.header_icon_svg(...)` | `std::string` | — | 头部左侧 SVG 矢量图标路径 |
| `.header_icon(...)` | `std::string` | — | 头部左侧图标 |
| `.expanded(...)` | `bool` | `false` | 当前是否处于展开状态 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.header_content(...)` | `WidgetPtr` | `nullptr` | 折叠面板头部右侧附加控件 |
| `.items(...)` | `std::vector<WidgetPtr>` | — | 下拉选项、菜单项或子卡片集合 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.items(std::initializer_list<WidgetPtr> list)` | `std::initializer_list<WidgetPtr> list` | — | 设置子项/下拉选项/菜单项列表 |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'SettingsCard', description: '单行设置条目卡片', link: '/widgets/collections/settings-card' },
  { title: 'Expander', description: '通用折叠面板', link: '/widgets/collections/expander' }
]" />
