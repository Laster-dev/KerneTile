# KerneTile / KTUI 全平台完美对接与工程完备化长期路线图

> 本文档为 KerneTile / KTUI 的长期演进与补齐计划，按 **M1 – M5** 五个可独立验收交付的里程碑拆分，覆盖测试与 CI 门禁、六端 PAL 能力拉齐、系统级集成、无障碍（A11y）以及 CMake 生态与代码规范闭环。

```mermaid
flowchart LR
    M1["M1: 测试与 CI 门禁\n(回归测试 + Web/Android CI + Lint)"]
    M2["M2: 桌面与 Wayland 核心补齐\n(Win32/X11/macOS + Wayland 剪贴板/IME/触控)"]
    M3["M3: 系统集成全平台拉齐\n(拖放 + 托盘 + 富剪贴板 + Android SAF)"]
    M4["M4: 跨平台无障碍 A11y\n(macOS + Linux + Android)"]
    M5["M5: 工程与生态收尾\n(find_package + 3文件收敛 + Gallery State<T>)"]
    M1 --> M2 --> M3 --> M4 --> M5
```

---

## 各平台当前对接基线

| 能力模块 | Windows (Win32) | macOS (Cocoa) | Linux X11 | Linux Wayland | Android (NDK) | Web (WASM) |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **窗口 & 渲染 (GPU/CPU)** | ✅ D3D12 / GDI | ✅ Metal / CG | ✅ Vulkan / X11 | ✅ `xdg-shell` / `wl_shm` | ✅ Vulkan / CPU | ✅ WebGPU / Canvas2D |
| **多窗口** | ✅ | ✅ | ✅ | ✅ | ❌ 单窗口 | ❌ 单画板 |
| **真实刷新率 (VSync)** | ✅ `VREFRESH` | ✅ `CVDisplayLink` | ⚠️ 写死 `60` | ⚠️ 依赖回调 | ⚠️ 默认值 | ✅ `rAF` |
| **原生 IME 组合与跟随** | ✅ IMM32 | ⚠️ 仅存坐标 | ✅ XIM | ❌ 缺 `zwp_text_input_v3` | ✅ JNI 双向同步 | ✅ DOM 隐藏输入桥 |
| **文本剪贴板** | ✅ | ✅ `NSPasteboard` | ✅ X11 Selection | ❌ 缺 `wl_data_device` | ✅ JNI | ⚠️ 读仅靠 JS 缓存 |
| **富剪贴板 (图片/文件)** | ✅ | ✅ | ❌ | ❌ | ❌ | ❌ |
| **原生文件对话框** | ✅ IFileDialog | ✅ NSOpen/SavePanel | ⚠️ `zenity`/`kdialog` | ⚠️ `zenity`/`kdialog` | ❌ 缺 SAF | ✅ `<input type=file>` |
| **系统级文件拖放** | ✅ `WM_DROPFILES` | ❌ | ❌ 缺 XDND | ❌ 缺 `wl_data_device` | — | ✅ HTML5 Drop |
| **无障碍 (A11y / 读屏)** | ✅ UIA | ❌ 缺 `NSAccessibility` | ❌ 缺 AT-SPI | ❌ 缺 AT-SPI | ❌ 缺 `NodeProvider` | ✅ ARIA DOM 镜像 |
| **桌面壁纸 Mica 采样** | ✅ | ✅ | ❌ | ❌ | — | — |
| **系统托盘 (`system_tray`)** | ✅ | ❌ | ❌ | ❌ | — | — |
| **触控 & 触感反馈** | ⚠️ 基础触控 | ⚠️ 触控板 | ✅ XI2 触控 | ❌ 缺 `wl_touch` | ✅ 多点+压感+Haptic+返回 | ✅ Pointer Touch |
| **窗口图标 (`set_icon`)** | ❌ 空壳 | ✅ | ❌ 空壳 | ❌ 空壳 | — | — |

---

## Milestone 1：自动化测试护城河与全端 CI 门禁

- [x] **新增切页自毁 UAF 回归测试**（[`tests/test_ktui_e2e_app.cpp`](../tests/test_ktui_e2e_app.cpp)）
  - 模拟 `PointerDown` + `PointerUp` 点击 `ScrollView` 内按钮触发 `NavigationView` 切页销毁旧子树，覆盖鼠标点击、触控点击、键盘 `Enter`/`Space` 激活三条路径（同步捕获并修复了 `DragGestureRecognizer` 触控抬起 `resolve_pointer(Rejected)` 后的 UAF 段错误）。
