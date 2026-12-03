#pragma once

#include <kernetile/text/font_engine.hpp>
#include <cstdint>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ktui {

// 通用字体类别
enum class FontFamilyCategory {
    System,      // 系统默认 UI 字体 (Windows: Segoe UI, macOS: SF Pro, Linux: Noto Sans)
    SansSerif,   // 无衬线体
    Serif,       // 衬线体
    Monospace    // 等宽代码字体 (Consolas, Menlo, Noto Sans Mono)
};

// 字体粗细
enum class FontWeight : uint16_t {
    Thin = 100,
    Light = 300,
    Regular = 400,
    Medium = 500,
    SemiBold = 600,
    Bold = 700,
    ExtraBold = 800,
    Black = 900
};

// 跨平台字体回退解析器接口
class IFontResolver {
public:
    virtual ~IFontResolver() = default;

    // 解析通用字体类别到当前操作系统的最佳可用字体名
    virtual std::string resolve_font(FontFamilyCategory category, FontWeight weight = FontWeight::Regular) = 0;

    // 根据字体名进行回退匹配，若不存在返回默认或 "builtin"
    virtual std::string resolve_font_by_name(const std::string& family_name) = 0;
};

// 自定义内存 / 文件字体注册门面 (支持 .ttf / .otf，直通 KerneTile-Core 跨平台引擎)
class FontRegistry {
public:
    static bool register_memory(std::string_view family_alias, std::span<const uint8_t> font_bytes) {
        return kernetile::text::register_font_memory(family_alias, font_bytes);
    }

    static bool register_file(std::string_view family_alias, const std::string& file_path) {
        std::ifstream ifs(file_path, std::ios::binary | std::ios::ate);
        if (!ifs) return false;
        const std::streamsize sz = ifs.tellg();
        if (sz <= 0 || sz > 64 * 1024 * 1024) return false;
        std::vector<uint8_t> bytes(static_cast<size_t>(sz));
        ifs.seekg(0, std::ios::beg);
        if (!ifs.read(reinterpret_cast<char*>(bytes.data()), sz)) return false;
        return register_memory(family_alias, bytes);
    }
};

} // namespace ktui
