#include "gallery_app.hpp"
#include <windows.h>

namespace gallery {
namespace {
constexpr wchar_t kSettingsKey[] = L"Software\\KerneTile\\KTUI Gallery";
constexpr wchar_t kAcceleration[] = L"HardwareAcceleration";
}

bool load_hardware_acceleration() {
    DWORD value = 1;
    DWORD size = sizeof(value);
    const auto status = RegGetValueW(HKEY_CURRENT_USER, kSettingsKey, kAcceleration,
                                     RRF_RT_REG_DWORD, nullptr, &value, &size);
    return status != ERROR_SUCCESS || value != 0;
}

bool save_hardware_acceleration(bool enabled) {
    const DWORD value = enabled ? 1 : 0;
    return RegSetKeyValueW(HKEY_CURRENT_USER, kSettingsKey, kAcceleration,
                           REG_DWORD, &value, sizeof(value)) == ERROR_SUCCESS;
}
} // namespace gallery
