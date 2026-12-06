#pragma once

#include "../text/text_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace ktui {

// TextBlock 水平对齐方式 (对齐 WinUI 3 TextAlignment)
enum class TextAlignment : uint8_t {
    Left = 0, ///< 左对齐
    Center, ///< 居中对齐
    Right ///< 右对齐
};

// TextBlock 排版后的视觉行快照 (供逻辑层命中测试与样式层绘制共享)
struct TextBlockVisualLine {
    size_t start{0};
    size_t end{0};
    std::string text;
    float width{0.0f};
    bool elided{false};
};

// TextBlock 数据层契约 (TextBlock Data Layer)
struct TextBlockData {
    std::string text;
    float font_size{13.5f};
    Color color{0.0f, 0.0f, 0.0f, -1.0f};
    Color selection_highlight_color{0.0f, 0.0f, 0.0f, -1.0f};
    TextRole role{TextRole::Primary};
    FontWeight font_weight{FontWeight::Regular};
    bool bold{false};
    bool italic{false};
    bool underline{false};
    bool strikethrough{false};
    std::string font_family;
    bool tabular_nums{false};
    TextOverflow overflow{TextOverflow::Wrap};
    uint32_t max_lines{0};
    float line_height{0.0f};
    TextAlignment text_alignment{TextAlignment::Left};
    EdgeInsets padding{EdgeInsets::zero()};
    bool selection_enabled{false};

    [[nodiscard]] FontWeight effective_weight() const noexcept {
        return bold ? FontWeight::Bold : font_weight;
    }
};

// TextBlock 选区只读快照
struct TextBlockSelectionState {
    bool has_selection{false};
    size_t sel_start{0};
    size_t sel_end{0};
};

} // namespace ktui
