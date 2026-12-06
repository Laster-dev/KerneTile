# Derived 派生属性与 ObservableList

当界面显示内容依赖多个状态的组合计算，或需要管理动态增删改的集合数据时，可使用 `ktui::computed(...)`（返回 `Derived<T>`）与 `ktui::ObservableList<T>`。

## 1. 响应式派生属性：`Derived<T>`

头文件：`<ktui/binding/computed.hpp>`

`Derived<T>` 公有继承自 `State<T>`，具备以下特性：
- **多依赖自动订阅**：传入一个或多个 `State<U>` / `Property<U>` / `Derived<U>`，任一依赖变化即自动重算；
- **值相等去重（Memoization）**：若重算结果与旧值相等，不会触发下游 UI 重绘；
- **安全自动退订**：析构时通过 `weak_ptr` 存活令牌自动从所有上游依赖退订，杜绝 UAF；
- **无缝对接 `.bind()`**：可直接传给任意控件的 `.bind(&RenderXxx::set_xxx, derived)`。

```cpp
ktui::State<double> price{199.0};
ktui::State<int> quantity{2};
ktui::State<double> discount{0.9};

auto total_label = ktui::computed([&]() {
    double total = price.get() * quantity.get() * discount.get();
    char buf[64];
    std::snprintf(buf, sizeof(buf), "合计：¥ %.2f", total);
    return std::string(buf);
}, price, quantity, discount);

ktui::Text()
    .font_size(20.0f)
    .font_weight(ktui::FontWeight::SemiBold)
    .tabular_nums(true)
    .bind(&ktui::RenderText::set_text, total_label);
```

## 2. 可观察动态列表：`ObservableList<T>`

头文件：`<ktui/binding/observable_list.hpp>`

`ObservableList<T>` 封装标准动态数组并在增、删、改、重置时派发精确的 `ListChangeEvent`（含 `type`、`index`、`count`）：

```cpp
ktui::ObservableList<std::string> tasks;

uint64_t sub_id = tasks.subscribe([](const ktui::ListChangeEvent& ev) {
    switch (ev.type) {
        case ktui::ListChangeType::Added:   /* 局部插入 */ break;
        case ktui::ListChangeType::Removed: /* 局部删除 */ break;
        case ktui::ListChangeType::Updated: /* 单项刷新 */ break;
        case ktui::ListChangeType::Reset:   /* 全量清空 */ break;
    }
});

tasks.push_back("编写文档");
tasks.insert(0, "需求评审");
tasks.set(1, "编写 VitePress 手册");
tasks.erase(0);
tasks.unsubscribe(sub_id);
```

## 3. `ListState<T>` 与 `VirtualList` / `DataGrid` 局部 Diff 深度联动

类似 `State<T>` 托管 `Property<T>`，**`ktui::ListState<T>`** 以引用计数托管 `ObservableList<T>`，可安全按值捕获进 Lambda 与页面构建函数，并直接通过 `.bind_items(...)` / `.bind_rows(...)` 接入虚拟列表与数据表格：

- **增（`push_back` / `insert`）**：仅平移可视池中受影响索引并按需挂载新露出行；
- **改（`set` / `notify_item_changed`）**：若目标行在视口内仅重建那 1 行，若在视口外**零重建、零重绘**；
- **删（`erase`）**：仅卸载被删行并平移后续索引；`DataGrid` 在增删改时自动保持用户拖拽列宽、滚动位置与当前排序列。

```cpp
ktui::ListState<std::string> logs{"[INFO] Engine ready", "[INFO] Loaded theme"};

ktui::VirtualList()
    .item_height(32.0f)
    .height(300.0f)
    .bind_items(logs, [](size_t idx, const std::string& line) -> ktui::WidgetPtr {
        return ktui::Text("#" + std::to_string(idx) + "  " + line).tabular_nums(true);
    });

// 后续随时增量更新，自动局部 Diff 刷新
logs.push_back("[INFO] Connected");
logs.set(0, "[OK] Engine ready");
```

<RelatedLinks :items="[
  { title: '跨线程 UI 派发 (Dispatcher)', description: '从后台工作线程安全更新 State 与 ObservableList', link: '/guides/state/threading' },
  { title: 'VirtualList 虚拟化列表', description: '高效渲染十万级至百万级动态列表项', link: '/widgets/collections/virtual-list' }
]" />
