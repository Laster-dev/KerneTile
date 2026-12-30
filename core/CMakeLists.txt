cmake_minimum_required(VERSION 3.20)
project(KerneTileCore VERSION 2.1.2 LANGUAGES CXX)

# 仅作为顶层工程构建时生效的全局编译/链接策略，作为子工程 (FetchContent) 引入时由父工程控制
if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

    if (APPLE)
        if (NOT CMAKE_OSX_DEPLOYMENT_TARGET)
            set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment target")
        endif()
        enable_language(OBJCXX)
        set(CMAKE_OBJCXX_STANDARD 20)
        set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
        set(CMAKE_OBJCXX_EXTENSIONS OFF)
    endif()
    if (DEFINED ENV{CCACHE_ENABLE})
        find_program(KT_CCACHE ccache)
        if (KT_CCACHE)
            set(CMAKE_CXX_COMPILER_LAUNCHER "${KT_CCACHE}")
            if (APPLE)
                set(CMAKE_OBJCXX_COMPILER_LAUNCHER "${KT_CCACHE}")
            endif()
        endif()
    endif()

    if (MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
        string(REPLACE "/GR" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
        add_compile_definitions(_CRT_SECURE_NO_WARNINGS _HAS_EXCEPTIONS=0 _HAS_STATIC_RTTI=0)
        if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
            add_compile_options(/W3 /utf-8 /EHs-c- /GR- -Wno-missing-field-initializers)
        else()
            add_compile_options(/W4 /permissive- /utf-8 /EHs-c- /GR- /MP)
        endif()
    else()
        add_compile_options(-Wall -Wextra -Wpedantic -Wno-missing-field-initializers -fno-exceptions -fno-rtti)
    endif()
endif()

option(KERNETILE_GPU_COMPUTE "Enable GPU tile composition for the window renderer" ON)
option(KERNETILE_WINDOWS_PURE_GDI "Build Windows pure CPU + GDI backend without DirectX/DXGI (minimal RAM & binary size)" OFF)
option(KERNETILE_WINDOWS_D3D11 "Use Windows native D3D11 Compute backend as the default GPU backend (faster cold start, lower RAM, Win7+ support; set OFF for D3D12)" ON)
option(KERNETILE_STATIC "Enable full static linking (including libc)" OFF)
if (WIN32 AND KERNETILE_WINDOWS_PURE_GDI)
    set(KERNETILE_GPU_COMPUTE OFF CACHE BOOL "Disabled automatically by KERNETILE_WINDOWS_PURE_GDI" FORCE)
    set(KERNETILE_WINDOWS_D3D11 OFF CACHE BOOL "Disabled automatically by KERNETILE_WINDOWS_PURE_GDI" FORCE)
endif()

# 核心接口库
include(GNUInstallDirs)
add_library(kernetile_core INTERFACE)
add_library(KerneTile::core ALIAS kernetile_core)
target_include_directories(kernetile_core INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)
target_compile_features(kernetile_core INTERFACE cxx_std_20)
if (MSVC)
    # Public headers contain UTF-8 literals, including when used via FetchContent.
    target_compile_options(kernetile_core INTERFACE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
endif()

# 瓦片划分与脏块管理库 (Tile)
add_library(kernetile_tile STATIC
    src/tile/tile_binner.cpp
    src/tile/dirty_tracker.cpp
)
target_link_libraries(kernetile_tile PUBLIC kernetile_core)

# 硬件抽象层库 (HAL)
set(HAL_SOURCES src/hal/null/null_device.cpp)
if (WIN32 AND NOT KERNETILE_WINDOWS_PURE_GDI AND NOT KERNETILE_WINDOWS_D3D11)
    list(APPEND HAL_SOURCES src/hal/d3d12/d3d12_device.cpp)
endif()

add_library(kernetile_hal STATIC ${HAL_SOURCES})
if (WIN32 AND NOT KERNETILE_WINDOWS_PURE_GDI AND NOT KERNETILE_WINDOWS_D3D11)
    target_include_directories(kernetile_hal PRIVATE src/hal/d3d12)
elseif (WIN32 AND KERNETILE_WINDOWS_PURE_GDI)
    target_compile_definitions(kernetile_hal PUBLIC KERNETILE_PURE_GDI=1)
elseif (WIN32 AND KERNETILE_WINDOWS_D3D11)
    target_compile_definitions(kernetile_hal PUBLIC KERNETILE_D3D11=1)
elseif (EMSCRIPTEN)
elseif (ANDROID)
    target_link_libraries(kernetile_hal PUBLIC android log)
elseif (APPLE)
else()
    target_link_libraries(kernetile_hal PUBLIC pthread)
endif()
target_link_libraries(kernetile_hal PUBLIC kernetile_core)

# 文本排版与光栅化引擎库 (Text)
set(TEXT_SOURCES src/text/shared_text_engine.cpp)
if (WIN32)
    list(APPEND TEXT_SOURCES src/text/dwrite_text_engine.cpp)
elseif (EMSCRIPTEN)
    list(APPEND TEXT_SOURCES src/text/web_text_engine.cpp)
elseif (ANDROID)
    list(APPEND TEXT_SOURCES src/text/android_text_engine.cpp)
elseif (APPLE)
    list(APPEND TEXT_SOURCES src/text/coretext_text_engine.cpp)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(KT_PANGO REQUIRED IMPORTED_TARGET pangocairo)
    list(APPEND TEXT_SOURCES src/text/pango_text_engine.cpp)
endif()
add_library(kernetile_text STATIC ${TEXT_SOURCES})
target_link_libraries(kernetile_text PUBLIC kernetile_core)
if (WIN32)
    target_link_libraries(kernetile_text PRIVATE gdi32.lib user32.lib)
elseif (APPLE)
    target_link_libraries(kernetile_text PRIVATE
        "-framework CoreText"
        "-framework CoreGraphics"
        "-framework CoreFoundation"
    )
elseif (TARGET PkgConfig::KT_PANGO)
    target_link_libraries(kernetile_text PRIVATE PkgConfig::KT_PANGO ${CMAKE_DL_LIBS})
endif()

# 视觉特效与滤镜库 (FX)
add_library(kernetile_fx STATIC
    src/fx/dual_kawase_blur.cpp
    src/fx/clip_stack.cpp
)
target_link_libraries(kernetile_fx PUBLIC kernetile_core)

# 统一输入系统库 (Input)
add_library(kernetile_input STATIC
    src/input/pointer_pipeline.cpp
    src/input/ime_state_machine.cpp
)
target_link_libraries(kernetile_input PUBLIC kernetile_core)

# 平台呈现与同步库 (Platform)
add_library(kernetile_platform STATIC
    src/platform/presentation_sync.cpp
)
target_link_libraries(kernetile_platform PUBLIC kernetile_core)

# 纯 CPU 软件光栅回退库 (CPU)
add_library(kernetile_cpu STATIC
    src/cpu/cpu_rasterizer.cpp
)
target_link_libraries(kernetile_cpu PUBLIC kernetile_core kernetile_tile kernetile_fx)
if (MSVC)
    if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        target_compile_options(kernetile_cpu PRIVATE $<$<CONFIG:Release>:/clang:-O3>)
    else()
        target_compile_options(kernetile_cpu PRIVATE $<$<CONFIG:Release>:/O2> $<$<CONFIG:Release>:/Ob2>)
    endif()
elseif (EMSCRIPTEN)
    target_compile_options(kernetile_cpu PRIVATE $<$<CONFIG:Release>:-O2>)
else()
    target_compile_options(kernetile_cpu PRIVATE $<$<CONFIG:Release>:-O3>)
endif()

# KerneTile 引擎统一门面库 (Engine)
set(ENGINE_SOURCES src/renderer.cpp)
if (KERNETILE_GPU_COMPUTE AND WIN32)
    file(GLOB KT_WIN_SDK_BIN_DIRS "C:/Program Files (x86)/Windows Kits/10/bin/*/x64")
    list(SORT KT_WIN_SDK_BIN_DIRS ORDER DESCENDING)
    find_program(KT_FXC fxc HINTS ${KT_WIN_SDK_BIN_DIRS})
    if (KERNETILE_WINDOWS_D3D11)
        list(APPEND ENGINE_SOURCES src/compute/ui_compute_d3d11.cpp)
    else()
        list(APPEND ENGINE_SOURCES
            src/compute/ui_compute_d3d12.cpp
            src/compute/ui_compute_d3d11.cpp
            src/compute/ui_compute_d3d9.cpp
        )
    endif()
    if (KT_FXC)
        set(KT_DXBC "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute.dxbc")
        set(KT_DXBC_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute_dxbc.hpp")
        set(KT_CS50_DXBC "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute_cs50.dxbc")
        set(KT_CS50_DXBC_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute_cs50_dxbc.hpp")
        set(KT_FAST_CS50_DXBC "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute_fast_cs50.dxbc")
        set(KT_FAST_CS50_DXBC_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute_fast_cs50_dxbc.hpp")
        set(KT_SOLID_CS50_DXBC "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute_solid_cs50.dxbc")
        set(KT_SOLID_CS50_DXBC_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute_solid_cs50_dxbc.hpp")
        set(KT_SCROLL_CS50_DXBC "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_scroll_update_cs50.dxbc")
        set(KT_SCROLL_CS50_DXBC_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_scroll_update_cs50_dxbc.hpp")
        set(KT_OVERLAY_VS_DXBC "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_overlay_vs.dxbc")
        set(KT_OVERLAY_PS_DXBC "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_overlay_ps.dxbc")
        set(KT_OVERLAY_VS_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_overlay_vs_dxbc.hpp")
        set(KT_OVERLAY_PS_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_overlay_ps_dxbc.hpp")
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
        add_custom_command(OUTPUT "${KT_DXBC_HEADER}"
            COMMAND "${KT_FXC}" /nologo /T cs_5_1 /E compose /O3 /Fo "${KT_DXBC}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_compute_d3d12.hlsl"
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${KT_DXBC}" "-DOUTPUT=${KT_DXBC_HEADER}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedDxbc.cmake"
            DEPENDS shaders/ui_compute_d3d12.hlsl cmake/EmbedDxbc.cmake
            VERBATIM)
        add_custom_command(OUTPUT "${KT_CS50_DXBC_HEADER}"
            COMMAND "${KT_FXC}" /nologo /T cs_5_0 /E compose /O3 /Fo "${KT_CS50_DXBC}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_compute_d3d12.hlsl"
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${KT_CS50_DXBC}" "-DOUTPUT=${KT_CS50_DXBC_HEADER}" "-DSYMBOL=ui_compute_cs50_dxbc"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedDxbc.cmake"
            DEPENDS shaders/ui_compute_d3d12.hlsl cmake/EmbedDxbc.cmake
            VERBATIM)
        add_custom_command(OUTPUT "${KT_FAST_CS50_DXBC_HEADER}"
            COMMAND "${KT_FXC}" /nologo /T cs_5_0 /E compose_fast /O3 /Fo "${KT_FAST_CS50_DXBC}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_compute_d3d12.hlsl"
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${KT_FAST_CS50_DXBC}" "-DOUTPUT=${KT_FAST_CS50_DXBC_HEADER}" "-DSYMBOL=ui_compute_fast_cs50_dxbc"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedDxbc.cmake"
            DEPENDS shaders/ui_compute_d3d12.hlsl cmake/EmbedDxbc.cmake
            VERBATIM)
        add_custom_command(OUTPUT "${KT_SOLID_CS50_DXBC_HEADER}"
            COMMAND "${KT_FXC}" /nologo /T cs_5_0 /E compose_solid /O3 /Fo "${KT_SOLID_CS50_DXBC}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_compute_d3d12.hlsl"
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${KT_SOLID_CS50_DXBC}" "-DOUTPUT=${KT_SOLID_CS50_DXBC_HEADER}" "-DSYMBOL=ui_compute_solid_cs50_dxbc"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedDxbc.cmake"
            DEPENDS shaders/ui_compute_d3d12.hlsl cmake/EmbedDxbc.cmake
            VERBATIM)
        add_custom_command(OUTPUT "${KT_SCROLL_CS50_DXBC_HEADER}"
            COMMAND "${KT_FXC}" /nologo /T cs_5_0 /E update_scroll_tiles /O3 /Fo "${KT_SCROLL_CS50_DXBC}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_compute_d3d12.hlsl"
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${KT_SCROLL_CS50_DXBC}" "-DOUTPUT=${KT_SCROLL_CS50_DXBC_HEADER}" "-DSYMBOL=ui_scroll_update_cs50_dxbc"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedDxbc.cmake"
            DEPENDS shaders/ui_compute_d3d12.hlsl cmake/EmbedDxbc.cmake
            VERBATIM)
        add_custom_command(OUTPUT "${KT_OVERLAY_VS_HEADER}"
            COMMAND "${KT_FXC}" /nologo /T vs_5_0 /E vs_overlay /O3 /Fo "${KT_OVERLAY_VS_DXBC}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_overlay_blit_d3d12.hlsl"
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${KT_OVERLAY_VS_DXBC}" "-DOUTPUT=${KT_OVERLAY_VS_HEADER}" "-DSYMBOL=ui_overlay_vs_dxbc"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedDxbc.cmake"
            DEPENDS shaders/ui_overlay_blit_d3d12.hlsl cmake/EmbedDxbc.cmake
            VERBATIM)
        add_custom_command(OUTPUT "${KT_OVERLAY_PS_HEADER}"
            COMMAND "${KT_FXC}" /nologo /T ps_5_0 /E ps_overlay /O3 /Fo "${KT_OVERLAY_PS_DXBC}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_overlay_blit_d3d12.hlsl"
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${KT_OVERLAY_PS_DXBC}" "-DOUTPUT=${KT_OVERLAY_PS_HEADER}" "-DSYMBOL=ui_overlay_ps_dxbc"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedDxbc.cmake"
            DEPENDS shaders/ui_overlay_blit_d3d12.hlsl cmake/EmbedDxbc.cmake
            VERBATIM)
        add_custom_target(kernetile_dxbc_gen DEPENDS "${KT_DXBC_HEADER}" "${KT_CS50_DXBC_HEADER}" "${KT_FAST_CS50_DXBC_HEADER}" "${KT_SOLID_CS50_DXBC_HEADER}" "${KT_SCROLL_CS50_DXBC_HEADER}" "${KT_OVERLAY_VS_HEADER}" "${KT_OVERLAY_PS_HEADER}")
        list(APPEND ENGINE_SOURCES "${KT_DXBC_HEADER}" "${KT_CS50_DXBC_HEADER}" "${KT_OVERLAY_VS_HEADER}" "${KT_OVERLAY_PS_HEADER}")
        set(KT_PRECOMPILED_DXBC ON)
    else()
        set(KT_SHADER shaders/ui_compute_d3d12.hlsl)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shaders/ui_overlay_blit_d3d12.hlsl)
        file(READ "shaders/ui_overlay_blit_d3d12.hlsl" KT_OVERLAY_BLIT_SHADER)
        configure_file(src/compute/ui_overlay_blit_shader.hpp.in generated/ui_overlay_blit_shader.hpp @ONLY)
    endif()
elseif (KERNETILE_GPU_COMPUTE AND EMSCRIPTEN)
    set(KT_SHADER shaders/ui_compute.wgsl)
    list(APPEND ENGINE_SOURCES src/compute/ui_compute_web.cpp)
elseif (KERNETILE_GPU_COMPUTE AND ANDROID)
    find_program(KT_GLSLC glslc
        HINTS
            "${ANDROID_NDK}/shader-tools/${ANDROID_HOST_TAG}"
            "${ANDROID_NDK}/shader-tools/windows-x86_64"
            "${ANDROID_NDK}/shader-tools/linux-x86_64"
            "${ANDROID_NDK}/shader-tools/darwin-x86_64"
    )
    find_program(KT_GLSLANG glslangValidator)
    if (KT_GLSLC OR KT_GLSLANG)
        list(APPEND ENGINE_SOURCES src/compute/ui_compute_vulkan.cpp)
        set(KT_SPIRV "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute.spv")
        set(KT_SPIRV_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute_spirv.hpp")
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
        if (KT_GLSLC)
            set(KT_SPIRV_CMD "${KT_GLSLC}" -x hlsl -fshader-stage=comp -fentry-point=compose -DKT_VULKAN=1 -fhlsl-offsets
                -o "${KT_SPIRV}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_compute_d3d12.hlsl")
        else()
            set(KT_SPIRV_CMD "${KT_GLSLANG}" -D -DKT_VULKAN=1 -V -S comp -e compose --hlsl-offsets
                -o "${KT_SPIRV}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_compute_d3d12.hlsl")
        endif()
        add_custom_command(OUTPUT "${KT_SPIRV_HEADER}"
            COMMAND ${KT_SPIRV_CMD}
            COMMAND ${CMAKE_COMMAND} "-DINPUT=${KT_SPIRV}" "-DOUTPUT=${KT_SPIRV_HEADER}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake"
            DEPENDS shaders/ui_compute_d3d12.hlsl cmake/EmbedSpirv.cmake
            VERBATIM)
        list(APPEND ENGINE_SOURCES "${KT_SPIRV_HEADER}")
        set(KT_ANDROID_VULKAN ON)
    else()
        list(APPEND ENGINE_SOURCES src/compute/ui_compute_null.cpp)
    endif()
elseif (KERNETILE_GPU_COMPUTE AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT KERNETILE_STATIC)
    find_package(Vulkan REQUIRED)
    find_program(KT_GLSLANG glslangValidator REQUIRED)
    list(APPEND ENGINE_SOURCES src/compute/ui_compute_vulkan.cpp)
    set(KT_SPIRV "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute.spv")
    set(KT_SPIRV_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/ui_compute_spirv.hpp")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
    add_custom_command(OUTPUT "${KT_SPIRV_HEADER}"
        COMMAND "${KT_GLSLANG}" -D -DKT_VULKAN=1 -V -S comp -e compose --hlsl-offsets
                -o "${KT_SPIRV}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui_compute_d3d12.hlsl"
        COMMAND ${CMAKE_COMMAND} "-DINPUT=${KT_SPIRV}" "-DOUTPUT=${KT_SPIRV_HEADER}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake"
        DEPENDS shaders/ui_compute_d3d12.hlsl cmake/EmbedSpirv.cmake
        VERBATIM)
    list(APPEND ENGINE_SOURCES "${KT_SPIRV_HEADER}")
elseif (KERNETILE_GPU_COMPUTE AND APPLE)
    set(KT_SHADER shaders/ui_compute.metal)
    list(APPEND ENGINE_SOURCES src/compute/ui_compute_metal.mm)
    set_source_files_properties(src/compute/ui_compute_metal.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
else()
    list(APPEND ENGINE_SOURCES src/compute/ui_compute_null.cpp)
endif()
if (KT_SHADER)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${KT_SHADER}")
    file(READ "${KT_SHADER}" KT_UI_SHADER)
    configure_file(src/compute/ui_compute_shader.hpp.in generated/ui_compute_shader.hpp @ONLY)
endif()

add_library(kernetile_engine STATIC ${ENGINE_SOURCES})
add_library(KerneTile::engine ALIAS kernetile_engine)
target_include_directories(kernetile_engine PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
if (KERNETILE_GPU_COMPUTE AND WIN32)
    if (NOT KERNETILE_WINDOWS_D3D11)
        target_include_directories(kernetile_engine PRIVATE src/hal/d3d12)
    endif()
    if (KT_PRECOMPILED_DXBC)
        target_compile_definitions(kernetile_engine PRIVATE KT_PRECOMPILED_DXBC=1)
        add_dependencies(kernetile_engine kernetile_dxbc_gen)
    endif()
elseif (KT_ANDROID_VULKAN)
    target_link_libraries(kernetile_engine PRIVATE vulkan android)
elseif (KERNETILE_GPU_COMPUTE AND APPLE)
    target_link_libraries(kernetile_engine PRIVATE
        "-framework Metal"
        "-framework QuartzCore"
        "-framework Cocoa"
        "-framework Foundation"
    )
elseif (TARGET Vulkan::Vulkan)
    target_link_libraries(kernetile_engine PRIVATE Vulkan::Vulkan)
endif()
target_link_libraries(kernetile_engine PUBLIC
    kernetile_core
    kernetile_hal
    kernetile_tile
    kernetile_text
    kernetile_fx
    kernetile_cpu
)

# 内核单元测试套件（独立构建或父工程开启 BUILD_TESTING 时启用）
option(KERNETILE_BUILD_CORE_TESTS "Enable KerneTile Core unit test suite when BUILD_TESTING is ON" ON)
if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    option(BUILD_TESTING "Enable KerneTile Core unit test suite" OFF)
endif()
if (BUILD_TESTING AND KERNETILE_BUILD_CORE_TESTS)
    if (EMSCRIPTEN)
        set(CMAKE_CROSSCOMPILING_EMULATOR "node")
    endif()
    enable_testing()

    function(add_kernetile_test test_name source_file)
        add_executable(${test_name} ${source_file})
        target_link_libraries(${test_name} PRIVATE kernetile_engine)
        add_test(NAME ${test_name} COMMAND ${test_name} WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    endfunction()

    add_kernetile_test(test_cpu_rasterizer tests/test_cpu_rasterizer.cpp)
    if (EMSCRIPTEN AND KERNETILE_GPU_COMPUTE)
        # This test needs a real WebGPU canvas. Serve the generated directory on
        # localhost and open test_webgpu.html instead of running it under Node.
        add_executable(test_webgpu tests/test_webgpu.cpp)
        target_link_libraries(test_webgpu PRIVATE kernetile_engine)
        target_link_options(test_webgpu PRIVATE --no-entry -sMODULARIZE=1
            -sEXPORT_NAME=createWebGpuTest -sENVIRONMENT=web -sALLOW_MEMORY_GROWTH=1)
        configure_file(tests/test_webgpu.html test_webgpu.html COPYONLY)
    endif()
    add_kernetile_test(test_backend_conformance tests/test_backend_conformance.cpp)
    if (WIN32 AND KERNETILE_WINDOWS_D3D11 AND KERNETILE_GPU_COMPUTE)
        target_compile_definitions(test_backend_conformance PRIVATE KT_CONFORMANCE_ENABLE_D3D11=1)
        target_link_libraries(test_backend_conformance PRIVATE d3d11)
    elseif (WIN32 AND NOT KERNETILE_WINDOWS_PURE_GDI AND KERNETILE_GPU_COMPUTE)
        target_include_directories(test_backend_conformance PRIVATE
            "${CMAKE_CURRENT_BINARY_DIR}/generated"
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/d3d12"
        )
        target_compile_definitions(test_backend_conformance PRIVATE KT_CONFORMANCE_ENABLE_D3D12=1)
        if (KT_PRECOMPILED_DXBC)
            target_compile_definitions(test_backend_conformance PRIVATE KT_PRECOMPILED_DXBC=1)
            add_dependencies(test_backend_conformance kernetile_dxbc_gen)
        endif()
    endif()
    add_kernetile_test(test_renderer_lifecycle tests/test_renderer_lifecycle.cpp)
    add_kernetile_test(test_frame_preparation tests/test_frame_preparation.cpp)
    add_kernetile_test(test_text_pipeline tests/test_text_pipeline.cpp)
    add_kernetile_test(test_visual_regression tests/test_visual_regression.cpp)
endif()
