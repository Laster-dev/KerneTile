# 核心开发指南

本分区按主题拆分为 6 组独立专题，每篇只聚焦一个核心机制，便于系统学习或按需查阅。

<DocCardGrid :columns="2" :items="[
  {
    title: '应用与窗口',
    badge: '3 篇',
    description: '掌握 Application 生命周期、多窗口管理、自定义标题栏、Windows 11 云母材质与 Overlay/Popup 浮层。',
    link: '/guides/app/lifecycle'
  },
  {
    title: '界面与布局',
    badge: '3 篇',
    description: '理解 v2.0 流式链式 DSL 语法、BoxConstraints 单遍约束传递协议与 Fluent 2 高工艺 2D 排版规范。',
    link: '/guides/layout/fluent-dsl'
  },
  {
    title: '数据绑定与状态',
    badge: '4 篇',
    description: '深入 State 与 Property 生命周期安全、单向/双向绑定、Derived 派生计算、ObservableList 与跨线程 Dispatcher。',
    link: '/guides/state/state-and-property'
  },
  {
    title: '样式、主题与材质',
    badge: '4 篇 · v2.3',
    description: '掌握 Theme/DesignTokens、v2.3 三层解耦与 StyleRegistry 可插拔样式、手写 IButtonStyle 实战及高工艺渲染选项。',
    link: '/guides/styling/themes-and-tokens'
  },
  {
    title: '输入、事件与系统集成',
    badge: '3 篇',
    description: '了解指针/键盘/焦点路由、触控人体工学、OS 与窗内拖拽、原生文件对话框、剪贴板与无障碍语义。',
    link: '/guides/input/events-and-focus'
  },
  {
    title: '图形与自定义扩展',
    badge: '2 篇',
    description: '使用 2D Canvas 与 SDF 原语自由绘制，或继承 RenderBox 与 FluentMixin 编写可复用的自定义控件。',
    link: '/guides/graphics/canvas-and-sdf'
  }
]" />
