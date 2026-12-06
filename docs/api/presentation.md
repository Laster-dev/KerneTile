# Presentation & RenderTree API

头文件：`<ktui/tree/widget.hpp>`、`<ktui/tree/render_node.hpp>`、`<ktui/tree/render_box.hpp>`、`<ktui/presentation/paint_context.hpp>`

## 渲染树基类

| 类 | 职责 |
| :--- | :--- |
| `Widget` / `WidgetPtr` | 轻量声明式描述基类；`create_render_node()` 创建对应持久化渲染节点 |
| `RenderNode` | 渲染树节点基类，管理父子拓扑与脏标记（`mark_needs_paint()` / `mark_needs_layout()`） |
| `RenderBox` | 二维盒模型渲染节点基类，提供 `perform_layout(const BoxConstraints&)`、`paint(PaintContext&, PointF)`、命中测试与拖拽钩子 |

## `PaintContext` 常用绘制原语

| 类别 | 主要方法 |
| :--- | :--- |
| **基础几何与圆角** | `draw_rect`、`draw_rounded_rect`（G2 超椭圆）、`draw_rounded_rect_stroke`、`draw_circle`、`draw_line` |
| **矢量路径（SDF）** | `draw_path_fill`、`draw_path_stroke`（解析胶囊抗锯齿） |
| **文本排版** | `draw_text`、`draw_text_centered`（线性空间亚像素 + 彩色 Emoji） |
| **图像与离屏纹理** | `draw_image`（支持 `frame_revision` 原地复用图集槽位） |
| **状态栈与特效** | `push_clip_rect` / `pop_clip_rect`、`push_opacity` / `pop_opacity`、`draw_backdrop_blur`、`draw_pointer_reveal_rounded` |
