# 安装与集成方式

## 方式一　CMake 源码或安装包

当前源码树同时包含 `KTUI/` 和 `core/`。顶层 CMake 直接构建两者，更新仓库时一起更新。两种接入方式都链接 `KTUI::core`，目标会传递 C++20 和 MSVC 的 UTF-8 编译选项。可运行的最小工程见仓库中的 `tests/cmake_consumer/`。

### 从本地源码接入

将 KerneTile 放在应用目录的同级，或把 `SOURCE_DIR` 指到当前检出的源码目录。

```cmake
cmake_minimum_required(VERSION 3.20)
project(my_ktui_app LANGUAGES CXX)
include(FetchContent)
set(KERNETILE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(kernetile SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../KerneTile")
FetchContent_MakeAvailable(kernetile)

add_executable(my_ktui_app main.cpp)
target_link_libraries(my_ktui_app PRIVATE KTUI::core)
```

### 安装后接入

在仓库根目录使用 VS x64 开发者 PowerShell 和 Ninja 构建 Release 静态库，并用独立工程验证安装目录。

```powershell
cmake -S . -B build/sdk -G Ninja -DCMAKE_BUILD_TYPE=Release -DKERNETILE_INSTALL=ON -DKERNETILE_BUILD_EXAMPLES=OFF
cmake --build build/sdk --parallel 6
cmake --install build/sdk --prefix "$PWD/build/prefix"
cmake -S tests/cmake_consumer -B build/consumer -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/prefix"
cmake --build build/consumer --parallel 6
ctest --test-dir build/consumer --output-on-failure --no-tests=error
```

在应用的 `CMakeLists.txt` 中使用下面的配置。MSVC 消费方应匹配独立构建的静态运行库，Release 为 `/MT`，Debug 为 `/MTd`。移动整个安装目录后，将 `CMAKE_PREFIX_PATH` 指到新位置，并使用新的应用构建目录。

```cmake
cmake_minimum_required(VERSION 3.20)
project(my_ktui_app LANGUAGES CXX)
find_package(KerneTile CONFIG REQUIRED)
add_executable(my_ktui_app main.cpp)
target_link_libraries(my_ktui_app PRIVATE KTUI::core)
if (MSVC)
    set_property(TARGET my_ktui_app PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
```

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
