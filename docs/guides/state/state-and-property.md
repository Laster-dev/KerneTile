# State 与 Property 生命周期

KTUI 提供两种响应式状态载体：`ktui::State<T>` 与 `ktui::Property<T>`。正确区分二者的生命周期契约，是避免悬空绑定与静默失效的关键。

## 核心对比

| 特性 | `ktui::State<T>`（推荐） | `ktui::Property<T>`（底层原语） |
| :--- | :--- | :--- |
| **所有权模型** | 轻量值句柄，内部持有 `std::shared_ptr<Property<T>>` | 栈/成员值对象，由宿主结构体管理生命周期 |
| **按值捕获进 Lambda** | 安全，所有副本共享同一份状态与引用计数 | 不可拷贝，只能按引用或裸指针捕获 |
| **用于页面构建函数** | **安全**（函数返回后绑定自动延长寿命） | **危险**（函数返回即析构，绑定立即失效） |
| **适用场景** | 所有页面、组件局部状态、回调函数共享状态 | 生命周期严格长于 `Window` 的顶层 `AppState` / `ViewModel` |

## 推荐写法：`State<T>`

```cpp
ktui::WidgetPtr build_panel() {
    ktui::State<bool> enabled{true};
    ktui::State<int> clicks{0};

    return ktui::VStack {
        ktui::ToggleSwitch("启用操作").bind_two_way(enabled),
        ktui::Button("执行")
            .bind(&ktui::RenderButton::set_disabled, ktui::computed([&]() {
                return !enabled.get();
            }, enabled))
            .on_click([clicks]() mutable {
                clicks.set(clicks.get() + 1);
            })
    }
    .spacing(10.0f);
}
```

## 编译期与 Debug 期安全防护

::: danger 严禁绑定局部 `Property<T>` 或解引用 `*shared_ptr`
`.bind(..., Property<T>&)` 与 `.bind_two_way(Property<T>&)` 仅保存裸指针与 `weak_ptr<bool>` 存活令牌：
1. 右值 `Property<T>&&` 重载已在编译期 `= delete`，防止临时对象通过编译；
2. 若在页面函数内绑定局部 `Property<T>` 或对 `std::shared_ptr<Property<T>>` 解引用 `*sp`，离开作用域后 `Property` 立即销毁，挂载时会在 Debug `stderr` 打印 `detail::warn_expired_binding()` 告警并退化为静默空操作。

**规则**：局部状态一律使用 `State<T>`；如果手头已有 `std::shared_ptr<Property<T>>`，请**直接传递 `sp` 本身，不要加 `*`**。
:::

<RelatedLinks :items="[
  { title: '单向与双向绑定', description: '掌握 .bind()、.bind_two_way() 与默认参数 Setter 写法', link: '/guides/state/bindings' },
  { title: 'Derived 派生与可观察列表', description: '学习多依赖自动重算与列表变更通知', link: '/guides/state/derived-and-lists' }
]" />
