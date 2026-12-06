# 控件目录（Widget Catalog）

KTUI 核心内置 **50+ 生产级 WinUI 3 / Fluent 2 控件**，按 8 大功能分类组织。每个视觉控件均已在 `v2.3.0` 完成 **Data / Style / Logic 三层解耦**，支持零 RTTI 可插拔样式替换。

::: info 核心库 vs `KTUI-Extras` 边界
本目录收录的控件均内置在核心 `KerneTile` 仓库与单文件 SDK（`kernetile.ixx`）中。重型专业组件（`Terminal`、`DockPanel`、`HexViewer`、`CalendarDatePicker`、`ColorPicker`、`InspectorGrid`、`HoldConfirmButton`、`TeachingTip`）位于独立扩展仓 [KTUI-Extras](https://github.com/Laster-dev/KTUI-Extras)。
:::

## 按分类浏览控件

<DocCardGrid :columns="2" :items="[
  {
    title: '布局与容器',
    badge: '17 篇',
    description: 'VStack、HStack、Box、Grid、ResponsiveGrid、Wrap、ZStack、ScrollView、SplitView 与弹性/结构原语。',
    link: '/widgets/layout/vstack'
  },
  {
    title: '基础输入与选择',
    badge: '11 篇',
    description: 'Button、ToggleButton、DropDownButton、SplitButton、Checkbox、ToggleSwitch、RadioButton、RadioCard、ComboBox、Slider 与 SegmentedControl。',
    link: '/widgets/input/button'
  },
  {
    title: '文本与数值输入',
    badge: '9 篇',
    description: 'Text、TextBlock、Label、TextBox、GhostTextBox、PasswordBox、TextArea、AutoSuggestBox 与 NumberBox。',
    link: '/widgets/text/text'
  },
  {
    title: '导航与标签',
    badge: '4 篇',
    description: 'NavigationView 响应式应用骨架、Pivot 无边框页签、TabView 多文档标签与 BreadcrumbBar 层级路径。',
    link: '/widgets/navigation/navigation-view'
  },
  {
    title: '菜单与工具栏',
    badge: '3 篇',
    description: 'MenuBar 顶部菜单栏、CommandBar 自适应溢出操作栏与 MenuFlyout / ContextMenuArea 右键上下文菜单。',
    link: '/widgets/menus/menu-bar'
  },
  {
    title: '集合与设置',
    badge: '5 篇',
    description: 'VirtualList 百万行虚拟化列表、DataGrid 排序表格、TreeView 树形目录、SettingsCard / SettingsExpander 与 Expander。',
    link: '/widgets/collections/virtual-list'
  },
  {
    title: '媒体与图表',
    badge: '5 篇',
    description: 'Image（PNG/JPG/BMP/GIF）、Svg 矢量图形、PersonPicture 头像、Canvas 2D 自由绘图与 Chart 五合一矢量图表。',
    link: '/widgets/media/image'
  },
  {
    title: '弹窗与状态反馈',
    badge: '8 篇',
    description: 'ContentDialog、FileDialog、Toast、InfoBar、InfoBadge、ProgressBar、ProgressRing 与 Tooltip。',
    link: '/widgets/feedback/content-dialog'
  }
]" />

## 常见场景选型速查

| 交互需求 | 推荐控件 | 避免误用 |
| :--- | :--- | :--- |
| 应用主侧边栏 / 顶部导航 + 自动设置页 | [NavigationView](/widgets/navigation/navigation-view) | 勿手拼 `SplitView + VStack` 替代 |
| 局部面板顶栏切页（如 `[ 历史记录 \| 内存 ]`） | [Pivot](/widgets/navigation/pivot) | 勿用带凹槽边框的 `SegmentedControl` |
| 卡片内 2~4 项紧凑互斥开关（如 `浅色 \| 深色`） | [SegmentedControl](/widgets/input/segmented-control) | 超过 5 项改用 `ComboBox` |
| 需要鼠标拖拽选区与右键复制的展示文本 | [TextBlock](/widgets/text/text-block) | 纯静态高频刷新的数字标签用 `Text` |
| 十万至百万级数据列表 | [VirtualList](/widgets/collections/virtual-list) | 勿用 `ScrollView + VStack` 一次性创建 |
| 瞬时非阻塞操作反馈 vs 持久警示横幅 | [Toast](/widgets/feedback/toast) / [InfoBar](/widgets/feedback/info-bar) | 关键确认弹窗用 `ContentDialog` |
