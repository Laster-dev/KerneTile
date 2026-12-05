#include "../gallery_pages.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace ktui;

namespace gallery::pages {

namespace {

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        app.make_page_title(title, 22.0f),
        TextBlock(subtitle)
            .font_size(12.5f)
            .overflow(TextOverflow::Wrap)
            .is_text_selection_enabled(true)
            .bind(&RenderTextBlock::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

#if defined(_WIN32)
std::string wide_to_utf8(const wchar_t* wstr) {
    if (!wstr || !*wstr) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return {};
    std::string out(static_cast<size_t>(needed - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr, -1, out.data(), needed, nullptr, nullptr);
    return out;
}

struct SystemUserAvatar {
    std::string username;
    std::string source_hint;
    std::shared_ptr<ImageBuffer> image;
};

const SystemUserAvatar& load_windows_user_avatar() {
    static SystemUserAvatar cached = []() {
        SystemUserAvatar info;

        WCHAR uname[256] = {0};
        DWORD uname_len = 256;
        if (GetUserNameW(uname, &uname_len) && uname[0] != L'\0') {
            info.username = wide_to_utf8(uname);
        } else {
            info.username = "Windows User";
        }

        auto try_load_wpath = [&](const wchar_t* wpath, const char* hint) -> bool {
            if (!wpath || !*wpath) return false;
            DWORD attrs = GetFileAttributesW(wpath);
            if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) return false;
            std::string utf8 = wide_to_utf8(wpath);
            auto buf = ImageBuffer::load_file(utf8, 256);
            if (buf && buf->valid()) {
                info.image = std::move(buf);
                info.source_hint = hint;
                return true;
            }
            return false;
        };

        using ShGetUserPicFn = HRESULT(WINAPI*)(LPCWSTR, DWORD, LPWSTR, UINT);
        if (HMODULE shell32 = LoadLibraryW(L"shell32.dll")) {
            auto fn = reinterpret_cast<ShGetUserPicFn>(GetProcAddress(shell32, MAKEINTRESOURCEA(261)));
            if (fn) {
                WCHAR pic_path[MAX_PATH] = {0};
                if (SUCCEEDED(fn(nullptr, 0x80000000u, pic_path, MAX_PATH))) {
                    try_load_wpath(pic_path, "Windows 当前账户头像");
                }
            }
            FreeLibrary(shell32);
        }

        if (!info.image) {
            WCHAR prog_data[MAX_PATH] = {0};
            if (GetEnvironmentVariableW(L"ProgramData", prog_data, MAX_PATH) > 0) {
                const std::wstring base = std::wstring(prog_data) + L"\\Microsoft\\User Account Pictures\\";
                const wchar_t* candidates[] = {L"user-192.png", L"user.png", L"user-48.png", L"user.bmp"};
                for (const wchar_t* name : candidates) {
                    std::wstring full = base + name;
                    if (try_load_wpath(full.c_str(), "Windows 默认系统用户头像")) {
                        break;
                    }
                }
            }
        }
        return info;
    }();
    return cached;
}
#endif

} // namespace

// ==================== PersonPicture 用户头像 ====================
WidgetPtr build_person_picture_page(GalleryApp& app) {
    auto name_prop     = std::make_shared<Property<std::string>>("Jane Doe");
    auto presence_idx  = std::make_shared<Property<int>>(1);
    auto presence_prop = std::make_shared<Property<PersonPresence>>(PersonPresence::Available);
    auto diameter_prop = std::make_shared<Property<float>>(64.0f);
    auto live_status   = std::make_shared<Property<std::string>>(
        "输出：姓名 \"Jane Doe\" -> 自动首字母 \"JD\" | 状态 Available | 直径 64 px");

    auto refresh_live_status = [name_prop, presence_idx, diameter_prop, live_status]() {
        static constexpr const char* kPresNames[] = {"None", "Available", "Busy", "Away", "Offline"};
        const std::string ini = RenderPersonPicture::extract_initials(name_prop->get());
        const int d = static_cast<int>(std::lround(diameter_prop->get()));
        live_status->set("输出：姓名 \"" + name_prop->get() + "\" -> 自动首字母 \"" + ini +
                         "\" | 状态 " + kPresNames[std::clamp(presence_idx->get(), 0, 4)] +
                         " | 直径 " + std::to_string(d) + " px");
    };

#if defined(_WIN32)
    const auto& sys_user = load_windows_user_avatar();
    const std::string avatar_caption = sys_user.image
        ? ("输出：当前账户 \"" + sys_user.username + "\" (" + sys_user.source_hint + ")")
        : ("输出：当前账户 \"" + sys_user.username + "\" (未检测到系统头像文件，已自动回退为首字母头像)");
#endif

    return app.make_scroll_page(VStack {
        page_header(app, "用户头像 (PersonPicture)",
                    "WinUI 3 用户头像组件，支持本地/内存图片圆形等比裁剪、中英文姓名首字母自动提取、确定性 Fluent 配色与在线状态指示圆点。"),

        ControlExample {
            .title = "动态姓名首字母、尺寸与在线状态徽标 (Interactive)",
            .content = Box(
                PersonPicture("Jane Doe")
                    .diameter(64.0f)
                    .presence(PersonPresence::Available)
                    .bind(&RenderPersonPicture::set_display_name, name_prop)
                    .bind(&RenderPersonPicture::set_diameter, diameter_prop)
                    .bind(&RenderPersonPicture::set_presence, presence_prop)
            )
            .height(104.0f)
            .alignment(Alignment::center()),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, live_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                HStack {
                    TextBlock("显示姓名").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    Box(
                        TextBox()
                            .placeholder("输入中文或英文姓名...")
                            .on_change([name_prop, refresh_live_status](const std::string&) {
                                refresh_live_status();
                            })
                            .bind_two_way(name_prop)
                    ).width(190.0f),
                    TextBlock("头像直径").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    Slider(64.0f)
                        .range(32.0f, 96.0f)
                        .step(4.0f)
                        .width(130.0f)
                        .on_change([diameter_prop, refresh_live_status](float v) {
                            diameter_prop->set(v);
                            refresh_live_status();
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(10.0f),
                HStack {
                    TextBlock("在线状态").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    SegmentedControl {
                        SegmentedItem("无"),
                        SegmentedItem("在线"),
                        SegmentedItem("忙碌"),
                        SegmentedItem("离开"),
                        SegmentedItem("离线")
                    }
                    .on_change([presence_idx, presence_prop, refresh_live_status](int idx) {
                        static constexpr PersonPresence kMap[] = {
                            PersonPresence::None, PersonPresence::Available,
                            PersonPresence::Busy, PersonPresence::Away, PersonPresence::Offline
                        };
                        if (idx >= 0 && idx < 5) {
                            presence_idx->set(idx);
                            presence_prop->set(kMap[idx]);
                            refresh_live_status();
                        }
                    })
                    .bind_two_way(presence_idx)
                }
                .align_items(AlignItems::Center)
                .spacing(10.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(PersonPicture("Jane Doe")
    .diameter(64.0f)
    .presence(PersonPresence::Available)
    .bind(&RenderPersonPicture::set_display_name, name_prop)
    .bind(&RenderPersonPicture::set_diameter, diameter_prop)
    .bind(&RenderPersonPicture::set_presence, presence_prop))ktui"
        },

        ControlExample {
            .title = "多语言姓名首字母、自定义缩写与配色矩阵",
            .content = HStack {
                VStack {
                    PersonPicture("Jane Doe").diameter(64.0f).presence(PersonPresence::Available),
                    TextBlock("Jane Doe (64px)").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }.align_items(AlignItems::Center).spacing(6.0f),
                VStack {
                    PersonPicture("林思远").diameter(56.0f).presence(PersonPresence::Busy),
                    TextBlock("林思远 (56px)").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }.align_items(AlignItems::Center).spacing(6.0f),
                VStack {
                    PersonPicture("Alex Chen").diameter(48.0f).presence(PersonPresence::Away),
                    TextBlock("Alex Chen (48px)").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }.align_items(AlignItems::Center).spacing(6.0f),
                VStack {
                    PersonPicture("KerneTile").initials("KT").diameter(44.0f)
                        .background_color(Color{0.48f, 0.36f, 0.86f, 1.0f})
                        .presence(PersonPresence::Offline),
                    TextBlock("自定义 initials/配色").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }.align_items(AlignItems::Center).spacing(6.0f)
            }
            .align_items(AlignItems::Center)
            .spacing(22.0f),
            .source_code = R"ktui(HStack {
    PersonPicture("Jane Doe").diameter(64.0f).presence(PersonPresence::Available),
    PersonPicture("林思远").diameter(56.0f).presence(PersonPresence::Busy),
    PersonPicture("Alex Chen").diameter(48.0f).presence(PersonPresence::Away),
    PersonPicture("KerneTile").initials("KT").diameter(44.0f)
        .background_color(Color{0.48f, 0.36f, 0.86f, 1.0f})
        .presence(PersonPresence::Offline)
}
.align_items(AlignItems::Center)
.spacing(22.0f))ktui"
        }
#if defined(_WIN32)
        ,
        ControlExample {
            .title = "系统用户图像等比圆形裁剪 (Windows 账户头像)",
            .content = HStack {
                PersonPicture(sys_user.username).diameter(72.0f).presence(PersonPresence::Available).image(sys_user.image),
                PersonPicture(sys_user.username).diameter(56.0f).presence(PersonPresence::Busy).image(sys_user.image),
                PersonPicture(sys_user.username).diameter(44.0f).presence(PersonPresence::Away).image(sys_user.image),
                PersonPicture(sys_user.username).diameter(32.0f).presence(PersonPresence::None).image(sys_user.image)
            }
            .align_items(AlignItems::Center)
            .spacing(20.0f),
            .output = TextBlock(avatar_caption)
                .font_size(12.5f)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"ktui(HStack {
    PersonPicture(sys_user.username).diameter(72.0f).presence(PersonPresence::Available).image(sys_user.image),
    PersonPicture(sys_user.username).diameter(56.0f).presence(PersonPresence::Busy).image(sys_user.image),
    PersonPicture(sys_user.username).diameter(44.0f).presence(PersonPresence::Away).image(sys_user.image),
    PersonPicture(sys_user.username).diameter(32.0f).presence(PersonPresence::None).image(sys_user.image)
}
.align_items(AlignItems::Center)
.spacing(20.0f))ktui"
        }
#endif
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
