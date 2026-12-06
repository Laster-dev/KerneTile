# Binding 响应式系统 API

头文件：`<ktui/binding/property.hpp>`、`<ktui/binding/computed.hpp>`、`<ktui/binding/observable_list.hpp>`、`<ktui/binding/binding.hpp>`

## `Property<T>` & `State<T>`

| 成员 | 说明 |
| :--- | :--- |
| `get() const` | 读取当前值（常引用或值） |
| `set(T value)` | 更新值并在值变化时通知全部订阅者 |
| `subscribe(Fn<void(const T&)>) -> uint64_t` | 订阅变更并返回订阅令牌 |
| `unsubscribe(uint64_t id)` | 按令牌取消订阅 |
| `alive_token()` | 返回 `std::weak_ptr<bool>`，用于安全防 UAF 绑定 |

> **生命周期规范**：页面/组件局部状态一律使用 `State<T>`（值拷贝共享 `shared_ptr<Property<T>>`）；`Property<T>&&` 绑定重载已 `= delete`。

## `Derived<T>` & `ktui::computed(...)`

```cpp
template <typename Func, typename FirstDep, typename... RestDeps>
auto computed(Func&& fn, FirstDep& first_dep, RestDeps&... rest_deps);
```

返回公有继承自 `State<ReturnType>` 的 `Derived<ReturnType>` 对象，自动追踪全部上游依赖并做 Memoization 去重，析构自动退订。

## `ObservableList<T>`

| 方法 | 派发事件 |
| :--- | :--- |
| `push_back(T)` / `insert(size_t, T)` | `ListChangeType::Added` |
| `erase(size_t)` | `ListChangeType::Removed` |
| `notify_item_changed(size_t)` | `ListChangeType::Updated` |
| `clear()` | `ListChangeType::Reset` |
| `subscribe(Listener)` / `unsubscribe(id)` | 订阅/退订 `ListChangeEvent` |

## `FluentMixin<Derived, RenderT>`

为所有声明式控件提供零包装的 `.bind(...)` 与 `.bind_two_way(...)` 链式绑定能力：
- `.bind(&RenderT::set_xxx, state_or_prop)`（单参数 setter）
- `.bind(state_or_prop, [](RenderT& node, T val) { ... })`（Lambda Applier，适配带默认参数 setter）
- `.bind_two_way(state_or_prop)`（交互输入控件双向同步）
