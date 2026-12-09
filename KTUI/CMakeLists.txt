# KTUI 子工程构建配置

# 按需可选编译的桌面集成与媒体模块
option(KTUI_ENABLE_SYSTEM_TRAY "Enable optional native OS system tray icon module" OFF)
option(KTUI_ENABLE_RICH_CLIPBOARD "Enable optional native clipboard image/file format module" OFF)
option(KTUI_ENABLE_INSPECTOR "Enable Debug-only F12 DevTools UI Inspector overlay (strictly stripped in Release)" ON)
option(KTUI_ENABLE_SVG "Enable built-in NanoSVG vector icon rasterizer" ON)
option(KTUI_ENABLE_IMAGE_DECODER "Enable built-in stb_image PNG/JPEG/BMP/GIF decoder" ON)
option(KTUI_ENABLE_FILE_DIALOG "Enable native OS file open/save dialog module" ON)
option(KTUI_ENABLE_MICA_WALLPAPER "Enable homemade Mica desktop wallpaper sampler" ON)
option(KTUI_ENABLE_DX_OVERLAY_HOST "Enable optional Windows DirectX external overlay host (for KerneTile-OverlayExt)" OFF)

set(KTUI_PAL_SOURCES
    src/pal/headless_backend.cpp
    src/pal/platform_backend.cpp
    src/app/application.cpp
    src/app/window.cpp
    src/app/router.cpp
    src/app/devtools_window.cpp
)

