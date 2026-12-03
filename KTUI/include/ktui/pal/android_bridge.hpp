#pragma once

#if defined(__ANDROID__)

#include <android/native_window.h>
#include <jni.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ktui::android {

void set_jni_bridge(JNIEnv* env, jclass bridge_class);
void on_surface_changed(ANativeWindow* window, int phys_w, int phys_h, float density);
void on_surface_destroyed();
void on_touch(int action, float phys_x, float phys_y);
void on_touch_pointer(int action, uint32_t pointer_id, float phys_x, float phys_y,
                      float pressure = 1.0f, float touch_major = 0.0f);
void on_key(int action, int android_key_code, bool shift, bool ctrl, bool alt,
            int scancode = 0, int repeat_count = 0);
void on_ime_composition(const std::string& text, size_t cursor_byte);
void on_ime_commit(const std::string& text);
void on_ime_action(uint8_t action);
void on_ime_editing_value(const std::string& text, size_t sel_base, size_t sel_extent);
void on_view_insets_changed(float left, float top, float right, float bottom);
void on_system_back(int phase, float progress = 0.0f, int edge = 0);
void on_file_dialog_result(std::vector<std::string> paths);

} // namespace ktui::android

#endif // defined(__ANDROID__)
