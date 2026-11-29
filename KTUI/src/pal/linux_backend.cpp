#include <ktui/pal/platform_backend.hpp>
#include "linux_backend.hpp"
#if defined(KTUI_HAS_WAYLAND)
#include "wayland_backend.hpp"
#endif
#include <cstdlib>

namespace ktui {

std::unique_ptr<IPlatformBackend> create_linux_platform_backend() {
#if defined(KTUI_HAS_WAYLAND)
    const char* force_x11 = std::getenv("KTUI_FORCE_X11");
    const char* wl_display = std::getenv("WAYLAND_DISPLAY");
    if ((!force_x11 || force_x11[0] == '\0' || force_x11[0] == '0') &&
        wl_display && wl_display[0] != '\0') {
        if (auto wl = create_wayland_platform_backend()) {
            return wl;
        }
    }
#endif
    return std::make_unique<LinuxBackend>();
}

} // namespace ktui
