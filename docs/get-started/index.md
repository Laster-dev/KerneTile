# 入门概览与学习路径

**KerneTile (KTUI)** 是一个面向 **C++20** 的超轻量跨平台声明式 UI 框架，内置 Fluent 2 / WinUI 3 默认设计语言，支持全量控件三层解耦可插拔样式（v2.3.0），并依托 **KerneTile-Core** 实现 GPU Compute 与多线程 SIMD CPU 16×16 脏瓦片双后端同源渲染。

## 推荐学习路径

<DocCardGrid :columns="2" :items="[
  {
    title: '1. 安装与集成方式',
    badge: '第一步',
    description: '根据你的工程类型选择 CMake FetchContent、单文件 C++20 Module (kernetile.ixx) 或双文件 SDK。',
    link: '/get-started/installation'
  },
  {
    title: '2. 创建第一个完整应用',
    badge: '实战教程',
    description: '分步构建包含 NavigationView、响应式状态、深浅色波纹切换与系统设置页的标准 WinUI 3 应用。',
    link: '/get-started/first-app'
  },
  {
    title: '3. 架构与四仓生态',
    badge: '心智模型',
    description: '理解 KerneTile、KerneTile-Core、KTUI-Extras 与 KerneTile-OverlayExt 的职责边界与渲染管线。',
    link: '/get-started/project-structure'
  },
  {
    title: '4. 从 v1.x 升级至 v2.3',
    badge: '迁移指南',
    description: '从聚合初始化器迁移至 v2.0 流式链式 DSL，并接入 v2.3 三层可插拔样式体系。',
    link: '/get-started/migration-v2'
  }
]" />

## 框架硬性编译约束

在开始编码前，请留意以下三条全局工程约束（确保你的代码兼容框架的极致体积模式）：

1. **C++20 标准**：需支持 Concepts、Designated Initializers 与现代模板特性（MSVC 19.38+、Clang-CL 17+、Clang 16+、GCC 12+、Emscripten 3.1.56+）。
2. **零异常（No Exceptions）与零 RTTI**：框架内部不使用 `try`/`catch`/`throw` 或 `dynamic_cast`，兼容 `/EHs-c- /GR-` 与 `-fno-exceptions -fno-rtti`。
3. **Windows 源码编码**：使用 MSVC 编译包含中文或 Unicode 字面量的源码时，请始终传递 `/utf-8`。
