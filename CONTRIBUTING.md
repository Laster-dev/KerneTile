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
- **控件约定**：
  - 所有容器控件结构体中，`.child` / `.children` 放在最后一个字段，避免 C++20 指定初始化器顺序冲突。
  - 变更回调统一命名 `.on_change`；未设置尺寸/圆角哨兵优先使用 `-1.0f` 或 `std::optional<T>`。

## 本地构建与测试

```powershell
# 配置（默认开启单元测试）
cmake --preset win-default

# 构建 Release
cmake --build --preset win-default-release

# 运行全部测试
ctest --test-dir build -C Release --output-on-failure
```

提交 PR 前请确保所有 CTest 单元测试通过，且未将临时构建产物、`.o`/`.obj` 或 `.dmp` 文件纳入提交。
