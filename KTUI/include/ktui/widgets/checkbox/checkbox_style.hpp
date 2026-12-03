#pragma once

#include "checkbox_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <optional>
#include <algorithm>

namespace ktui {

// 复选框解析后的视觉样式快照 (Resolved Visual Tokens)
struct ResolvedCheckboxStyle {
    Color box_background{Color::transparent()};
    Color box_border{Color{1.0f, 1.0f, 1.0f, 0.45f}};
    Color check_mark{Color::white()};
    Color text{Color{0.95f, 0.95f, 0.98f, 1.0f}};
    Color focus_ring{Color{0.0f, 0.525f, 0.941f, 1.0f}};

    float box_size{18.0f};
    float corner_radius{3.0f};
    float border_width{1.2f};      // CUI 规范 1.2f
    float stroke_width{1.9f};      // 对勾笔触厚度 1.9f (完全对齐 CUI)
    float font_size{13.0f};
    float gap{8.0f};
    EdgeInsets padding{EdgeInsets(2.0f, 4.0f)};
};

// 复选框样式解析器 (Style Layer)
// 参照 D:\CUI\CUI.Core\ui 规范将主题、数据与交互状态解析为最终色值
class CheckboxStyleResolver {
public:
    static ResolvedCheckboxStyle resolve(const CheckboxData& data,
                                         const CheckboxInteractiveState& state,
                                         const Theme& theme,
                                         std::optional<Color> custom_bg_normal = std::nullopt,
                                         std::optional<Color> custom_bg_checked = std::nullopt,
                                         std::optional<Color> custom_border = std::nullopt,
                                         std::optional<Color> custom_check_mark = std::nullopt,
                                         std::optional<Color> custom_text = std::nullopt,
                                         std::optional<float> custom_box_size = std::nullopt,
                                         std::optional<float> custom_radius = std::nullopt,
                                         std::optional<float> custom_font_size = std::nullopt);
};

} // namespace ktui
