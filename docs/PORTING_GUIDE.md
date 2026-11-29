# KerneTile & KTUI 跨平台移植指南

KerneTile 渲染内核为纯标准 C++20，内置多线程 SIMD CPU 瓦片光栅器与极简 Compute HAL，接入新平台仅需实现 **PAL（窗口/输入/帧提交）** 与可选的 **Compute 后端**。

---

## 1. 当前平台支持矩阵

| 平台 | PAL 后端 | 渲染管线 | 状态 |
| :--- | :--- | :--- | :--- |
| **Windows** | `win32_backend.cpp` (+ `win32_uia.cpp`) | D3D12 Compute / Pure-GDI CPU | 正式支持 |
| **Linux** | `wayland_backend.cpp`（原生 Wayland + `xdg-shell` + `fractional-scale-v1`）自动回退 `linux_backend.hpp`（X11） | Vulkan Compute / CPU (`wl_shm` / `XPutImage`) | 正式支持 |
| **Web (WASM)** | `web_backend.hpp` (+ `#ktui-a11y-root` 语义 DOM) | WebGPU Compute (`ui_compute.wgsl`) 自动回退 Canvas 2D CPU | 正式支持 |
| **Android** | `android_backend.hpp` (NDK) | Vulkan Compute / CPU (`ANativeWindow`) | 正式支持 |
| **macOS / iOS** | 预留 `create_apple_platform_backend()` (`KTUI_HAS_APPLE_BACKEND`) | Metal Compute / CoreGraphics CPU | 社区共建中 |
| **HarmonyOS / OpenHarmony** | 预留 `create_ohos_platform_backend()` (`KTUI_HAS_OHOS_BACKEND`) | Vulkan Compute / `OHNativeWindow` CPU | 社区共建中 |

> Linux 运行时默认在存在 `WAYLAND_DISPLAY` 环境变量时优先启用原生 Wayland 后端；可设置 `KTUI_FORCE_X11=1` 强制走 X11。

---

## 2. 接入 macOS / iOS（Metal + AppKit / UIKit）

1. **窗口与事件（PAL）**：
   - 新增 `KTUI/src/pal/apple_backend.mm`，实现 `IPlatformWindow` 与 `IPlatformBackend`，导出 `create_apple_platform_backend()` 并在 `KTUI/CMakeLists.txt` 中定义 `KTUI_HAS_APPLE_BACKEND=1`。
   - 首期可直接复用 CPU 瓦片光栅器：在 `present_rgba8_region()` 中将脏矩形拷贝至 `CGImage` / `IOSurface` 或 `CAMetalLayer` 纹理。
   - 文本引擎：新增 `src/text/coretext_text_engine.mm` 实现 `ITextEngine`（基于 CoreText `CTLine` / `CGContext` 栅格化 R8 字形）。
2. **Metal Compute 加速（可选）**：
   - 参考 `src/compute/ui_compute.hpp`（仅 `ready()` 与 `submit(const Frame&)` 两个虚函数）新增 `src/compute/ui_compute_metal.mm`，将 `shaders/ui_compute.wgsl` 转译为 MSL（可通过 `naga` 或 `spirv-cross` 自动生成）。

---

## 3. 接入 HarmonyOS / OpenHarmony

1. **窗口与事件（PAL）**：
   - 新增 `KTUI/src/pal/ohos_backend.cpp`，通过 `OH_NativeXComponent` 接收触摸/键盘/尺寸变化事件，实现 `create_ohos_platform_backend()` 并定义 `KTUI_HAS_OHOS_BACKEND=1`。
   - 在 `present_rgba8_region()` 中通过 `OH_NativeWindow_NativeWindowRequestBuffer` 锁存 `OHNativeWindowBuffer` 并拷贝脏区域 RGBA8 像素，随后 `OH_NativeWindow_NativeWindowFlushBuffer` 提交。
2. **GPU 加速（可选）**：
   - 复用 `src/compute/ui_compute_vulkan.cpp`，接入 `VK_OHOS_surface` 扩展即可复用现有 SPIR-V 计算着色器。
