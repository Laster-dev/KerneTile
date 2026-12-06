# Layout 约束与弹性引擎 API

头文件：`<ktui/layout/box_constraints.hpp>`、`<ktui/layout/flex_types.hpp>`、`<ktui/layout/flex_engine.hpp>`

## `BoxConstraints`

```cpp
struct BoxConstraints {
    float min_width  = 0.0f;
    float max_width  = std::numeric_limits<float>::infinity();
    float min_height = 0.0f;
    float max_height = std::numeric_limits<float>::infinity();

    Vec2 constrain(Vec2 desired) const noexcept;
    bool is_tight() const noexcept;
    BoxConstraints loosen() const noexcept;
    BoxConstraints deflate(EdgeInsets insets) const noexcept;
};
```

## 布局枚举

| 枚举 | 取值 | 适用控件 |
| :--- | :--- | :--- |
| `JustifyContent` | `FlexStart`、`FlexEnd`、`Center`、`SpaceBetween`、`SpaceAround`、`SpaceEvenly` | `VStack`、`HStack` |
| `AlignItems` | `FlexStart`、`FlexEnd`、`Center`、`Stretch` | `VStack`、`HStack` |
| `FlexFit` | `Loose`、`Tight` | `Flexible`、`Expanded` |
| `StackFit` | `Loose`、`Expand` | `ZStack` |
| `Alignment` | `TopLeft`、`TopCenter`、`TopRight`、`CenterLeft`、`Center`、`CenterRight`、`BottomLeft`、`BottomCenter`、`BottomRight` | `Align`、`Box`、`ZStack` |
