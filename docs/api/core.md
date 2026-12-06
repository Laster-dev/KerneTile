# Core 基础类型 API

头文件：`<ktui/pal/platform_types.hpp>`、`<ktui/core/fn.hpp>`、`<ktui/core/light_mutex.hpp>`

## 几何与颜色原语

| 类型 | 定义与常用构造 | 说明 |
| :--- | :--- | :--- |
| `Vec2` / `PointF` | `struct Vec2 { float x{0}, y{0}; };` | 二维逻辑像素坐标或尺寸（`PointF` 为 `Vec2` 别名） |
| `Rect` | `struct Rect { float x, y, width, height; };` | 矩形区域 |
| `EdgeInsets` | `EdgeInsets(all)` / `EdgeInsets(vert, horiz)` / `EdgeInsets(t, r, b, l)` | 四边内边距/外边距 |
| `Color` | `struct Color { float r, g, b, a; };` | `[0.0, 1.0]` 归一化浮点色；静态常量 `Color::white()`、`Color::black()`、`Color::transparent()` |

## `Fn<Signature>`

轻量、兼容零异常与零 RTTI 的可调用对象封装（替代重量级 `std::function`），内置小对象栈缓冲区优化（SBO），捕获少量状态（如 `State<T>`、指针）时零堆分配。

## `LightMutex`

面向低竞争跨线程同步的轻量互斥锁（用于 `Dispatcher` 与内部资源表），避免在 Windows 上拉入重型标准库互斥实现。
