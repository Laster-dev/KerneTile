# 从 v1.x 升级至 v2.3

本页汇总从 KerneTile `v1.x` 升级到 `v2.0`–`v2.3` 的关键变更与代码迁移对照。

## 1. v2.0 流式链式 DSL（Breaking Change）

`v2.0.0` 移除了基于 C++20 聚合指定初始化器的控件写法，全面切换为 **核心参数进构造 + 容器 `{ ... }` + 无序链式 `.prop(val)`**：

| 旧版 v1.x 写法 | 新版 v2.0+ 写法 |
| :--- | :--- |
| `Button { .text = "保存", .variant = ButtonVariant::Accent, .on_click = fn }` | `Button("保存").variant(ButtonVariant::Accent).on_click(fn)` |
| `VStack { .spacing = 12.0f, .children = { a, b } }` | `VStack { a, b }.spacing(12.0f)` |
| `Box { .padding = EdgeInsets(16.0f), .child = content }` | `Box { content }.padding(16.0f)` |
| `BoundWidget` 外层包装绑定 | 直接在任意位置链式调用 `.bind(...)` / `.bind_two_way(...)` |

::: info 非控件配置结构体保持不变
`WindowDesc`、`OverlayEntry`、`FileDialogOptions` 等纯配置描述符仍保留常规聚合结构体写法。
:::

## 2. v2.1 响应式生命周期防护

- 编译期 `= delete` 了 `.bind(..., const Property<T>&&)` 右值重载，阻止临时对象悬空绑定。
- 推荐所有页面/组件局部状态统一改用 **`ktui::State<T>`**；保留裸 `Property<T>` 仅用于生命周期长于 `Window` 的顶层 `AppState`。
- 新增可选中复制的轻量文本控件 **`TextBlock`**。

## 3. v2.3 全量三层解耦与可插拔样式

- 全部 45 个视觉控件均已拆分为 `*_data.hpp`、`*_style.hpp/.cpp`、`*_logic.hpp/.cpp` 三层，旧的外部调用代码 **100% 源码兼容**。
- 如需自定义某类控件外观，不再需要 fork 修改控件源码，直接继承对应 `I*Style` 并通过 `ktui::use_style<IStyle, MyStyle>()`、`StyleScopeGuard` 或 `.style<MyStyle>()` 注入即可。
- CMake 新增 `KERNETILE_ENABLE_LTO` 开关（默认 `ON`），开发与 CI 测试可传入 `-DKERNETILE_ENABLE_LTO=OFF` 显著加快链接速度。

<RelatedLinks :items="[
  { title: 'v2.0 流式链式 DSL 规范', description: '查阅完整 DSL 规则与绑定写法', link: '/guides/layout/fluent-dsl' },
  { title: 'v2.3 可插拔样式指南', description: '了解 45 个 I*Style 接口与 4 级覆盖优先级', link: '/guides/styling/pluggable-styles' }
]" />
