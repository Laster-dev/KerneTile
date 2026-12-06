# Linux（X11 / Wayland）

KerneTile 在 Linux 上同时支持 **X11** 与 **Wayland** 协议，采用 PangoCairo 进行高质量系统字体排版与彩色 Emoji 渲染。

## 安装构建依赖（Ubuntu / Debian）

```bash
sudo apt-get update
sudo apt-get install -y ninja-build clang lld pkg-config \
    libpango1.0-dev libcairo2-dev libx11-dev libxi-dev libxcursor-dev \
    libwayland-dev libwayland-cursor0 libxkbcommon-dev
```

## 构建命令

```bash
cmake --preset linux-release
cmake --build --preset linux-release --parallel
```

## 跨发行版便携链接策略

默认采用 `-static-libstdc++ -static-libgcc` 静态绑定 C++ 运行时、动态链接系统 `glibc` 与显示库（与 AppImage / Chrome / Qt 一致），避免目标机缺失对应版本 `libstdc++.so.6` 的同时将体积控制在数百 KB。

若需要兼容更旧的发行版（锁定 `glibc 2.28`），可使用 `zig c++` 并开启：

```bash
cmake -S . -B build-zig -G Ninja -DCMAKE_BUILD_TYPE=Release -DKERNETILE_ZIG_CXX=ON
```
