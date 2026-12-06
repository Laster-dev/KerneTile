# PersonPicture

<WidgetHeader category="媒体与图表" header="<ktui/widgets/person_picture/person_picture_logic.hpp>" render-node="RenderPersonPicture" style-interface="IPersonPictureStyle" since="v2.0 · v2.3 Pluggable" />

圆形用户头像控件，支持自动姓名首字母缩写、自定义背景色与右下角在线状态（Presence）指示灯。

## 何时使用

- **推荐使用**：账户卡片、联系人列表、评论区与协作工具成员头像。
- **替代方案**：普通方形或圆角矩形配图请使用 [Image](/widgets/media/image)。

## 基础示例

```cpp
ktui::PersonPicture("Ada Lovelace")
    .initials("AL")
    .diameter(48.0f)
    .presence(ktui::PersonPresence::Available)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.display_name(...)` | `std::string` | — | 用户显示名称（用于生成头像首字母缩写） |
| `.initials(...)` | `std::string` | `"?"` | 显式指定的头像首字母缩写 |
| `.diameter(...)` | `float` | `48.0f` | 圆形头像直径（逻辑像素） |
| `.presence(...)` | `PersonPresence` | `PersonPresence::None` | 用户在线状态角标枚举 |
| `.background_color(...)` | `Color` | `Color::transparent()` | 背景填充颜色 |
| `.image(...)` | `std::shared_ptr<ImageBuffer>` | `nullptr` | 已解码的内存图像缓冲区（ImageBuffer） |
| `.image_path(...)` | `std::string` | — | 图片文件路径 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `PersonPresence` | `None` / `Available` / `Busy` / `Away` / `Offline` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IPersonPictureStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IPersonPictureStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IPersonPictureStyle, MyCustomStyle>();
```

## 交互与注意事项

可通过 `IPersonPictureStyle` 定制头像外环与在线角标样式。

<RelatedLinks :items="[
  { title: 'Image', description: '常规图片展示控件', link: '/widgets/media/image' },
  { title: 'InfoBadge', description: '数字未读角标', link: '/widgets/feedback/info-badge' }
]" />
