# Fluent 2 排版与视觉层级规范

优秀的桌面界面不仅取决于控件外观，更取决于**视口比例、表面层级、间距阶梯与字号对比**。本页整理了 KerneTile 官方 Gallery 严格执行的 2D 排版法则。

## 1. 视口比例与防空洞原则

- **紧凑型工具（计算器、转换器、计时器、启动器）**：初始宽度 `440–780px`，`min_size = {360, 500}`；避免把几个小按钮撒在 1400px 的空旷大窗里。
- **仪表盘 / IDE / 多栏编辑器**：初始宽度 `960–1280px`，配合 `NavigationView` 或 `SplitView` 合理切分主次区域。

## 2. 表面嵌套不超过 2 层

遵循 Fluent 2 层级克制原则：

```text
Level 0: Window Mica 云母底板
   └── Level 1: Card 表面（Box().theme_card(true) 或 SettingsCard）
          └── Level 2: 交互控件（Button / ToggleSwitch / Slider / TextBox）
```

不要在带边框的卡片里再嵌套一层带边框的卡片；工具栏/记忆按键优先采用无边框的 `ButtonVariant::Subtle`。

## 3. 统一 4px 间距阶梯（`4 / 8 / 12 / 16 / 24 px`）

| 区域 | 推荐间距 / 内边距 |
| :--- | :--- |
| 密集按键矩阵（键盘、计算器） | `spacing(4.0f)` – `6.0f` |
| 表单控件与行间距 | `spacing(8.0f)` – `12.0f` |
| 卡片内边距与圆角 | `padding(14.0f, 16.0f)`，`corner_radius(8.0f)` |
| 页面外边距 | `padding(20.0f, 28.0f)` |

## 4. 字体层级对照表

| 视觉角色 | 推荐字号 | 字重 | 配色建议 |
| :--- | :--- | :--- | :--- |
| 核心大号读数 / 指标 | `32–44px` | `FontWeight::Bold` | `text_primary`（配合 `.tabular_nums(true)` 防跳动） |
| 页面主标题 | `20–24px` | `FontWeight::SemiBold` | `text_primary` |
| 卡片分组标题 | `14–16px` | `FontWeight::SemiBold` | `text_primary` |
| 正文与表单标签 | `13–14px` | `FontWeight::Regular` | `text_primary` |
| 辅助说明 / 次要元数据 | `12px` | `FontWeight::Regular` | `ThemeContext::current().colors.text_secondary` |

## 5. 导航控件语义区分（切勿混用）

- **应用主骨架**：`NavigationView`（含 `"__settings__"` 设置路由）
- **局部面板顶栏切页**（如 `[ 历史记录 | 内存 ]`）：使用无边框下划线的 **`Pivot`**
- **卡片/表单内 2~4 项紧凑互斥开关**（如 `浅色 | 深色`）：使用 **`SegmentedControl`**
- **多文档可关闭与可新建标签**：使用 **`TabView`**

<RelatedLinks :items="[
  { title: '控件目录与选型指南', description: '查看完整场景选型对照表', link: '/widgets/' },
  { title: '主题系统与 Design Tokens', description: '了解内置语义颜色与局部主题作用域', link: '/guides/styling/themes-and-tokens' }
]" />
