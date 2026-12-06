# C++ API 参考

本分区按命名空间与模块组织 KerneTile (KTUI) `v2.3.0` 的全部核心 C++20 公开接口，对标 Qt Documentation 的模块与类索引规范。

<DocCardGrid :columns="2" :items="[
  {
    title: 'All C++ Classes (A–Z)',
    badge: '总索引',
    description: '按字母顺序速查全部 KTUI 控件类、核心类、绑定原语与 45 个可插拔 I*Style 接口及其头文件。',
    link: '/api/all-classes'
  },
  {
    title: 'Core 基础类型',
    badge: 'ktui/core',
    description: 'Vec2、PointF、Rect、Color、EdgeInsets、Fn<Sig> 零堆回调与 LightMutex。',
    link: '/api/core'
  },
  {
    title: 'App & Window',
    badge: 'ktui/app',
    description: 'Application、Window、WindowDesc、WindowTitlebar、WindowBackdrop、Dispatcher 与 OverlayEntry。',
    link: '/api/app'
  },
  {
    title: 'Binding 响应式系统',
    badge: 'ktui/binding',
    description: 'Property<T>、State<T>、Derived<T>、computed(...)、ObservableList<T> 与 FluentMixin。',
    link: '/api/binding'
  },
  {
    title: 'Layout 约束与弹性引擎',
    badge: 'ktui/layout',
    description: 'BoxConstraints、FlexEngine、JustifyContent、AlignItems、FlexFit 与 StackFit。',
    link: '/api/layout'
  },
  {
    title: 'Theme & StyleRegistry',
    badge: 'ktui/theme · v2.3',
    description: 'Theme、ThemeContext、ThemeScopeGuard、DesignTokens、StyleRegistry、StyleScopeGuard 与 StyleHost。',
    link: '/api/theme-and-style'
  },
  {
    title: 'Presentation & RenderTree',
    badge: 'ktui/tree',
    description: 'Widget、WidgetPtr、RenderNode、RenderBox 与 PaintContext 2D 绘制原语。',
    link: '/api/presentation'
  },
  {
    title: 'System & Logging',
    badge: 'ktui/pal',
    description: 'FileDialog、FileDialogOptions、Clipboard 与 KT_LOG_* 零开销日志宏。',
    link: '/api/system'
  }
]" />
