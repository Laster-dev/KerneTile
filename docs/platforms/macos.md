# macOS（Metal / Cocoa）

KerneTile 在 macOS 上使用原生 Cocoa 窗口桥接与 **Metal Compute** 瓦片渲染后端（支持自动 CPU 回退），最低部署目标为 **macOS 11.0**。

## 环境要求

- Xcode Command Line Tools（AppleClang 支持 C++20 与 Objective-C++20）
- CMake 3.20+ 与 Ninja

## 构建命令

```bash
cmake --preset macos-release
cmake --build --preset macos-release --parallel
```

- 支持 Apple Silicon（`arm64`）与 Intel（`x86_64`）架构及 Universal 通用二进制构建。
- Release 默认开启 `-Oz`、ThinLTO（受 `KERNETILE_ENABLE_LTO` 控制）与 `-Wl,-dead_strip`。
