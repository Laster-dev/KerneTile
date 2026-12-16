#pragma once

#include "kernetile/text/text_types.hpp"
#include <cstdint>
#include <span>
#include <string_view>
#include <memory>

namespace kernetile::text {

class ITextEngine {
public:
    virtual ~ITextEngine() = default;

    // 复杂文本排版与塑形 (Shaping)
    [[nodiscard]] virtual TextLayoutResult shape_text(
        std::string_view utf8_text, 
        float font_size, 
        std::string_view font_family = "",
        uint16_t font_weight = 400,
        bool italic = false,
        bool tabular_nums = false) = 0;

    // 单字形矢量轮廓光栅化 (Rasterize)
    [[nodiscard]] virtual FontRasterResult rasterize_glyph(
        uint32_t glyph_id, 
        float font_size,
        bool enable_stem_darkening = true) = 0;

    // 带水平亚像素相位偏移 [0, 1) 的单字形光栅化 (消除暴力整像素取整导致的字距不均)
    [[nodiscard]] virtual FontRasterResult rasterize_glyph_subpixel(
        uint32_t glyph_id,
        float font_size,
        float subpixel_x,
        bool enable_stem_darkening = true)
    {
        (void)subpixel_x;
        return rasterize_glyph(glyph_id, font_size, enable_stem_darkening);
    }

    // ClearType 3x1 RGB/BGR LCD 次像素字形光栅化 (遵循系统 ClearType 开关与子像素几何排列)
    [[nodiscard]] virtual bool supports_cleartype() const noexcept { return false; }

    [[nodiscard]] virtual FontRasterResult rasterize_glyph_cleartype(
        uint32_t glyph_id,
        float font_size,
        float subpixel_x = 0.0f,
        bool enable_stem_darkening = true)
    {
        return (subpixel_x != 0.0f)
            ? rasterize_glyph_subpixel(glyph_id, font_size, subpixel_x, enable_stem_darkening)
            : rasterize_glyph(glyph_id, font_size, enable_stem_darkening);
    }

    // 获取特定字号的基线与行度规参数
    [[nodiscard]] virtual FontMetrics get_metrics(
        float font_size, 
        std::string_view font_family = "",
        uint16_t font_weight = 400,
        bool italic = false) = 0;

    // 从内存字节注册自定义 .ttf/.otf 字体 (支持 family_alias 别名或字体内置族名)
    virtual bool register_font_memory(
        std::string_view family_alias,
        std::span<const uint8_t> font_bytes)
    {
        (void)family_alias;
        (void)font_bytes;
        return false;
    }
};

#if defined(_WIN32)
// 工厂函数: 创建 Windows DirectWrite 原生硬件文本引擎 (0 MB 额外依赖)
[[nodiscard]] std::unique_ptr<ITextEngine> create_directwrite_engine();
#endif

// 自动工厂: 根据当前操作系统与驱动环境选择最优引擎
[[nodiscard]] std::unique_ptr<ITextEngine> create_text_engine();

ITextEngine& shared_text_engine();
void prewarm_text_engine_async();
bool register_font_memory(std::string_view family_alias, std::span<const uint8_t> font_bytes);

// 全局默认字体族：当文本未显式指定 font_family 时生效；传空字符串恢复系统默认字体。
void set_default_font_family(std::string_view family);
[[nodiscard]] std::string default_font_family();
[[nodiscard]] std::string_view resolve_font_family(std::string_view family);

// 全局字体缩放与常规字重覆盖（修改后自动失效文本排版缓存）。
void set_global_font_scale(float scale);
[[nodiscard]] float global_font_scale();
void set_global_font_weight(uint16_t weight);
[[nodiscard]] uint16_t global_font_weight();
[[nodiscard]] float adjust_font_size(float size) noexcept;
[[nodiscard]] uint16_t adjust_font_weight(uint16_t weight) noexcept;

std::shared_ptr<const TextLayoutResult> layout_text(std::string_view text, float size,
                                                    uint16_t font_weight = 400, bool italic = false,
                                                    std::string_view font_family = "",
                                                    bool tabular_nums = false);
std::vector<size_t> grapheme_boundaries(std::string_view text);

} // namespace kernetile::text
