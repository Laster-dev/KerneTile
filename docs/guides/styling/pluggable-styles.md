# v2.3 三层解耦与可插拔样式

从 **v2.3.0** 起，KTUI 全部 **45 个视觉控件** 均完成了 **Data / Style / Logic 三层解耦重构**，并引入零 RTTI、O(1) 查找的 **`StyleRegistry`** 样式注入系统。

框架的所有交互逻辑、焦点导航、无障碍语义与布局约束不再耦合于 Fluent 2 / WinUI 3 外观——你可以在不修改任何框架源码的前提下，按单控件、局部子树或全局维度自由替换任意视觉语言。

## 一、三层架构规范

每个视觉控件目录（例如 `KTUI/include/ktui/widgets/button/`）严格拆分为三层：

| 层级 | 文件命名 | 职责边界 |
| :--- | :--- | :--- |
| **Data 层** | `*_data.hpp` | 纯业务数据（如 `ButtonData`）与交互状态快照（如 `ButtonInteractiveState`）。零渲染、零平台依赖。 |
| **Style 层** | `*_style.hpp`<br>`*_style.cpp` | 视觉配置结构体（`ButtonStyleConfig`）、语义交互事件（`ButtonStyleEvent`）、纯虚接口 **`IButtonStyle`** 及框架默认实现 **`FluentButtonStyle`**。全权负责测量、绘制与动效。 |
| **Logic 层** | `*_logic.hpp`<br>`*_logic.cpp` | DSL 描述符 `Button` 与渲染节点 `RenderButton`。负责命中测试、状态机、回调派发，持有 `std::unique_ptr<IButtonStyle>` 并将交互事件通知样式层。 |

### `StyleHost` 最小回调契约

样式层绝不反向依赖 `RenderBox` 或具体 `RenderXxx`，而是仅通过 `StyleHost` 请求重绘或重排：

```cpp
class StyleHost {
public:
    virtual ~StyleHost() = default;
    virtual void request_paint() = 0;   // 动画帧推进时请求重绘
    virtual void request_layout() = 0;  // 视觉测量尺寸变化时请求重排
};
```

::: info 每个控件实例拥有独立 Style 实例
`StyleRegistry` 存储的是工厂函数 `StyleFactory<IStyle>` 而非全局单例。每个控件挂载时独立创建一份样式对象，确保水波纹、按压弹簧与悬停渐变等动画状态彻底隔离、互不串扰。
:::

## 二、4 级样式覆盖优先级

```text
优先级 1（最高）：单控件显式覆盖 —— .style<MyStyle>() 或 .style(MyStyle{...})
        ↓ 未指定
优先级 2：局部作用域覆盖 —— StyleScopeGuard（支持多层栈式嵌套）
        ↓ 未命中
优先级 3：全局样式注册 —— ktui::use_style<IStyle, MyStyle>()
        ↓ 未注册
优先级 4（兜底）：框架内置默认 —— Fluent*Style（WinUI 3 / Fluent 2）
```

### 1. 全局替换与重置

```cpp
// 无参构造全局注册
ktui::use_style<ktui::IButtonStyle, MaterialButtonStyle>();

// 带配置参数原型拷贝注册
ktui::use_style<ktui::IButtonStyle>(MaterialButtonStyle{
    .pill_shape = true,
    .elevation  = 4.0f
});

// 恢复框架默认 FluentButtonStyle
ktui::reset_style<ktui::IButtonStyle>();
```

### 2. RAII 局部作用域：`StyleScopeGuard`

```cpp
ktui::WidgetPtr build_dialog_footer() {
    ktui::StyleScopeGuard scope;
    scope.use<ktui::IButtonStyle, CompactFlatButtonStyle>()
         .use<ktui::ICheckboxStyle, RoundedCheckboxStyle>();

    return ktui::HStack {
        ktui::Checkbox("不再提示"),
        ktui::Spacer(),
        ktui::Button("取消"),
        ktui::Button("确认").variant(ktui::ButtonVariant::Accent)
    }
    .spacing(8.0f);
} // 离开作用域自动弹出恢复外层样式
```

### 3. 单控件精准覆盖

```cpp
ktui::Button("立即升级")
    .variant(ktui::ButtonVariant::Accent)
    .style<PillGlowButtonStyle>();
```

## 三、全量 45 个可插拔 `I*Style` 接口索引

| 分类 | 可插拔样式接口 |
| :--- | :--- |
| **基础输入与选择** | `IButtonStyle`、`ICheckboxStyle`、`IToggleSwitchStyle`、`IRadioButtonStyle`、`IRadioCardStyle`、`ISliderStyle`、`ISegmentedControlStyle`、`IComboBoxStyle`、`IDropDownButtonStyle`、`ISplitButtonStyle` |
| **文本与数值输入** | `ITextStyle`、`ITextBlockStyle`、`ILabelStyle`、`ITextBoxStyle`、`IPasswordBoxStyle`、`ITextAreaStyle`、`INumberBoxStyle`、`IAutoSuggestBoxStyle` |
| **视觉布局与容器** | `IBoxStyle`、`IScrollViewStyle`、`ISplitViewStyle`、`IExpanderStyle`、`ISettingsCardStyle`、`ISettingsExpanderStyle` |
| **导航与页签** | `INavigationViewStyle`、`IPivotStyle`、`ITabViewStyle`、`IBreadcrumbBarStyle` |
| **菜单与工具栏** | `IMenuBarStyle`、`ICommandBarStyle`、`IMenuFlyoutStyle` |
| **集合与数据展示** | `IVirtualListStyle`、`ITreeViewStyle`、`IDataGridStyle` |
| **媒体与图表** | `IImageStyle`、`ISvgStyle`、`IPersonPictureStyle`、`IChartStyle` |
| **弹窗与状态反馈** | `IContentDialogStyle`、`IInfoBadgeStyle`、`IInfoBarStyle`、`IProgressBarStyle`、`IProgressRingStyle`、`IToastStyle`、`ITooltipStyle` |

<RelatedLinks :items="[
  { title: '实战：编写自定义 IButtonStyle', description: '完整手写一个胶囊扁平风按钮样式并接入应用', link: '/guides/styling/custom-style-tutorial' },
  { title: 'Theme & StyleRegistry API 参考', description: '查阅 StyleRegistry 与 StyleScopeGuard 类签名', link: '/api/theme-and-style' }
]" />
