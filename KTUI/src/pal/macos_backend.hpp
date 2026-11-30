#pragma once

#if defined(__APPLE__)

#include <ktui/pal/platform_backend.hpp>
#include <ktui/pal/file_dialog.hpp>
#include <ktui/pal/clipboard.hpp>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

std::unique_ptr<IPlatformBackend> create_apple_platform_backend();

// Native macOS AppKit / NSPasteboard / NSWorkspace helpers used by cross-platform PAL modules
FileDialogResult macos_show_file_dialog(const FileDialogOptions& options);

bool macos_clipboard_has_image();
ClipboardImage macos_clipboard_get_image();
bool macos_clipboard_set_image(const ClipboardImage& image);

bool macos_clipboard_has_files();
std::vector<std::string> macos_clipboard_get_files();
bool macos_clipboard_set_files(const std::vector<std::string>& paths);

std::string macos_get_desktop_wallpaper_path();

} // namespace ktui

#endif // defined(__APPLE__)
