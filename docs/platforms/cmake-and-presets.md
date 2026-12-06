# CMake 选项与 Presets

KerneTile 使用 CMake 3.20+ 与 `CMakePresets.json` 统一管理跨平台构建与测试。

## 全部 CMake 选项

| 选项 | 默认值 | 说明 |
| :--- | :--- | :--- |
| `KERNETILE_ENABLE_LTO` | `ON` | 控制 Release 是否启用 Full LTO / LTCG / Outliner（CI 单元测试与开发期可置 `OFF` 提速数倍） |
| `KERNETILE_GPU_COMPUTE` | `ON` | 启用 GPU Compute 瓦片合成；关闭后使用多线程 SIMD CPU 光栅器 |
| `KERNETILE_WINDOWS_PURE_GDI` | `OFF` | Windows 纯 CPU + GDI 模式，自动关闭 GPU Compute，零 `d3d12.dll`/`dxgi.dll` 依赖 |
| `KERNETILE_STATIC_UCRT` | `OFF` | 默认使用 Hybrid CRT 动态链接系统 `ucrtbase.dll`；仅兼容无 KB2999226 的 Win7 时开启 `ON` |
| `KERNETILE_BUILD_KTUI` | `ON` | 构建 KTUI 声明式 UI 静态库 |
| `KERNETILE_BUILD_EXAMPLES` | `ON` | 构建 52 页官方展厅 `ktui_gallery`（作为子项目集成或仅跑单测时置 `OFF`） |
| `BUILD_TESTING` | `ON` | 构建单元测试与 E2E 测试套件 |
| `KTUI_GALLERY_PCH` | `OFF` | 为 `ktui_gallery` 开启 `<ktui/ktui.hpp>` 预编译头，加速日常迭代 |
| `KERNETILE_CORE_LOCAL_DIR` | `""` | 指定本地 `KerneTile-Core` 源码目录（存在 `../KerneTile-Core` 时自动识别） |
| `KERNETILE_ZIG_CXX` | `OFF` | Linux 下使用 `zig c++` 锁定低版本 glibc 实现跨发行版便携运行 |
| `KERNETILE_STATIC` | `OFF` | 非 Windows 平台全静态链接（一般保持 `OFF`） |

## 常用 `CMakePresets.json` 预设

| 预设名称 | 工具链 | 用途 |
| :--- | :--- | :--- |
| `win-default` | Windows MSVC x64 | 默认 D3D12 + CPU 回退 |
| `win-clangcl` | Windows Clang-CL x64 | `-Oz` + Full LTO + Hybrid CRT 极致发布体积 |
| `win-pure-gdi` / `win-clangcl-gdi` | MSVC / Clang-CL | 纯 CPU + GDI 超低内存模式 |
| `win-ninja-clangcl` / `win-ninja-msvc` | Ninja Multi-Config | 并行增量编译，导出 `compile_commands.json` |
| `win-dev-pch` | Clang-CL + PCH | 预编译头 + Debug F12 DevTools，日常开发首选 |
| `win-minimal-sdk` | Clang-CL + Pure-GDI | 关闭示例与测试，输出极简静态库 |
| `linux-release` / `macos-release` / `web-release` | Clang / GCC / Emscripten | 跨平台发布构建 |

## CI 与增量编译加速建议

- 启用 `CCACHE_ENABLE=1` 自动挂载 `ccache`（推荐附带 `CCACHE_NOHASHDIR=true` 与 `CCACHE_COMPILERCHECK=content`）。
- 仅运行单元测试时传入 `-DKERNETILE_BUILD_EXAMPLES=OFF -DKERNETILE_ENABLE_LTO=OFF`。
