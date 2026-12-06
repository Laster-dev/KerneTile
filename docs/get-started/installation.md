# 安装与集成方式

KerneTile 提供三种零外部依赖的接入方案，可按项目规模与编译习惯自由选择。

## 方式一：CMake `FetchContent`（推荐）

适合正式桌面、跨平台与多文件 C++20 工程。KerneTile 会自动通过 `FetchContent` 拉取配套版本的 `KerneTile-Core` 内核。

```cmake
cmake_minimum_required(VERSION 3.20)
project(my_ktui_app LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
set(KERNETILE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    kernetile
    GIT_REPOSITORY https://github.com/Laster-dev/KerneTile.git
    GIT_TAG        v2.3.0
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(kernetile)

add_executable(my_ktui_app main.cpp)
target_link_libraries(my_ktui_app PRIVATE ktui)
```

::: tip 本地内核联调与离线构建
若你将 `KerneTile-Core` 克隆在同级目录 `../KerneTile-Core`，CMake 会自动识别并跳过网络下载；也可以通过 `-DKERNETILE_CORE_LOCAL_DIR=/path/to/KerneTile-Core` 显式指定路径。
:::

## 方式二：单文件 C++20 Module（`kernetile.ixx`）

适合极简工具、原型验证或不想维护复杂 CMake 配置的项目。从 [GitHub Releases](https://github.com/Laster-dev/KerneTile/releases) 下载单文件模块：

::: code-group

```powershell [Windows PowerShell]
curl.exe -fsSL -o kernetile.ixx https://github.com/Laster-dev/KerneTile/releases/latest/download/kernetile.ixx
```

```bash [Linux / macOS]
curl -fsSL -o kernetile.ixx https://github.com/Laster-dev/KerneTile/releases/latest/download/kernetile.ixx
```

:::

使用 MSVC 编译（`/O2` 或 Debug 下必须附带 `/bigobj`）：

```powershell
cl /nologo /std:c++20 /O2 /utf-8 /EHsc /bigobj /interface /c kernetile.ixx
cl /nologo /std:c++20 /O2 /utf-8 /EHsc main.cpp kernetile.obj /Fe:app.exe
```

::: warning 标准库头文件顺序
使用 `import kernetile;` 时，所有标准库 `#include`（如 `<string>`、`<vector>`、`<cmath>`）必须写在 `import kernetile;` **之前**。
:::

## 方式三：传统双文件 SDK（`kernetile.hpp` + `kernetile.cpp`）

适合暂未启用 C++20 Modules 的工具链（如 Clang-CL 极简模式、Linux GCC/Clang、旧版 IDE）：

```powershell
curl.exe -fsSL -o kernetile-hpp-cpp.zip https://github.com/Laster-dev/KerneTile/releases/latest/download/kernetile-hpp-cpp.zip
tar -xf kernetile-hpp-cpp.zip
```

也可以在克隆源码仓库后自行运行合并脚本生成最新 SDK：

```powershell
python scripts/amalgamate.py
```

## 从源码构建官方 52 页展厅（`ktui_gallery`）

```powershell
git clone https://github.com/Laster-dev/KerneTile.git
cd KerneTile
cmake --preset win-clangcl
cmake --build --preset win-clangcl-release --parallel 8
```

<RelatedLinks :items="[
  { title: '创建第一个完整应用', description: '从零搭建带侧边导航与设置页的 Fluent 2 应用', link: '/get-started/first-app' },
  { title: 'CMake 选项与 Presets', description: '查阅 Pure-GDI、LTO、ccache 等全部构建参数', link: '/platforms/cmake-and-presets' },
  { title: 'Windows 极致体积指南', description: '了解 Hybrid CRT 如何将单文件压缩至 ~500 KB', link: '/platforms/windows' }
]" />
