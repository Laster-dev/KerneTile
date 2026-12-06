# v2.0 流式链式 DSL

KerneTile v2.0 采用 **SwiftUI / Flutter 风格的流式链式 DSL（Fluent Chaining DSL）**，在纯标准 C++20 语法内实现高可读性、无序属性配置与零额外运行时包装开销。

## 三条核心语法规则

### 1. 最核心 1 个参数进构造函数

每个控件把最具语义代表性的 1 个参数作为构造入参，消除冗余键名：

```cpp
ktui::Text("系统状态")
ktui::Button("保存更改")
ktui::Checkbox("开机自动启动")
ktui::Slider(0.75f)
ktui::SettingsCard("外观与主题")
```

### 2. 容器直接用 `{ ... }` 装载子控件

所有单子项与多子项容器支持列表初始化直接包裹子控件，形成直观的树状缩进：

```cpp
ktui::VStack {
    ktui::Text("账户设置").font_size(20.0f).font_weight(ktui::FontWeight::SemiBold),
    ktui::Box {
        ktui::HStack {
            ktui::TextBox().placeholder("输入邮箱地址"),
            ktui::Button("验证").variant(ktui::ButtonVariant::Accent)
        }
        .spacing(8.0f)
    }
    .theme_card(true)
    .padding(16.0f)
}
.spacing(12.0f)
```

### 3. 属性、事件、绑定与样式完全无序链式调用

依托 `FluentMixin<Derived, RenderT>` 提供的 `&` / `&&` 引用限定零拷贝 Setter，所有修饰方法可按**任意顺序**串联，最后自动隐式转换为 `WidgetPtr`：

```cpp
ktui::Button("导出报告")
    .on_click(on_export)
    .bind(&ktui::RenderButton::set_loading, is_exporting)
    .style<MyCompactButtonStyle>()
    .variant(ktui::ButtonVariant::Accent)
    .max_width(200.0f)
```

## 为什么这套 DSL 既快又省体积？

- **零包装绑定存储**：基类 `Widget` 仅持有一个惰性 `std::unique_ptr<BindingStorageBase>`；未调用 `.bind()` 时零堆分配，调用 `.bind()` 时也无需旧版 `BoundWidget` 的双层节点包装。
- **控件级死代码裁剪（DCE）**：每个 Setter 与每个控件的实现都位于独立编译单元或内联函数中；在 MSVC `/GL /LTCG /OPT:REF` 或 Clang-CL `-Oz -flto -ffunction-sections` 下，未用到的控件与未调用的属性会自动从最终 `.exe` 中彻底裁剪。

<RelatedLinks :items="[
  { title: '约束传递布局协议', description: '理解单遍 BoxConstraints 测量与定位机制', link: '/guides/layout/constraints' },
  { title: '单向与双向绑定', description: '掌握 .bind() 与 .bind_two_way() 完整用法', link: '/guides/state/bindings' }
]" />
