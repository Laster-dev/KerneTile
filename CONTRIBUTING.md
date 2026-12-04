# Contributing to KerneTile (KTUI)

感谢参与 **KerneTile / KTUI** 的开发！提交代码前请遵循以下工程规范。

## 代码风格与约束

- **语言标准**：严格遵循 **C++20**（关闭编译器扩展），支持**无异常（`-fno-exceptions` / `/EHs-c-`）与无 RTTI（`-fno-rtti` / `/GR-`）** 编译。
- **格式与编码**：统一 UTF-8 无 BOM、LF 换行（`.bat`/`.cmd` 除外）、4 空格缩进；请使用根目录的 `.clang-format` 与 `.editorconfig`。
- **静态分析**：参考 `.clang-tidy` 检查潜在内存与性能隐患。
- **模块分层**：
  - 底层 2D 绘制内核位于独立仓库 [KerneTile-Core](https://github.com/Laster-dev/KerneTile-Core)。
  - `KTUI/include/ktui/` 仅暴露公共 API；`KTUI/src/` 严格作为 `PRIVATE` 实现目录，禁止外部目标直接 `#include` 内部路径。
  - `presentation/` / `pal/` / `tree/` / `layout/` 等底层模块禁止反向依赖 `widgets/`。
- **v2.0 流式链式 DSL 控件约定**：
  - 核心控件与数据项采用 SwiftUI / Flutter 式**流式链式 DSL**：最核心 1 个参数进入构造函数，容器直接支持 `{ child... }`（`std::initializer_list<WidgetPtr>`）与 `std::vector<WidgetPtr>` 构造，其余属性通过 `KTUI_FLUENT_PROP` / `KTUI_FLUENT_PROP_NOEXCEPT` 提供左值 `&` 与右值 `&&` 双重载链式修饰。
  - 控件 Builder 继承 `FluentMixin<Derived, RenderT>`，支持完全无序的 `.bind(...)` / `.bind_two_way(...)` 链式绑定，并在转为 `WidgetPtr` 时通过 `finalize_widget` 惰性挂载 `WidgetBindingStorage`（零绑定时零堆分配）。
  - 所有非模板渲染与交互实现拆出至 `KTUI/src/widgets/*.cpp`，头文件中 `operator WidgetPtr()` 统一在类外以 `KTUI_NOINLINE inline` 定义以控制调用点展开体积。
  - 变更回调统一命名 `.on_change`；未设置尺寸/圆角哨兵优先使用 `-1.0f` 或 `std::optional<T>`。
  - 提交前禁止在跟踪的 Markdown 文档中引入指向本地磁盘绝对路径的 URI 链接（CI `lint-check` 门禁会拦截）。

## 本地构建与测试

```powershell
# 配置（支持 win-default MSVC 或 win-clangcl Clang-CL）
cmake --preset win-clangcl

# 构建 Release
cmake --build --preset win-clangcl-release --parallel 8

# 运行全部测试
ctest --preset win-clangcl-release --output-on-failure
```

提交 PR 前请确保所有 CTest 单元测试与单文件 SDK 合并冒烟编译通过，且未将临时构建产物、`.o`/`.obj`/`.exe` 或 `.dmp` 文件纳入提交。
