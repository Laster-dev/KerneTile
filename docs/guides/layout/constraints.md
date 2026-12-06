# 约束传递布局协议（BoxConstraints）

KTUI 采用与 Flutter 同源的 **单遍（Single-Pass）约束传递布局模型**，在 O(N) 时间内完成整棵树的精确测量与定位，杜绝多遍回溯带来的指数级布局卡顿。

## 布局黄金法则

> **约束向下传递（Constraints go down），尺寸向上汇报（Sizes go up），父节点决定子节点位置（Parent sets position）。**

```cpp
struct BoxConstraints {
    float min_width  = 0.0f;
    float max_width  = std::numeric_limits<float>::infinity();
    float min_height = 0.0f;
    float max_height = std::numeric_limits<float>::infinity();
};
```

## 三种常见约束形态

| 约束类型 | 条件 | 含义与典型来源 |
| :--- | :--- | :--- |
| **Tight（紧约束）** | `min == max` | 父节点强制子节点采用固定尺寸（如窗口根节点、`Box().size(200, 40)`） |
| **Loose（松约束）** | `min == 0, max < ∞` | 子节点在 `[0, max]` 间自行决定理想大小（如 `Center`、`Align`、`VStack` 交叉轴） |
| **Unbounded（无界约束）** | `max == ∞` | 子节点沿该轴可无限伸展（如 `ScrollView` 的滚动主轴） |

## 常见布局陷阱与解法

### 陷阱 1：在 `ScrollView` 内直接使用 `Expanded` / `Spacer`

`ScrollView` 在垂直滚动方向上向子控件传递 `max_height = ∞`。在无界主轴中放置 `Expanded` 或 `Spacer` 无法计算“剩余空间”。

- **正确做法**：给 `ScrollView` 内部的 `VStack` 使用自然高度（或显式设定固定 `.height(...)` 的局部容器后再放 `Expanded`）。

### 陷阱 2：`Box` 固定过小高度导致大字号被裁切

`Box` 默认 `clip_content(true)`。当内部包含 `font_size >= 28.0f` 的大号标题或仪表盘数字时，若硬编码 `.height(36.0f)` 会切掉字形上下边缘。

- **正确做法**：省略固定 `.height(...)` 让文本自然撑开，或至少预留 `font_size * 1.45f`。

### 陷阱 3：`Align` 在列表列中不会撑爆父容器

KTUI 中的 `Align` / `Center` 仅在父级传入 Tight 约束时扩展至最大尺寸；在有限宽度的卡片列中保持紧凑，不会把父容器横向撑爆。

<RelatedLinks :items="[
  { title: 'VStack / HStack 线性容器', description: '查阅主轴与交叉轴对齐参数', link: '/widgets/layout/vstack-hstack' },
  { title: 'Grid / ResponsiveGrid', description: '查阅多列矩阵与自适应列宽网格', link: '/widgets/layout/grid' },
  { title: 'Fluent 2 排版与视觉层级', description: '掌握高工艺桌面界面的比例与间距法则', link: '/guides/layout/fluent-design-rules' }
]" />
