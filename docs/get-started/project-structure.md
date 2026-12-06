# 架构与四仓生态

KerneTile 采用**内核、UI 框架、重型扩展组件、外部叠层**四仓解耦设计，保证核心桌面/Web/移动端框架始终维持极简体积与清晰边界。

## 四仓职责划分

| 仓库 | 定位 | 解决什么问题 |
| :--- | :--- | :--- |
| **[KerneTile](https://github.com/Laster-dev/KerneTile)** | **KTUI 声明式 UI 框架 + Gallery** | 窗口生命周期、PAL 平台抽象层、布局引擎、响应式绑定、45+ 三层解耦基础控件库及 52 页官方展厅 |
| **[KerneTile-Core](https://github.com/Laster-dev/KerneTile-Core)** | **底层 2D 绘制内核** | 16×16 瓦片分箱、脏区增量追踪、解析 SDF 圆角/圆弧/阴影、字体字形图集、高斯模糊与多端 GPU/CPU 后端 |
| **[KTUI-Extras](https://github.com/Laster-dev/KTUI-Extras)** | **重型 / 专业扩展控件库** | 嵌入式 `Terminal`、IDE 停靠面板 `DockPanel`、`HexViewer`、`CalendarDatePicker`、`ColorPicker`、`InspectorGrid` 等 |
| **[KerneTile-OverlayExt](https://github.com/Laster-dev/KerneTile-OverlayExt)** | **外部 DirectX 叠层扩展** | 专注 DX9 / DX11 / DX12 外部进程与游戏画面叠层绘制，与标准桌面应用解耦 |

## KTUI 核心模块目录

```text
KTUI/include/ktui/
├── a11y/          # 跨平台无障碍语义节点抽象
├── animation/     # 二阶物理弹簧求解器、触感按压与过渡曲线
├── app/           # Application, Window, WindowTitlebar, Dispatcher, F12 UIInspector
├── binding/       # Property<T>, State<T>, Derived<T>/computed, ObservableList<T>, FluentMixin
├── core/          # Fn<Sig> (零堆小对象回调), LightMutex, 字符串工具
├── event/         # 指针/键盘/触控/拖拽事件与无堆分发路由
├── layout/        # BoxConstraints, FlexEngine (VStack/HStack)
├── material/      # SurfaceMaterial 材质叠加描述符
├── pal/           # 平台抽象层：Win32 / Linux (X11+Wayland) / macOS / Android / Web
├── presentation/  # PaintContext 与 RenderCommandList 封装
├── theme/         # Theme, DesignTokens, ThemeScopeGuard, StyleRegistry, StyleScopeGuard
├── tree/          # Widget, RenderNode, RenderBox 持久化渲染树
└── widgets/       # 全部 48 个控件目录（每个视觉控件严格拆分 Data / Style / Logic 三层）
```

## 16×16 脏瓦片同源渲染管线

1. **声明与挂载**：轻量 `Widget` 描述挂载为持久化 `RenderBox` 树。
2. **细粒度状态更新**：`State<T>` 变更直接更新对应 `RenderNode` 并局部标脏，不触发整树重建。
3. **单遍约束布局**：仅对标脏子树运行 `measure` / `layout`。
4. **扁平绘制指令录制**：通过 `PaintContext` 录制圆角矩形、SDF 路径、字形串、图像与模糊区域。
5. **瓦片分箱与增量光栅化**：`KerneTile-Core` 按 16×16 像素瓦片计算哈希，仅重绘变化瓦片；GPU Compute（D3D12 / Vulkan / Metal / WebGPU）与多线程 SIMD CPU 光栅器（Pure-GDI / Linux / Web 回退）共享完全一致的混合与抗锯齿数学模型。静止状态下 CPU 占用 **0%**。

<RelatedLinks :items="[
  { title: 'v2.3 三层解耦与可插拔样式', description: '深入了解 Data / Style / Logic 分层与 StyleRegistry', link: '/guides/styling/pluggable-styles' },
  { title: 'API 模块总览', description: '按模块查阅核心 C++ 类与头文件', link: '/api/' }
]" />
