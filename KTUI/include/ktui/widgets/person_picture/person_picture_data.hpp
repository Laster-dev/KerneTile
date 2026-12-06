#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/widgets/image/image_data.hpp>
#include <cstdint>
#include <memory>
#include <string>

namespace ktui {

enum class PersonPresence : uint8_t {
    None = 0,
    Available = 1,
    Busy = 2,
    Away = 3,
    Offline = 4
};

// PersonPicture 数据层契约
struct PersonPictureData {
    std::string display_name;
    std::string initials{"?"};
    float diameter{48.0f};
    PersonPresence presence{PersonPresence::None};
    Color custom_bg{Color::transparent()};
    std::shared_ptr<ImageBuffer> image;
};

} // namespace ktui
