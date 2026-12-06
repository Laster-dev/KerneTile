#pragma once

#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/image_buffer.hpp>
#include <ktui/widgets/widget.hpp>
#include <cstdint>
#include <memory>

namespace ktui {

// 图像缩放填充模式 (与 WinUI 3 / XAML Stretch 语义一致)
enum class ImageStretch : uint8_t {
    None = 0,          // 按原始像素尺寸居中显示，不缩放
    Fill,              // 拉伸填满容器，不保持宽高比
    Uniform,           // 等比缩放完整显示在容器内 (Contain)
    UniformToFill      // 等比缩放填满容器，超出部分通过 UV 裁剪 (Cover)
};

// Image 数据层契约
struct ImageData {
    std::shared_ptr<ImageBuffer> source{};
    bool auto_play{true};
    float width{0.0f};
    float height{0.0f};
    ImageStretch stretch{ImageStretch::Uniform};
    float corner_radius{0.0f};
    Color tint{1.0f, 1.0f, 1.0f, 1.0f};
    float opacity{1.0f};
    Color border_color{0.0f, 0.0f, 0.0f, 0.0f};
    float border_width{0.0f};
    size_t frame_index{0};
};

} // namespace ktui
