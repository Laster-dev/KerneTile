# 跨平台支持矩阵

KerneTile 通过统一平台抽象层（PAL）与 `KerneTile-Core` 16×16 瓦片渲染内核，以同一份 C++20 业务源码原生覆盖五大平台。

| 平台 | 主渲染后端 | 自动回退后端 | 窗口与系统集成 | 架构支持 |
| :--- | :--- | :--- | :--- | :--- |
| **Windows** | D3D12 Compute | Pure-GDI SIMD CPU | Win32、Mica/MicaAlt、`IFileDialog`、Hybrid CRT | `x64` / `x86` / `arm64` |
| **WebAssembly** | WebGPU Compute | Canvas 2D SIMD CPU | Emscripten、`ResizeObserver`、隐藏 `<input>` IME | `wasm32` |
| **Android** | Vulkan Compute | SIMD CPU | Android NDK + Gradle、44px 触控人体工学 | `arm64-v8a` / `armeabi-v7a` |
| **Linux** | Vulkan / CPU | 多线程 SIMD CPU | X11 + Wayland、PangoCairo、Portal/GTK 文件框 | `x86_64` / `aarch64` |
| **macOS** | Metal Compute | SIMD CPU | Cocoa、`NSOpenPanel`、最低 macOS 11.0 | `arm64` / `x86_64` |

## 按平台深入阅读

<DocCardGrid :columns="2" :items="[
  {
    title: 'CMake 选项与 Presets',
    badge: '构建总览',
    description: '查阅全部 KERNETILE_* 构建选项、CMakePresets.json 预设与 ccache 增量加速。',
    link: '/platforms/cmake-and-presets'
  },
  {
    title: 'Windows (D3D12 / Pure-GDI / Hybrid CRT)',
    badge: '~500 KB',
    description: '掌握 Hybrid CRT 免运行库极致压缩、Pure-GDI 8.2 MB 超低内存模式与无黑框 GUI 子系统。',
    link: '/platforms/windows'
  },
  {
    title: 'WebAssembly (WebGPU / Canvas)',
    badge: '在线运行',
    description: '安装 Emscripten SDK、本地运行与打包、WebGPU 异步接管与视口自适应机制。',
    link: '/platforms/web'
  },
  {
    title: 'Android (NDK / Gradle)',
    badge: '89–120 FPS',
    description: 'Android Studio / Gradle 集成、统一响应式 NavigationView 外壳与体积剥离。',
    link: '/platforms/android'
  },
  {
    title: 'Linux (X11 / Wayland)',
    badge: '跨发行版',
    description: '系统依赖安装、静态 C++ 运行时便携链接与 zig c++ glibc 2.28 兼容方案。',
    link: '/platforms/linux'
  },
  {
    title: 'macOS (Metal / Cocoa)',
    badge: 'macOS 11+',
    description: 'Apple Silicon 与 Intel 通用二进制构建与 Metal 渲染配置。',
    link: '/platforms/macos'
  },
  {
    title: 'F12 DevTools、日志与测试',
    badge: '工程调试',
    description: 'Debug 专属 F12 检查器、Shift+F12 脏瓦片热力图、零开销日志宏与 CTest 套件。',
    link: '/platforms/devtools-and-testing'
  }
]" />