- [x] **新增高频控件交互回归用例**（[`tests/test_ktui_e2e_app.cpp`](../tests/test_ktui_e2e_app.cpp)）
  - 覆盖 `NavigationView` 切页、`Tab`/`Shift+Tab` 焦点遍历及全控件核心交互链路。
- [x] **新增控件级无头单元测试套件**（[`tests/test_ktui_widgets_unit.cpp`](../tests/test_ktui_widgets_unit.cpp) + [`CMakeLists.txt`](../CMakeLists.txt)）
  - 按分类验证布局边界（零尺寸、超长 UTF-8、空集合）、`DataGrid` 排序边界、`State<T>` 共享句柄生命周期安全与三层拆分后的样式解析器正确性。
- [x] **扩充 PR/Push CI 门禁**（[`.github/workflows/ci-test.yml`](../.github/workflows/ci-test.yml)）
  - 新增 `build-web-smoke`（Emscripten 编译 `ktui_gallery` + `node ktui_gallery.js --capture-only`）；
  - 新增 `build-android-smoke`（Gradle `assembleDebug` 验证 NDK + Kotlin + JNI 签名一致性）；
  - 新增 `lint-check`（校验行尾符、禁入二进制/杂项产物与文档死链规范）。

---

## Milestone 2：桌面与 Wayland 核心体验补齐

- [x] **Windows 窗口图标**（[`KTUI/src/pal/win32_backend.cpp`](../KTUI/src/pal/win32_backend.cpp)）
  - 实现 `Win32Window::set_icon()`：支持 `.ico`（`LoadImageW`）及 `.png/.jpg/.bmp`（复用 `ImageBuffer::load_file()` → `CreateIconIndirect` → `WM_SETICON`，析构安全释放 `DestroyIcon`）。
- [x] **Linux X11 真实刷新率与窗口图标**（[`KTUI/src/pal/linux_backend.cpp`](../KTUI/src/pal/linux_backend.cpp)）
  - 动态 `dlopen("libXrandr.so.2")` 查询当前显示器真实刷新率替代硬编码 `60`（无 XRandR 时回退 `60`）；
  - 实现 `_NET_WM_ICON` 窗口图标设置。
- [x] **macOS 完整 IME 组合输入与候选框跟随**（[`KTUI/src/pal/macos_backend.mm`](../KTUI/src/pal/macos_backend.mm)）
  - `KTUIMacOSView` 已完整实现 `<NSTextInputClient>` 组合输入与候选框定位。
- [x] **Linux Wayland 核心补齐**（[`KTUI/CMakeLists.txt`](../KTUI/CMakeLists.txt)、[`KTUI/src/pal/wayland_backend.hpp`](../KTUI/src/pal/wayland_backend.hpp)、[`KTUI/src/pal/wayland_backend.cpp`](../KTUI/src/pal/wayland_backend.cpp)）
  - 接入 `wl_data_device_manager` / `wl_data_device` 实现文本剪贴板读写与 `text/uri-list` 文件拖放；
  - 可选集成 `text-input-unstable-v3.xml` 对接 `zwp_text_input_v3` 实现原生中文 IME 与候选框跟随；
  - 在 `wl_seat` 绑定 `wl_touch` 补齐触控事件；
  - 监听 `wl_output::mode` 上报真实刷新率。

---

## Milestone 3：跨平台系统集成拉齐

- [x] **macOS 原生文件拖放**（[`KTUI/src/pal/macos_backend.mm`](../KTUI/src/pal/macos_backend.mm)）
  - 已注册 `NSPasteboardTypeFileURL` 并实现 `draggingEntered:` / `performDragOperation:` 派发 `PlatformEventType::FileDrop`。
- [x] **Linux Wayland 文件拖放**（[`KTUI/src/pal/wayland_backend.cpp`](../KTUI/src/pal/wayland_backend.cpp)）
  - 复用 `wl_data_device` 处理 `drop` 读取 `text/uri-list` 并百分号解码。
- [ ] **Linux X11 文件拖放（XDND v5）与 X11 富剪贴板**（[`KTUI/src/pal/linux_backend.cpp`](../KTUI/src/pal/linux_backend.cpp)、[`KTUI/src/pal/rich_clipboard.cpp`](../KTUI/src/pal/rich_clipboard.cpp)）
  - 需在 Linux 桌面真机环境下按 X11 Selection / XDND v5 协议逐步联调。
