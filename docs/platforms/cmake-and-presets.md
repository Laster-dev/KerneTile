# CMake 选项与 Presets

手动配置需要 CMake 3.20 或更高版本。仓库使用第三版 `CMakePresets.json`，运行预设需要 CMake 3.21 或更高版本。

## 常用 CMake 选项（顶层手动配置）

| 选项 | 默认值 | 说明 |
| :--- | :--- | :--- |
| `KERNETILE_ENABLE_LTO` | `ON` | 控制 Release 是否启用 Full LTO / LTCG / Outliner（CI 单元测试与开发期可置 `OFF` 提速数倍） |
| `KERNETILE_GPU_COMPUTE` | `ON` | 启用 GPU Compute 瓦片合成；关闭后使用多线程 SIMD CPU 光栅器 |
| `KERNETILE_WINDOWS_D3D11` | `ON` | Windows GPU 默认使用 D3D11。关闭此选项可在启用 GPU 时选择 D3D12 |
| `KERNETILE_WINDOWS_PURE_GDI` | `OFF` | Windows 纯 CPU + GDI 模式，自动关闭 GPU Compute，零 `d3d12.dll`/`dxgi.dll` 依赖 |
| `KERNETILE_STATIC_UCRT` | `OFF` | 默认使用 Hybrid CRT 动态链接系统 `ucrtbase.dll`；仅兼容无 KB2999226 的 Win7 时开启 `ON` |
| `KERNETILE_BUILD_KTUI` | `ON` | 构建 KTUI 声明式 UI 静态库 |
| `KERNETILE_BUILD_EXAMPLES` | `ON` | 构建 52 页官方展厅 `ktui_gallery`（作为子项目集成或仅跑单测时置 `OFF`） |
| `BUILD_TESTING` | `OFF` | 构建单元测试与 E2E 测试套件 |
| `KTUI_GALLERY_PCH` | 跟随 `KTUI_ENABLE_PCH`（默认 `ON`） | 为 `ktui_gallery` 开启 `<ktui/ktui.hpp>` 预编译头，加速日常迭代 |
| `KERNETILE_INSTALL` | `OFF` | 生成供外部应用通过 `find_package(KerneTile CONFIG REQUIRED)` 使用的安装包 |
| `KERNETILE_ZIG_CXX` | `OFF` | Linux 下使用 `zig c++` 锁定低版本 glibc 实现跨发行版便携运行 |
| `KERNETILE_STATIC` | `OFF` | 非 Windows 平台全静态链接（一般保持 `OFF`） |

## 常用 `CMakePresets.json` 预设

| 预设名称 | 工具链 | 用途 |
| :--- | :--- | :--- |
| `win-default` | Windows MSVC x64 | 默认 D3D11 + CPU 回退 |
| `win-d3d12` | Windows MSVC x64 | D3D12 + CPU 回退，包含 WARP 对照测试 |
| `win-clangcl` | Windows Clang-CL x64 | `-Oz` + Full LTO + Hybrid CRT 极致发布体积 |
| `win-pure-gdi` / `win-clangcl-gdi` | MSVC / Clang-CL | 纯 CPU + GDI 超低内存模式 |
| `win-ninja-clangcl` / `win-ninja-msvc` | Ninja Multi-Config | 并行增量编译，导出 `compile_commands.json` |
| `win-dev-pch` | Clang-CL + PCH | 预编译头 + Debug F12 DevTools，日常开发首选 |
| `win-minimal-sdk` | Clang-CL + Pure-GDI | 关闭示例与测试，输出极简静态库 |
| `linux-release` / `macos-release` / `web-release` | Clang / GCC / Emscripten | 跨平台发布构建 |

## Windows 后端验证

以下命令在 VS x64 开发者 PowerShell 中执行。每个后端使用独立目录，避免复用 Pure GDI 强制关闭 GPU 的缓存。预设会启用测试，手动配置需传入 `-DBUILD_TESTING=ON`。

```powershell
foreach ($name in 'win-default', 'win-d3d12', 'win-pure-gdi') {
    $out = "build/$name"
    cmake --preset $name -B $out -DKERNETILE_BUILD_EXAMPLES=OFF
    cmake --build $out --config Release --parallel 6
    ctest --test-dir $out -C Release --output-on-failure --no-tests=error
}
```

仅 D3D12 配置执行 WARP 对照。可用 `ctest --test-dir build/win-d3d12 -C Release -R test_backend_conformance -V` 核对适配器及波形测试输出。

## CI 与增量编译加速建议

- 启用 `CCACHE_ENABLE=1` 自动挂载 `ccache`（推荐附带 `CCACHE_NOHASHDIR=true` 与 `CCACHE_COMPILERCHECK=content`）。
- 仅运行单元测试时传入 `-DKERNETILE_BUILD_EXAMPLES=OFF -DKERNETILE_ENABLE_LTO=OFF`。
