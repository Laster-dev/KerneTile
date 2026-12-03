#pragma once

#include <ktui/pal/platform_backend.hpp>
#include <memory>

namespace ktui {

std::unique_ptr<IPlatformBackend> create_linux_platform_backend();

} // namespace ktui
