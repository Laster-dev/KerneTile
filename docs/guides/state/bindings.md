# 单向与双向绑定

KTUI 的绑定直接作用于持久化 `RenderNode`，状态改变时仅调用目标 setter 并标记对应 16×16 脏瓦片，**不重建 Widget 树**。

## 1. 单向绑定（`.bind`）

将 `State<T>`、`Property<T>` 或 `Derived<T>` 绑定至对应渲染节点的单参数 setter：

```cpp
ktui::State<std::string> msg{"等待连接..."};
ktui::State<bool> busy{false};

ktui::VStack {
    ktui::Text().bind(&ktui::RenderText::set_text, msg),
    ktui::Button("连接服务器")
        .variant(ktui::ButtonVariant::Accent)
        .bind(&ktui::RenderButton::set_loading, busy)
}
```

## 2. 带默认参数 Setter 的绑定（Lambda Applier）

在 C++ 中，带有默认参数的成员函数（例如 `set_value(float v, bool animate = true)`、`set_pane_open(bool open, bool animate = true)`、`set_selected_index(int i, bool notify = false)`）实际函数指针类型是双参数，不能直接传 `&RenderXxx::set_xxx`。

请使用 **Lambda Applier** 重载：

```cpp
ktui::State<float> volume{0.6f};
ktui::State<bool> pane_open{true};

ktui::Slider()
    .bind(volume, [](ktui::RenderSlider& n, float v) {
        n.set_value(v, false);
    });

ktui::NavigationView()
    .bind(pane_open, [](ktui::RenderNavigationView& n, bool open) {
        n.set_pane_open(open, true);
    });
```

## 3. 双向绑定（`.bind_two_way`）

交互输入控件均支持 `.bind_two_way(state)`，自动建立“状态 → UI”与“用户交互 → 状态”的双向同步：

| 控件 | 双向绑定值类型 |
| :--- | :--- |
| `ToggleSwitch`、`Checkbox`、`ToggleButton` | `bool` |
| `Slider` | `float` |
| `NumberBox` | `double` |
| `TextBox`、`PasswordBox`、`TextArea`、`AutoSuggestBox` | `std::string` |
| `ComboBox`、`SegmentedControl`、`RadioGroup`、`Pivot`、`TabView` | `int`（选中索引或选项值） |
| `NavigationView` | `std::string`（当前选中菜单项 ID） |

```cpp
ktui::State<std::string> query{""};
ktui::State<bool> case_sensitive{false};

ktui::HStack {
    ktui::TextBox().placeholder("搜索关键字").bind_two_way(query),
    ktui::Checkbox("区分大小写").bind_two_way(case_sensitive)
}
.spacing(10.0f)
```

<RelatedLinks :items="[
  { title: 'State 与 Property 生命周期', description: '避免局部 Property 悬空绑定的黄金法则', link: '/guides/state/state-and-property' },
  { title: 'Binding API 参考', description: '查阅 State、Property、FluentMixin 完整接口', link: '/api/binding' }
]" />
