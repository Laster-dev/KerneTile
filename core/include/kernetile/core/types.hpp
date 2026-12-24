#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>

namespace kernetile::core {

// KerneTile 引擎版本常量 (与 CMakeLists.txt 保持一致)
inline constexpr uint32_t kVersionMajor = 1;
inline constexpr uint32_t kVersionMinor = 2;
inline constexpr uint32_t kVersionPatch = 0;
inline constexpr const char* kVersionString = "1.2.0";

// 无效图元/裁剪索引哨兵值
constexpr uint32_t INVALID_INDEX_U32 = 0xFFFFFFFFu;
constexpr uint16_t INVALID_INDEX_U16 = 0xFFFFu;

// 图元标志位枚举定义 (16-bit)
enum class PrimitiveFlags : uint16_t {
    None              = 0x0000,
    HasLinearColor    = 0x0001, // 纯色填充
    HasLinearGradient = 0x0002, // 线性渐变
    HasBorder         = 0x0004, // SDF 等宽描边
    HasShadow         = 0x0008, // 解析高斯软阴影
    IsGlyph           = 0x0010, // 动态图集字形
    IsIcon            = 0x0020, // 动态图集彩色图标
    IsBackdropFilter  = 0x0040, // 背景毛玻璃滤镜
    IsSolidOpaque     = 0x0080, // 完全不透明实心瓦片 (可用于前端遮挡剔除)
    StemDarkening     = 0x0100, // 小字号笔划加粗与光渗补偿
    IsPointerReveal   = 0x0200, // 指针跟随径向高光/边缘揭示
    HasDirectionalRim = 0x0400, // 方向性玻璃高光内描边 (Directional Fresnel Rim Highlight)
    OkLabGradient     = 0x0800, // OkLab 感知均匀色彩空间渐变插值
    HasAcrylicGrain   = 0x1000, // 零纹理亚克力物理微颗粒噪点
    HasInsetShadow    = 0x2000, // 解析高斯内阴影 (Analytic SDF Inset Shadow)
    IsSubpixelGlyph   = 0x4000, // ClearType 3x1 RGB LCD 次像素字形 (存储于 color_atlas RGBA8)
    IsLineSegment     = 0x8000  // 原生解析抗锯齿胶囊线段 (radii=端点x0,y0,x1,y1, border_width=半宽)
};

// 原生波形/面积带图元标识：复用 IsLineSegment | IsSubpixelGlyph 组合位 (0xC000)。
// 现有管线中一条解析线段不可能同时是次像素字形，该组合为保留语义，
// 无需挤占已满的 16 位 PrimitiveFlags，也不改变 80B UiPrimitive 的 GPU 二进制布局。
// 波形图元字段约定 (与 CPU 光栅化器及四套着色器严格一致)：
//   bounds  = 图元物理包围盒 (供 tile binning 与 clip)
//   radii   = (x0, dx, y_base, y_scale)  采样点 x 与高度→y 映射
//   effects = (stroke_half, fill_alpha, dash_period, dash_duty) 描边/填充/虚线
//   uv_min  = 波形 1D 高度数据在 StructuredBuffer 中的起始下标 (uint32)
//   uv_max  = 采样点数 (uint32)
//   color   = 描边颜色 (预乘线性光)，面积填充复用同色并乘以 fill_alpha
inline constexpr uint16_t kWaveformFlagBits =
    static_cast<uint16_t>(PrimitiveFlags::IsLineSegment) |
    static_cast<uint16_t>(PrimitiveFlags::IsSubpixelGlyph);

// ClipRect::flags 位掩码定义
inline constexpr uint32_t kClipFlagRevealBounds  = 0x0001u; // 标记该裁剪节点为 PointerReveal 控件外边界
inline constexpr uint32_t kClipFlagFeatherTop    = 0x0002u; // 顶部边缘渐隐羽化 (仅上下时 reserved 低 16 位 px*16；含左右时为 4x8bit px*2)
inline constexpr uint32_t kClipFlagFeatherBottom = 0x0004u; // 底部边缘渐隐羽化
inline constexpr uint32_t kClipFlagFeatherLeft   = 0x0008u; // 左侧边缘渐隐羽化 (4x8bit: bits 16..23, px*2)
inline constexpr uint32_t kClipFlagFeatherRight  = 0x0010u; // 右侧边缘渐隐羽化 (4x8bit: bits 24..31, px*2)
inline constexpr uint32_t kClipFlagFeatherMask   =
    kClipFlagFeatherTop | kClipFlagFeatherBottom | kClipFlagFeatherLeft | kClipFlagFeatherRight;

inline constexpr PrimitiveFlags operator|(PrimitiveFlags a, PrimitiveFlags b) noexcept {
    return static_cast<PrimitiveFlags>(static_cast<uint16_t>(a) | static_cast<uint16_t>(b));
}

inline constexpr PrimitiveFlags operator&(PrimitiveFlags a, PrimitiveFlags b) noexcept {
    return static_cast<PrimitiveFlags>(static_cast<uint16_t>(a) & static_cast<uint16_t>(b));
}

inline constexpr bool has_flag(PrimitiveFlags val, PrimitiveFlags flag) noexcept {
    return (val & flag) == flag;
}

// 瓦片状态标志位枚举 (16-bit)
enum class TileFlags : uint16_t {
    None         = 0x0000,
    IsDirty      = 0x0001, // 脏瓦片 (需重绘)
    IsSolidCover = 0x0002, // 被不透明图元完全遮挡 (可跳过底层)
    HasFilter    = 0x0004  // 包含毛玻璃非局域滤镜
};

inline constexpr TileFlags operator|(TileFlags a, TileFlags b) noexcept {
    return static_cast<TileFlags>(static_cast<uint16_t>(a) | static_cast<uint16_t>(b));
}

inline constexpr TileFlags operator&(TileFlags a, TileFlags b) noexcept {
    return static_cast<TileFlags>(static_cast<uint16_t>(a) & static_cast<uint16_t>(b));
}

inline constexpr bool has_flag(TileFlags val, TileFlags flag) noexcept {
    return (val & flag) == flag;
}

} // namespace kernetile::core