- [x] **macOS 系统托盘**（[`KTUI/src/pal/system_tray.cpp`](../KTUI/src/pal/system_tray.cpp)、[`KTUI/src/pal/macos_backend.mm`](../KTUI/src/pal/macos_backend.mm)）
  - macOS 接入 `NSStatusBar.systemStatusBar` + `NSMenu`（Linux D-Bus `StatusNotifierItem` 留待后续可选依赖引入）。
- [x] **Android SAF 原生文件选择器**（[`KTUI/src/pal/file_dialog.cpp`](../KTUI/src/pal/file_dialog.cpp)、[`KerneTileBridge.kt`](../android/app/src/main/java/com/kernetile/gallery/KerneTileBridge.kt)、[`MainActivity.kt`](../android/app/src/main/java/com/kernetile/gallery/MainActivity.kt)）
  - 对接 `ACTION_OPEN_DOCUMENT` / `ACTION_CREATE_DOCUMENT` / `ACTION_OPEN_DOCUMENT_TREE`，打通 `FileDialog::show()` 异步 JNI 回调。

---

## Milestone 4：跨平台无障碍（A11y）桥接

- [x] **macOS VoiceOver 无障碍播报与焦点通知**（[`KTUI/src/pal/macos_backend.mm`](../KTUI/src/pal/macos_backend.mm)）
  - 接入 `IA11yBridge` 与 `NSAccessibilityAnnouncementRequestedNotification` 实现焦点与提示朗读。
- [x] **Android TalkBack 无障碍播报与焦点通知**（[`KTUI/src/pal/android_backend.cpp`](../KTUI/src/pal/android_backend.cpp)、[`MainActivity.kt`](../android/app/src/main/java/com/kernetile/gallery/MainActivity.kt)）
  - 接入 `IA11yBridge` 并通过 JNI 调用 `surfaceView.announceForAccessibility()` 支持 TalkBack 朗读。
- [ ] **Linux Orca（AT-SPI2 / D-Bus）完整代理树**（需在带 D-Bus/ATK 的 Linux 桌面环境联调）。

---

## Milestone 5：工程规范与生态闭环收尾

- [x] **CMake 包配置模板**（[`cmake/KerneTileConfig.cmake.in`](../cmake/KerneTileConfig.cmake.in) + [`CMakeLists.txt`](../CMakeLists.txt)）
  - 新增 `KerneTileConfig.cmake.in` 并随 `KERNETILE_INSTALL` 安装（上游 `KerneTile-Core` 补齐 `install(EXPORT)` 后即可无缝联动）。
- [x] **控件三文件目录 100% 统一**（`KTUI/include/ktui/widgets/{navigation_view,textbox,text_area}/`）
  - 已将全部 `*_widget.hpp` 合并回 `*_logic.hpp` 并移除冗余文件。
- [ ] **Gallery 示例状态治理**（将 `gallery_app.hpp` 150+ 字段渐进迁移为页面局部 `State<T>`）。

---

## Phase 6：对标 ImGui / GPUI 的框架内核升级（已完成）

- [x] **真响应式派生属性 `Derived<T>` / `ktui::computed(fn, deps...)`**（[`KTUI/include/ktui/binding/computed.hpp`](../KTUI/include/ktui/binding/computed.hpp)）
  - 公有继承 `State<T>`，自动订阅多依赖并 Memoization 去重，可直接传入 `.bind(...)`。
- [x] **`O(N)` 原地 Keyed Reconciliation**（[`KTUI/include/ktui/tree/reconciliation.hpp`](../KTUI/include/ktui/tree/reconciliation.hpp)）
  - 哈希索引 + 同序原地零卸载快路径，避免冗余 `on_unmounted` / `on_mounted`。
- [x] **ImGui 风格零堆分配 120 帧性能遥测 `FrameTelemetry`**（[`KTUI/include/ktui/app/frame_telemetry.hpp`](../KTUI/include/ktui/app/frame_telemetry.hpp) + [`Window::telemetry()`](../KTUI/include/ktui/app/window.hpp)）
  - 实时统计 `layout_ms` / `paint_ms` / `total_ms` / `p95_frame_ms` / `estimated_fps`。

---

## 验收标准

每个里程碑完成均需满足：
1. Windows D3D12（`win-default`）与 Pure-GDI（`win-pure-gdi`）双预设 Release 编译通过，且 `ctest` 100% 通过；
2. `python scripts/amalgamate.py --out dist/amalgamation` 单文件 SDK（`kernetile.hpp` / `kernetile.cpp` / `kernetile.ixx`）生成正常；
3. GitHub Actions CI（Windows / Linux / macOS / Web / Android）全部通过。
