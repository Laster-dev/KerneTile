import { defineConfig } from 'vitepress'

export default defineConfig({
  title: 'KerneTile (KTUI)',
  description: 'C++20 跨平台声明式 UI 框架官方开发文档',
  lang: 'zh-CN',
  base: '/KerneTile/docs/',
  lastUpdated: true,
  cleanUrls: true,

  srcExclude: ['CODE_AUDIT.md'],
  ignoreDeadLinks: [/^(\.\/)?\.\.\//],

  head: [
    ['meta', { name: 'theme-color', content: '#0078D4' }],
    ['meta', { name: 'og:type', content: 'website' }],
    ['meta', { name: 'og:title', content: 'KerneTile (KTUI) 官方开发手册' }],
    ['meta', { name: 'og:description', content: 'C++20 跨平台声明式 UI 框架 · 三层解耦可插拔样式 · 双后端同源渲染' }]
  ],

  markdown: {
    lineNumbers: true
  },

  themeConfig: {
    siteTitle: 'KerneTile',

    nav: [
      { text: '入门', link: '/get-started/', activeMatch: '/get-started/' },
      { text: '指南', link: '/guides/', activeMatch: '/guides/' },
      { text: '控件目录', link: '/widgets/', activeMatch: '/widgets/' },
      { text: 'API 参考', link: '/api/', activeMatch: '/api/' },
      { text: '平台', link: '/platforms/', activeMatch: '/platforms/' },
      { text: '在线展厅', link: 'https://laster-dev.github.io/KerneTile/' },
      {
        text: 'v2.3.0',
        items: [
          { text: '项目路线图', link: '/ROADMAP' },
          { text: '平台移植指南', link: '/PORTING_GUIDE' },
          { text: 'GitHub Releases', link: 'https://github.com/Laster-dev/KerneTile/releases' },
          { text: 'KerneTile-Core', link: 'https://github.com/Laster-dev/KerneTile-Core' }
        ]
      }
    ],

    sidebar: {
      '/get-started/': [
        {
          text: '入门',
          items: [
            { text: '概览与学习路径', link: '/get-started/' },
            { text: '安装与集成方式', link: '/get-started/installation' },
            { text: '创建第一个应用', link: '/get-started/first-app' },
            { text: '架构与四仓生态', link: '/get-started/project-structure' },
            { text: '从 v1.x 升级至 v2.3', link: '/get-started/migration-v2' }
          ]
        }
      ],

      '/guides/': [
        {
          text: '指南总览',
          items: [{ text: '核心概念目录', link: '/guides/' }]
        },
        {
          text: '应用与窗口',
          collapsed: false,
          items: [
            { text: '应用生命周期与多窗口', link: '/guides/app/lifecycle' },
            { text: '自定义标题栏与云母材质', link: '/guides/app/titlebar-and-backdrop' },
            { text: '浮层与独立弹窗 (Overlay)', link: '/guides/app/overlays-and-popups' },
            { text: '声明式页面路由与导航栈 (Router)', link: '/guides/app/router' }
          ]
        },
        {
          text: '界面与布局',
          collapsed: false,
          items: [
            { text: 'v2.0 流式链式 DSL', link: '/guides/layout/fluent-dsl' },
            { text: '约束传递布局协议', link: '/guides/layout/constraints' },
            { text: 'Fluent 2 排版与视觉层级', link: '/guides/layout/fluent-design-rules' }
          ]
        },
        {
          text: '数据绑定与状态',
          collapsed: true,
          items: [
            { text: 'State 与 Property 生命周期', link: '/guides/state/state-and-property' },
            { text: '单向与双向绑定', link: '/guides/state/bindings' },
            { text: 'Derived 派生与可观察列表', link: '/guides/state/derived-and-lists' },
            { text: '跨线程 UI 派发 (Dispatcher)', link: '/guides/state/threading' }
          ]
        },
        {
          text: '样式、主题与材质',
          collapsed: true,
          items: [
            { text: '主题系统与 Design Tokens', link: '/guides/styling/themes-and-tokens' },
            { text: 'v2.3 三层解耦与可插拔样式', link: '/guides/styling/pluggable-styles' },
            { text: '实战：编写自定义 IButtonStyle', link: '/guides/styling/custom-style-tutorial' },
            { text: '高工艺渲染与表面材质', link: '/guides/styling/materials-and-polish' }
          ]
        },
        {
          text: '输入、事件与系统',
          collapsed: true,
          items: [
            { text: '指针、键盘与焦点路由', link: '/guides/input/events-and-focus' },
            { text: '触控人体工学与拖拽', link: '/guides/input/touch-and-drag' },
            { text: '原生文件框、剪贴板与无障碍', link: '/guides/input/os-integration' }
          ]
        },
        {
          text: '图形与自定义扩展',
          collapsed: true,
          items: [
            { text: '2D Canvas 与 SDF 矢量绘图', link: '/guides/graphics/canvas-and-sdf' },
            { text: '编写自定义 RenderBox 控件', link: '/guides/graphics/custom-widgets' }
          ]
        }
      ],

      '/widgets/': [
        {
          text: '控件目录',
          items: [{ text: '分类总览与选型指南', link: '/widgets/' }]
        },
        {
          text: '布局与容器',
          collapsed: false,
          items: [
            { text: 'VStack', link: '/widgets/layout/vstack' },
            { text: 'HStack', link: '/widgets/layout/hstack' },
            { text: 'Box', link: '/widgets/layout/box' },
            { text: 'Grid', link: '/widgets/layout/grid' },
            { text: 'ResponsiveGrid', link: '/widgets/layout/responsive-grid' },
            { text: 'Wrap', link: '/widgets/layout/wrap' },
            { text: 'ZStack / Positioned', link: '/widgets/layout/zstack' },
            { text: 'ScrollView', link: '/widgets/layout/scroll-view' },
            { text: 'SplitView', link: '/widgets/layout/split-view' },
            { text: 'Expanded', link: '/widgets/layout/expanded' },
            { text: 'Flexible', link: '/widgets/layout/flexible' },
            { text: 'Spacer', link: '/widgets/layout/spacer' },
            { text: 'Padding', link: '/widgets/layout/padding' },
            { text: 'Align / Center', link: '/widgets/layout/align' },
            { text: 'AspectRatio', link: '/widgets/layout/aspect-ratio' },
            { text: 'Divider', link: '/widgets/layout/divider' },
            { text: 'Visibility', link: '/widgets/layout/visibility' }
          ]
        },
        {
          text: '基础输入与选择',
          collapsed: true,
          items: [
            { text: 'Button', link: '/widgets/input/button' },
            { text: 'ToggleButton', link: '/widgets/input/toggle-button' },
            { text: 'DropDownButton', link: '/widgets/input/dropdown-button' },
            { text: 'SplitButton', link: '/widgets/input/split-button' },
            { text: 'Checkbox', link: '/widgets/input/checkbox' },
            { text: 'ToggleSwitch', link: '/widgets/input/toggle-switch' },
            { text: 'RadioButton / RadioGroup', link: '/widgets/input/radio-button' },
            { text: 'RadioCard / RadioCardGroup', link: '/widgets/input/radio-card' },
            { text: 'ComboBox', link: '/widgets/input/combobox' },
            { text: 'Slider', link: '/widgets/input/slider' },
            { text: 'SegmentedControl', link: '/widgets/input/segmented-control' }
          ]
        },
        {
          text: '文本与数值输入',
          collapsed: true,
          items: [
            { text: 'Text', link: '/widgets/text/text' },
            { text: 'TextBlock', link: '/widgets/text/text-block' },
            { text: 'Label', link: '/widgets/text/label' },
            { text: 'TextBox', link: '/widgets/text/textbox' },
            { text: 'GhostTextBox', link: '/widgets/text/ghost-textbox' },
            { text: 'PasswordBox', link: '/widgets/text/password-box' },
            { text: 'TextArea', link: '/widgets/text/text-area' },
            { text: 'AutoSuggestBox', link: '/widgets/text/auto-suggest-box' },
            { text: 'NumberBox', link: '/widgets/text/number-box' }
          ]
        },
        {
          text: '导航与标签',
          collapsed: true,
          items: [
            { text: 'NavigationView', link: '/widgets/navigation/navigation-view' },
            { text: 'Pivot', link: '/widgets/navigation/pivot' },
            { text: 'TabView', link: '/widgets/navigation/tab-view' },
            { text: 'BreadcrumbBar', link: '/widgets/navigation/breadcrumb-bar' }
          ]
        },
        {
          text: '菜单与工具栏',
          collapsed: true,
          items: [
            { text: 'MenuBar', link: '/widgets/menus/menu-bar' },
            { text: 'CommandBar', link: '/widgets/menus/command-bar' },
            { text: 'MenuFlyout', link: '/widgets/menus/menu-flyout' },
            { text: 'ContextMenuArea', link: '/widgets/menus/context-menu-area' }
          ]
        },
        {
          text: '集合与设置',
          collapsed: true,
          items: [
            { text: 'VirtualList', link: '/widgets/collections/virtual-list' },
            { text: 'DataGrid', link: '/widgets/collections/data-grid' },
            { text: 'TreeView', link: '/widgets/collections/tree-view' },
            { text: 'SettingsCard', link: '/widgets/collections/settings-card' },
            { text: 'SettingsExpander', link: '/widgets/collections/settings-expander' },
            { text: 'Expander', link: '/widgets/collections/expander' }
          ]
        },
        {
          text: '媒体与图表',
          collapsed: true,
          items: [
            { text: 'Image', link: '/widgets/media/image' },
            { text: 'Svg', link: '/widgets/media/svg' },
            { text: 'PersonPicture', link: '/widgets/media/person-picture' },
            { text: 'Canvas', link: '/widgets/media/canvas' },
            { text: 'Chart', link: '/widgets/media/chart' }
          ]
        },
        {
          text: '弹窗与状态反馈',
          collapsed: true,
          items: [
            { text: 'ContentDialog', link: '/widgets/feedback/content-dialog' },
            { text: 'FileDialog', link: '/widgets/feedback/file-dialog' },
            { text: 'Toast', link: '/widgets/feedback/toast' },
            { text: 'InfoBar', link: '/widgets/feedback/info-bar' },
            { text: 'InfoBadge', link: '/widgets/feedback/info-badge' },
            { text: 'ProgressBar', link: '/widgets/feedback/progress-bar' },
            { text: 'ProgressRing', link: '/widgets/feedback/progress-ring' },
            { text: 'Tooltip', link: '/widgets/feedback/tooltip' }
          ]
        }
      ],

      '/api/': [
        {
          text: 'API 参考',
          items: [
            { text: '模块总览', link: '/api/' },
            { text: 'All C++ Classes (A–Z)', link: '/api/all-classes' }
          ]
        },
        {
          text: '核心模块',
          items: [
            { text: 'Core 基础类型', link: '/api/core' },
            { text: 'App & Window', link: '/api/app' },
            { text: 'Binding 响应式系统', link: '/api/binding' },
            { text: 'Layout 约束与弹性引擎', link: '/api/layout' },
            { text: 'Theme & StyleRegistry', link: '/api/theme-and-style' },
            { text: 'Presentation & RenderTree', link: '/api/presentation' },
            { text: 'System & Logging', link: '/api/system' }
          ]
        }
      ],

      '/platforms/': [
        {
          text: '平台与部署',
          items: [
            { text: '跨平台支持矩阵', link: '/platforms/' },
            { text: 'CMake 选项与 Presets', link: '/platforms/cmake-and-presets' },
            { text: 'Windows (D3D12 / Pure-GDI / Hybrid CRT)', link: '/platforms/windows' },
            { text: 'WebAssembly (WebGPU / Canvas)', link: '/platforms/web' },
            { text: 'Android (NDK / Gradle)', link: '/platforms/android' },
            { text: 'Linux (X11 / Wayland)', link: '/platforms/linux' },
            { text: 'macOS (Metal / Cocoa)', link: '/platforms/macos' },
            { text: 'F12 DevTools、日志与测试', link: '/platforms/devtools-and-testing' }
          ]
        }
      ]
    },

    socialLinks: [
      { icon: 'github', link: 'https://github.com/Laster-dev/KerneTile' }
    ],

    editLink: {
      pattern: 'https://github.com/Laster-dev/KerneTile/edit/main/docs/:path',
      text: '在 GitHub 上编辑此页'
    },

    search: {
      provider: 'local',
      options: {
        translations: {
          button: {
            buttonText: '搜索文档与 API',
            buttonAriaLabel: '搜索文档与 API'
          },
          modal: {
            noResultsText: '未找到匹配内容',
            resetButtonTitle: '清除搜索条件',
            footer: {
              selectText: '选择',
              navigateText: '切换',
              closeText: '关闭'
            }
          }
        }
      }
    },

    outline: {
      level: [2, 3],
      label: '本页目录'
    },

    docFooter: {
      prev: '上一篇',
      next: '下一篇'
    },

    lastUpdated: {
      text: '更新于'
    },

    returnToTopLabel: '返回顶部',
    sidebarMenuLabel: '目录',
    darkModeSwitchLabel: '主题',

    footer: {
      message: '基于 MIT 协议开源 · KerneTile & KerneTile-Core',
      copyright: 'Copyright © 2025-present KerneTile Contributors'
    }
  }
})