file(GLOB_RECURSE KTUI_WIDGET_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/widgets/*.cpp"
)
list(SORT KTUI_WIDGET_SOURCES)
list(APPEND KTUI_PAL_SOURCES ${KTUI_WIDGET_SOURCES})

if (KTUI_ENABLE_FILE_DIALOG)
    list(APPEND KTUI_PAL_SOURCES src/pal/file_dialog.cpp)
endif()
if (KTUI_ENABLE_MICA_WALLPAPER)
    list(APPEND KTUI_PAL_SOURCES src/pal/mica_wallpaper.cpp)
endif()
if (KTUI_ENABLE_SVG)
    list(APPEND KTUI_PAL_SOURCES src/presentation/svg_engine.cpp)
endif()
if (KTUI_ENABLE_IMAGE_DECODER)
    list(APPEND KTUI_PAL_SOURCES src/presentation/image_decoder.cpp)
endif()
if (KTUI_ENABLE_SYSTEM_TRAY)
    list(APPEND KTUI_PAL_SOURCES src/pal/system_tray.cpp)
endif()
if (KTUI_ENABLE_RICH_CLIPBOARD)
    list(APPEND KTUI_PAL_SOURCES src/pal/rich_clipboard.cpp)
endif()

if (WIN32)
    list(APPEND KTUI_PAL_SOURCES src/pal/win32_backend.cpp src/pal/win32_uia.cpp)
    if (KTUI_ENABLE_DX_OVERLAY_HOST)
        list(APPEND KTUI_PAL_SOURCES src/app/dx_overlay_host.cpp src/app/d3d12_overlay_host.cpp)
    endif()
elseif (ANDROID)
    list(APPEND KTUI_PAL_SOURCES src/pal/android_backend.cpp)
elseif (EMSCRIPTEN)
    list(APPEND KTUI_PAL_SOURCES src/pal/web_backend.cpp)
elseif (APPLE)
    list(APPEND KTUI_PAL_SOURCES src/pal/macos_backend.mm)
    set_source_files_properties(src/pal/macos_backend.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
else()
    list(APPEND KTUI_PAL_SOURCES src/pal/linux_backend.cpp)
endif()

add_library(ktui_pal STATIC ${KTUI_PAL_SOURCES})
add_library(KTUI::core ALIAS ktui_pal)
target_include_directories(ktui_pal PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_include_directories(ktui_pal PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/nanosvg
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb
)
target_compile_features(ktui_pal PUBLIC cxx_std_20)
target_link_libraries(ktui_pal PUBLIC kernetile_core kernetile_engine)
if (KTUI_ENABLE_PCH AND CMAKE_VERSION VERSION_GREATER_EQUAL "3.16" AND NOT KERNETILE_ZIG_CXX AND NOT CMAKE_OSX_ARCHITECTURES MATCHES ";")
    target_precompile_headers(ktui_pal PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:<algorithm>>
        $<$<COMPILE_LANGUAGE:CXX>:<array>>
        $<$<COMPILE_LANGUAGE:CXX>:<chrono>>
        $<$<COMPILE_LANGUAGE:CXX>:<cmath>>
        $<$<COMPILE_LANGUAGE:CXX>:<cstdint>>
        $<$<COMPILE_LANGUAGE:CXX>:<functional>>
        $<$<COMPILE_LANGUAGE:CXX>:<memory>>
        $<$<COMPILE_LANGUAGE:CXX>:<optional>>
        $<$<COMPILE_LANGUAGE:CXX>:<string>>
        $<$<COMPILE_LANGUAGE:CXX>:<string_view>>
        $<$<COMPILE_LANGUAGE:CXX>:<unordered_map>>
        $<$<COMPILE_LANGUAGE:CXX>:<utility>>
        $<$<COMPILE_LANGUAGE:CXX>:<vector>>
        $<$<COMPILE_LANGUAGE:CXX>:<ktui/pal/platform_types.hpp>>
        $<$<COMPILE_LANGUAGE:CXX>:<ktui/theme/theme.hpp>>
        $<$<COMPILE_LANGUAGE:CXX>:<ktui/presentation/paint_context.hpp>>
        $<$<COMPILE_LANGUAGE:CXX>:<ktui/tree/render_box.hpp>>
    )
    foreach(_kt_no_pch_src
        src/presentation/svg_engine.cpp
        src/presentation/image_decoder.cpp
        src/pal/macos_backend.mm
    )
        if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_kt_no_pch_src}")
            set_source_files_properties(${_kt_no_pch_src} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
        endif()
    endforeach()
endif()
if (KTUI_ENABLE_SYSTEM_TRAY)
    target_compile_definitions(ktui_pal PUBLIC KTUI_ENABLE_SYSTEM_TRAY=1)
endif()
if (KTUI_ENABLE_RICH_CLIPBOARD)
    target_compile_definitions(ktui_pal PUBLIC KTUI_ENABLE_RICH_CLIPBOARD=1)
endif()
if (KTUI_ENABLE_INSPECTOR)
    # 严格限制仅 Debug 配置生效，Release 模式 (NDEBUG) 下彻底零代码、零体积编入
    target_compile_definitions(ktui_pal PUBLIC $<$<CONFIG:Debug>:KTUI_ENABLE_INSPECTOR=1>)
endif()
if (WIN32)
    target_link_libraries(ktui_pal PUBLIC user32.lib gdi32.lib imm32.lib ole32.lib oleaut32.lib shell32.lib)
elseif (EMSCRIPTEN)
    # Emscripten HTML5 / Canvas 2D 库由编译器内置提供
elseif (ANDROID)
    target_link_libraries(ktui_pal PUBLIC android log)
elseif (APPLE)
    target_compile_definitions(ktui_pal PUBLIC KTUI_HAS_APPLE_BACKEND=1)
    target_link_libraries(ktui_pal PUBLIC
        "-framework Cocoa"
        "-framework QuartzCore"
        "-framework CoreText"
        "-framework CoreGraphics"
        "-framework CoreFoundation"
        "-weak_framework UniformTypeIdentifiers"
    )
else()
    find_package(X11)
    if (X11_FOUND)
        if (X11_INCLUDE_DIR AND NOT X11_INCLUDE_DIR STREQUAL "/usr/include")
            target_include_directories(ktui_pal SYSTEM PRIVATE ${X11_INCLUDE_DIR})
        endif()
        target_compile_definitions(ktui_pal PRIVATE KTUI_HAS_X11=1)
        target_link_libraries(ktui_pal PUBLIC ${X11_LIBRARIES} xcb Xau Xdmcp pthread)
        if (X11_Xi_FOUND)
            target_compile_definitions(ktui_pal PRIVATE KTUI_HAS_XI2=1)
            target_link_libraries(ktui_pal PUBLIC ${X11_Xi_LIB})
        endif()
    else()
        target_link_libraries(ktui_pal PUBLIC pthread)
    endif()

    # 可选原生 Wayland 后端（存在 wayland-client / wayland-protocols / xkbcommon / wayland-scanner 时自动启用，运行时无 WAYLAND_DISPLAY 自动回退 X11）
    find_package(PkgConfig QUIET)
    if (PkgConfig_FOUND)
        pkg_check_modules(WAYLAND_CLIENT QUIET wayland-client)
        pkg_check_modules(WAYLAND_PROTOCOLS QUIET wayland-protocols)
        pkg_check_modules(XKBCOMMON QUIET xkbcommon)
        find_program(WAYLAND_SCANNER wayland-scanner)
        if (WAYLAND_CLIENT_FOUND AND WAYLAND_PROTOCOLS_FOUND AND XKBCOMMON_FOUND AND WAYLAND_SCANNER)
            execute_process(
                COMMAND ${PKG_CONFIG_EXECUTABLE} --variable=pkgdatadir wayland-protocols
                OUTPUT_VARIABLE WAYLAND_PROTOCOLS_DIR
                OUTPUT_STRIP_TRAILING_WHITESPACE
            )
            set(KT_XDG_SHELL_XML "${WAYLAND_PROTOCOLS_DIR}/stable/xdg-shell/xdg-shell.xml")
            if (EXISTS "${KT_XDG_SHELL_XML}")
                if (NOT CMAKE_C_COMPILER AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
                    find_program(KT_CLANG_C clang)
                    if (KT_CLANG_C)
                        set(CMAKE_C_COMPILER "${KT_CLANG_C}" CACHE FILEPATH "" FORCE)
                    endif()
                endif()
                enable_language(C)
                set(KT_WL_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/wayland")
                file(MAKE_DIRECTORY "${KT_WL_GEN_DIR}")
                set(KT_XDG_H "${KT_WL_GEN_DIR}/xdg-shell-client-protocol.h")
                set(KT_XDG_C "${KT_WL_GEN_DIR}/xdg-shell-client-protocol.c")
                add_custom_command(
                    OUTPUT "${KT_XDG_H}" "${KT_XDG_C}"
                    COMMAND ${WAYLAND_SCANNER} client-header "${KT_XDG_SHELL_XML}" "${KT_XDG_H}"
                    COMMAND ${WAYLAND_SCANNER} private-code  "${KT_XDG_SHELL_XML}" "${KT_XDG_C}"
                    DEPENDS "${KT_XDG_SHELL_XML}"
                    COMMENT "Generating Wayland xdg-shell client protocol"
                )
                target_sources(ktui_pal PRIVATE src/pal/wayland_backend.cpp "${KT_XDG_C}" "${KT_XDG_H}")
                target_include_directories(ktui_pal PRIVATE "${KT_WL_GEN_DIR}" ${WAYLAND_CLIENT_INCLUDE_DIRS} ${XKBCOMMON_INCLUDE_DIRS})
                target_compile_definitions(ktui_pal PRIVATE KTUI_HAS_WAYLAND=1)
                target_link_libraries(ktui_pal PUBLIC ${WAYLAND_CLIENT_LIBRARIES} ${XKBCOMMON_LIBRARIES})

                set(KT_FRAC_XML "${WAYLAND_PROTOCOLS_DIR}/staging/fractional-scale/fractional-scale-v1.xml")
                if (EXISTS "${KT_FRAC_XML}")
                    set(KT_FRAC_H "${KT_WL_GEN_DIR}/fractional-scale-v1-client-protocol.h")
                    set(KT_FRAC_C "${KT_WL_GEN_DIR}/fractional-scale-v1-client-protocol.c")
                    add_custom_command(
                        OUTPUT "${KT_FRAC_H}" "${KT_FRAC_C}"
                        COMMAND ${WAYLAND_SCANNER} client-header "${KT_FRAC_XML}" "${KT_FRAC_H}"
                        COMMAND ${WAYLAND_SCANNER} private-code  "${KT_FRAC_XML}" "${KT_FRAC_C}"
                        DEPENDS "${KT_FRAC_XML}"
                        COMMENT "Generating Wayland fractional-scale-v1 client protocol"
                    )
                    target_sources(ktui_pal PRIVATE "${KT_FRAC_C}" "${KT_FRAC_H}")
                    target_compile_definitions(ktui_pal PRIVATE KTUI_HAS_WAYLAND_FRACTIONAL_SCALE=1)
                endif()

                set(KT_TI_XML "${WAYLAND_PROTOCOLS_DIR}/unstable/text-input/text-input-unstable-v3.xml")
                if (EXISTS "${KT_TI_XML}")
                    set(KT_TI_H "${KT_WL_GEN_DIR}/text-input-unstable-v3-client-protocol.h")
                    set(KT_TI_C "${KT_WL_GEN_DIR}/text-input-unstable-v3-client-protocol.c")
                    add_custom_command(
                        OUTPUT "${KT_TI_H}" "${KT_TI_C}"
                        COMMAND ${WAYLAND_SCANNER} client-header "${KT_TI_XML}" "${KT_TI_H}"
                        COMMAND ${WAYLAND_SCANNER} private-code  "${KT_TI_XML}" "${KT_TI_C}"
                        DEPENDS "${KT_TI_XML}"
                        COMMENT "Generating Wayland text-input-unstable-v3 client protocol"
                    )
                    target_sources(ktui_pal PRIVATE "${KT_TI_C}" "${KT_TI_H}")
                    target_compile_definitions(ktui_pal PRIVATE KTUI_HAS_WAYLAND_TEXT_INPUT=1)
                endif()
                message(STATUS "KTUI: Native Wayland backend enabled (with automatic X11 fallback)")
            endif()
        endif()
    endif()
endif()
