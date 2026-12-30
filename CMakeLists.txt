cmake_minimum_required(VERSION 3.20)
project(KerneTile VERSION 2.10.2 LANGUAGES CXX)

# 统一编译器警告、MSVC 静态运行时 (/MT)、零异常/零RTTI、体积优化与严格标准检查（仅作为顶层工程构建时生效，避免污染父工程）
if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
option(KERNETILE_ENABLE_LTO "Enable Link-Time Optimization (LTO/LTCG) in Release builds" ON)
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

# CI 增量编译加速：当环境变量 CCACHE_ENABLE=1 且存在 ccache 时自动启用内容哈希缓存
if (DEFINED ENV{CCACHE_ENABLE})
    find_program(KT_CCACHE ccache)
    if (KT_CCACHE)
        set(CMAKE_CXX_COMPILER_LAUNCHER "${KT_CCACHE}")
        if (APPLE)
            set(CMAKE_OBJCXX_COMPILER_LAUNCHER "${KT_CCACHE}")
        endif()
        message(STATUS "KerneTile: ccache incremental build enabled (${KT_CCACHE})")
    endif()
endif()
if (MSVC)
    option(KERNETILE_STATIC_UCRT "Link libucrt statically (recommended when targeting clean Windows 7 without KB2999226)" OFF)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(REPLACE "/GR" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS _HAS_EXCEPTIONS=0 _HAS_STATIC_RTTI=0)
    if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        string(REPLACE "/O2" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
        string(REPLACE "/Ob2" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
        add_compile_options(
            /W3 /utf-8 /EHs-c- /GR-
            -Wno-missing-field-initializers
            $<$<CONFIG:Release>:/GS->
            $<$<CONFIG:Release>:/clang:-Oz>
            $<$<CONFIG:Release>:/clang:-ffunction-sections>
            $<$<CONFIG:Release>:/clang:-fdata-sections>
            $<$<CONFIG:Release>:/clang:-fmerge-all-constants>
            $<$<CONFIG:Release>:/clang:-fno-jump-tables>
            $<$<CONFIG:Release>:/clang:-fno-ident>
            $<$<CONFIG:Release>:/clang:-fno-asynchronous-unwind-tables>
            $<$<CONFIG:Release>:/clang:-fno-unwind-tables>
        )
        set(_KT_CLANG_CL_LTO_FLAGS "")
        if (KERNETILE_ENABLE_LTO)
            add_compile_options($<$<CONFIG:Release>:/clang:-flto>)
            set(_KT_CLANG_CL_LTO_FLAGS " /OPT:LLDLTO=3 /mllvm:-enable-machine-outliner=always /mllvm:-enable-merge-functions")
        endif()
        # Hybrid CRT + Full LTO + LLD Outliner/MergeFunc/ICF/GC: 零 VC++ Redist 依赖 + Clang -Oz/FullLTO 极致代码压缩
        if (KERNETILE_STATIC_UCRT)
            set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /OPT:REF /OPT:ICF${_KT_CLANG_CL_LTO_FLAGS}")
            set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE} /OPT:REF /OPT:ICF${_KT_CLANG_CL_LTO_FLAGS}")
        else()
            set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /OPT:REF /OPT:ICF${_KT_CLANG_CL_LTO_FLAGS} /NODEFAULTLIB:libucrt.lib ucrt.lib")
            set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE} /OPT:REF /OPT:ICF${_KT_CLANG_CL_LTO_FLAGS} /NODEFAULTLIB:libucrt.lib ucrt.lib")
        endif()
    else()
        string(REPLACE "/O2" "/O1" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
        string(REPLACE "/Ob2" "/Ob1" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
        add_compile_options(
            /W4 /permissive- /utf-8 /EHs-c- /GR- /MP
            $<$<CONFIG:Release>:/Gy>
            $<$<CONFIG:Release>:/Gw>
            $<$<CONFIG:Release>:/Zc:inline>
            $<$<CONFIG:Release>:/GS->
        )
        set(_KT_MSVC_LTCG_FLAG "")
        if (KERNETILE_ENABLE_LTO)
            add_compile_options($<$<CONFIG:Release>:/GL>)
            set(CMAKE_STATIC_LINKER_FLAGS_RELEASE "${CMAKE_STATIC_LINKER_FLAGS_RELEASE} /LTCG")
            set(_KT_MSVC_LTCG_FLAG " /LTCG")
        endif()
        # Hybrid CRT: 静态链接 libvcruntime/libcpmt (零 VC++ Redist 依赖)，默认动态链接 ucrtbase.dll (Win7 无 KB2999226 可开启 KERNETILE_STATIC_UCRT=ON)
        if (KERNETILE_STATIC_UCRT)
            set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE}${_KT_MSVC_LTCG_FLAG} /OPT:REF /OPT:ICF=5")
            set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE}${_KT_MSVC_LTCG_FLAG} /OPT:REF /OPT:ICF=5")
        else()
            set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE}${_KT_MSVC_LTCG_FLAG} /OPT:REF /OPT:ICF=5 /NODEFAULTLIB:libucrt.lib ucrt.lib")
            set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE}${_KT_MSVC_LTCG_FLAG} /OPT:REF /OPT:ICF=5 /NODEFAULTLIB:libucrt.lib ucrt.lib")
        endif()
    endif()
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wno-missing-field-initializers -fno-exceptions -fno-rtti)
    if (ANDROID)
        # Android NDK (Clang + LLD): -Oz + ThinLTO + ICF + 隐藏非 JNI 符号 + 全剥离
        string(REPLACE "-O3" "-Oz" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
        string(REPLACE "-O2" "-Oz" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
        add_compile_options(
            $<$<CONFIG:Release>:-Oz>
            $<$<CONFIG:Release>:-flto=thin>
            $<$<CONFIG:Release>:-ffunction-sections>
            $<$<CONFIG:Release>:-fdata-sections>
            $<$<CONFIG:Release>:-fno-asynchronous-unwind-tables>
            $<$<CONFIG:Release>:-fno-unwind-tables>
            $<$<CONFIG:Release>:-fvisibility=hidden>
            $<$<CONFIG:Release>:-fvisibility-inlines-hidden>
        )
        set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE} -flto=thin -Wl,--gc-sections -Wl,--icf=all -Wl,--exclude-libs,ALL -Wl,--strip-all")
    elseif (NOT EMSCRIPTEN)
        option(KERNETILE_ZIG_CXX "Build with zig c++ for portable glibc targeting" OFF)
        if (APPLE)
            string(REPLACE "-O3" "-Oz" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
            string(REPLACE "-O2" "-Oz" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
            string(REPLACE "-O3" "-Oz" CMAKE_OBJCXX_FLAGS_RELEASE "${CMAKE_OBJCXX_FLAGS_RELEASE}")
            string(REPLACE "-O2" "-Oz" CMAKE_OBJCXX_FLAGS_RELEASE "${CMAKE_OBJCXX_FLAGS_RELEASE}")
            add_compile_options(
                $<$<CONFIG:Release>:-Oz>
            )
            if (KERNETILE_ENABLE_LTO)
                add_compile_options($<$<CONFIG:Release>:-flto=thin>)
                set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -flto=thin -Wl,-dead_strip")
                set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE} -flto=thin -Wl,-dead_strip")
            else()
                set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -Wl,-dead_strip")
                set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE} -Wl,-dead_strip")
            endif()
        elseif (KERNETILE_ZIG_CXX)
            # zig c++ 内置 Clang 19 + LLD + 静态 libc++，可锁定 glibc 2.28 跨发行版运行
            string(REPLACE "-O3" "-Oz" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
            string(REPLACE "-O2" "-Oz" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
            add_compile_options(
                $<$<CONFIG:Release>:-Oz>
                $<$<CONFIG:Release>:-ffunction-sections>
                $<$<CONFIG:Release>:-fdata-sections>
                $<$<CONFIG:Release>:-fno-asynchronous-unwind-tables>
                $<$<CONFIG:Release>:-fno-unwind-tables>
            )
            set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -Wl,--gc-sections -Wl,--strip-all")
        elseif (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            string(REPLACE "-O3" "-Oz" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
            string(REPLACE "-O2" "-Oz" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
            add_compile_options(
                $<$<CONFIG:Release>:-Oz>
                $<$<CONFIG:Release>:-ffunction-sections>
                $<$<CONFIG:Release>:-fdata-sections>
                $<$<CONFIG:Release>:-fno-asynchronous-unwind-tables>
                $<$<CONFIG:Release>:-fno-unwind-tables>
            )
            if (KERNETILE_ENABLE_LTO)
                add_compile_options($<$<CONFIG:Release>:-flto=thin>)
                set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -flto=thin -fuse-ld=lld -Wl,--gc-sections -Wl,--icf=all -Wl,--strip-all")
            else()
                set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -fuse-ld=lld -Wl,--gc-sections -Wl,--icf=all -Wl,--strip-all")
            endif()
        else()
            string(REPLACE "-O3" "-Os" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
            add_compile_options(
                $<$<CONFIG:Release>:-Os>
                $<$<CONFIG:Release>:-ffunction-sections>
                $<$<CONFIG:Release>:-fdata-sections>
                $<$<CONFIG:Release>:-fno-asynchronous-unwind-tables>
                $<$<CONFIG:Release>:-fno-unwind-tables>
                $<$<CONFIG:Release>:-flto=auto>
            )
            set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -flto=auto -Wl,--gc-sections -s")
        endif()
    else()
        # Emscripten / WebAssembly: -Oz + LTO + 现代 Wasm 指令集 (bulk-memory/nontrapping-fptoint/sign-ext/WASM_BIGINT) + emmalloc + 无 POSIX FS
        string(REPLACE "-O3" "-Oz" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
        string(REPLACE "-O2" "-Oz" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
        add_compile_options(
            $<$<CONFIG:Release>:-Oz>
            $<$<CONFIG:Release>:-flto>
            $<$<CONFIG:Release>:-ffunction-sections>
            $<$<CONFIG:Release>:-fdata-sections>
            $<$<CONFIG:Release>:-mbulk-memory>
            $<$<CONFIG:Release>:-mnontrapping-fptoint>
            $<$<CONFIG:Release>:-msign-ext>
            $<$<CONFIG:Release>:-mmutable-globals>
        )
        set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -Oz -flto -mbulk-memory -mnontrapping-fptoint -msign-ext -mmutable-globals -Wl,--gc-sections -Wl,--strip-debug -sASSERTIONS=0 -sDISABLE_EXCEPTION_CATCHING=1 -sSUPPORT_LONGJMP=0 -sMALLOC=emmalloc -sFILESYSTEM=0 -sEVAL_CTORS=1 -sWASM_BIGINT=1 -sMIN_CHROME_VERSION=91 -sMIN_FIREFOX_VERSION=89 -sMIN_SAFARI_VERSION=150000")
    endif()
endif()

# 跨发行版便携链接策略
# 工业标准实践 (AppImage/Chrome/Qt 方案): 静态绑定 C++ 运行时 (-static-libstdc++ -static-libgcc)，动态绑定系统 glibc 与 libX11
# 1. 彻底杜绝全静态链接 glibc 时 dlopen(libXcursor) 引起的 __libc_early_init (SIGFPE 算术异常崩溃)
# 2. 避免目标机缺失对应版本的 libstdc++.so.6
# 3. 二进制体积从 4.5MB 锐减至几百 KB
option(KERNETILE_STATIC "Enable full static linking (including libc)" OFF)
if (KERNETILE_STATIC AND NOT WIN32)
    set(CMAKE_FIND_LIBRARY_SUFFIXES ".a")
    set(BUILD_SHARED_LIBS OFF)
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static")
else()
    if (UNIX AND NOT APPLE AND NOT EMSCRIPTEN AND NOT ANDROID AND NOT KERNETILE_ZIG_CXX)
        set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static-libstdc++ -static-libgcc")
    endif()
endif()
endif() # CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR

option(KERNETILE_GPU_COMPUTE "Enable GPU tile composition for the window renderer" ON)
option(KERNETILE_WINDOWS_PURE_GDI "Build Windows pure CPU + GDI backend without DirectX/DXGI (minimal RAM & binary size)" OFF)
option(KERNETILE_WINDOWS_D3D11 "Use Windows native D3D11 Compute backend as the default GPU backend (faster cold start, lower RAM, Win7+ support; set OFF for D3D12)" ON)
if (WIN32 AND KERNETILE_WINDOWS_PURE_GDI)
    set(KERNETILE_GPU_COMPUTE OFF CACHE BOOL "Disabled automatically by KERNETILE_WINDOWS_PURE_GDI" FORCE)
    set(KERNETILE_WINDOWS_D3D11 OFF CACHE BOOL "Disabled automatically by KERNETILE_WINDOWS_PURE_GDI" FORCE)
endif()

# ==================== 自动化单元测试选项 (提前声明以联动 core/ 与 KTUI 测试) ====================
option(BUILD_TESTING "Enable KerneTile & KTUI unit test suite" OFF)
if (BUILD_TESTING)
    if (EMSCRIPTEN)
        # WebAssembly 环境下通过 node 驱动跨平台测试
        set(CMAKE_CROSSCOMPILING_EMULATOR "node")
    endif()
    enable_testing()
endif()

# ==================== 内置底层绘制内核 (core/) ====================
include(GNUInstallDirs)
add_subdirectory(core)

# ==================== KTUI 跨平台现代 C++20 声明式 UI 框架 ====================
option(KERNETILE_BUILD_KTUI "Build KTUI declarative UI framework" ON)
option(KERNETILE_BUILD_EXAMPLES "Build KTUI Gallery example application" ON)

option(KTUI_ENABLE_PCH "Enable precompiled headers for ktui_pal and ktui_gallery (3x-5x faster builds)" ON)
if (KERNETILE_BUILD_KTUI)
add_subdirectory(KTUI)

if (KERNETILE_BUILD_EXAMPLES)
# KTUI Gallery 桌面 / Web / Android 官方控件陈列室应用程序
file(GLOB_RECURSE KTUI_GALLERY_PAGE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/examples/ktui_gallery/pages/*.cpp"
)
set(KTUI_GALLERY_SOURCES
    examples/ktui_gallery/main.cpp
    examples/ktui_gallery/gallery_app.cpp
    examples/ktui_gallery/controls/control_example.cpp
    ${KTUI_GALLERY_PAGE_SOURCES}
)
if (ANDROID)
    add_library(ktui_gallery SHARED ${KTUI_GALLERY_SOURCES})
else()
    add_executable(ktui_gallery ${KTUI_GALLERY_SOURCES})
endif()
option(KTUI_GALLERY_PCH "Enable precompiled header for ktui_gallery" ${KTUI_ENABLE_PCH})
target_compile_definitions(ktui_gallery PRIVATE KTUI_GALLERY_VERSION="v${PROJECT_VERSION}")
if (KTUI_GALLERY_PCH AND CMAKE_VERSION VERSION_GREATER_EQUAL "3.16" AND NOT KERNETILE_ZIG_CXX AND NOT CMAKE_OSX_ARCHITECTURES MATCHES ";")
    target_precompile_headers(ktui_gallery PRIVATE <ktui/ktui.hpp>)
endif()
target_link_libraries(ktui_gallery PRIVATE
    ktui_pal
    kernetile_engine
)
if (MSVC AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(ktui_gallery PRIVATE $<$<CONFIG:Release>:/Ob0>)
endif()
if (WIN32)
    target_sources(ktui_gallery PRIVATE examples/ktui_gallery/gallery_preferences_win32.cpp)
    target_link_libraries(ktui_gallery PRIVATE advapi32)
    set_target_properties(ktui_gallery PROPERTIES WIN32_EXECUTABLE TRUE)
    if (MSVC)
        target_link_options(ktui_gallery PRIVATE "/SUBSYSTEM:WINDOWS" "/ENTRY:mainCRTStartup")
    endif()
endif()
if (ANDROID)
    target_link_libraries(ktui_gallery PRIVATE android log)
endif()
if (EMSCRIPTEN)
    set_target_properties(ktui_gallery PROPERTIES
        SUFFIX ".js"
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/examples/ktui_gallery/shell.html"
    )
    target_link_options(ktui_gallery PRIVATE
        "-sALLOW_MEMORY_GROWTH=1"
        "-sNO_EXIT_RUNTIME=1"
        "-sMODULARIZE=1"
        "-sEXPORT_NAME=createKtuiApp"
        "-sENVIRONMENT=web"
        "-sEXPORTED_RUNTIME_METHODS=['stringToUTF8','UTF8ToString','lengthBytesUTF8']"
    )
    add_custom_command(TARGET ktui_gallery POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/ktui_gallery/shell.html"
            "$<TARGET_FILE_DIR:ktui_gallery>/ktui_gallery.html"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/examples/ktui_gallery/shell.html"
            "$<TARGET_FILE_DIR:ktui_gallery>/index.html"
    )
endif()
endif() # KERNETILE_BUILD_EXAMPLES
endif() # KERNETILE_BUILD_KTUI

# ==================== KTUI 自动化单元测试套件 ====================
if (BUILD_TESTING AND KERNETILE_BUILD_KTUI)
    function(add_ktui_test_executable test_name source_file)
        add_executable(${test_name} ${source_file})
        if (MSVC)
            # 大型控件测试在 Debug 下可能超过 COFF 默认节数上限 (C1128)。
            target_compile_options(${test_name} PRIVATE /bigobj)
        endif()
        target_include_directories(${test_name} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/KTUI/include
        )
        target_link_libraries(${test_name} PRIVATE ${ARGN})
    endfunction()

    function(add_ktui_test test_name source_file)
        add_ktui_test_executable(${test_name} ${source_file} ${ARGN})
        add_test(NAME ${test_name} COMMAND ${test_name} WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    endfunction()

    # KTUI 核心自动化守护测试套件
    add_ktui_test(test_ktui_spring_physics   tests/test_ktui_spring_physics.cpp   ktui_pal kernetile_engine)
    add_ktui_test(test_ktui_dirty_and_render tests/test_ktui_dirty_and_render.cpp ktui_pal kernetile_engine)
    add_ktui_test(test_ktui_widgets_unit     tests/test_ktui_widgets_unit.cpp     ktui_pal kernetile_engine)
    add_ktui_test(test_ktui_frame_safety     tests/test_ktui_frame_safety.cpp     ktui_pal kernetile_engine)
    add_ktui_test_executable(test_ktui_observer_lifetime tests/test_ktui_observer_lifetime.cpp ktui_pal kernetile_engine)
    foreach(scenario IN ITEMS mount capture hover drag focus semantics overlay popup windows)
        add_test(NAME test_ktui_observer_${scenario} COMMAND test_ktui_observer_lifetime ${scenario}
                 WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    endforeach()
    add_ktui_test(test_ktui_e2e_app          tests/test_ktui_e2e_app.cpp          ktui_pal kernetile_engine)
    if (WIN32)
        add_ktui_test(test_ktui_win32_wait tests/test_ktui_win32_wait.cpp ktui_pal kernetile_engine)
    endif()
endif()

# ==================== 标准安装规则 (可选开启) ====================
option(KERNETILE_INSTALL "Generate CMake install rules for KerneTile / KTUI" OFF)
if (KERNETILE_INSTALL AND KERNETILE_BUILD_KTUI)
    include(CMakePackageConfigHelpers)

    set(_KT_INSTALL_TARGETS
        ktui_pal
        kernetile_core
        kernetile_hal
        kernetile_tile
        kernetile_text
        kernetile_fx
        kernetile_input
        kernetile_platform
        kernetile_cpu
        kernetile_engine
    )
    install(TARGETS ${_KT_INSTALL_TARGETS}
        EXPORT KerneTileTargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/KTUI/include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/core/include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )
    install(EXPORT KerneTileTargets
        FILE KerneTileTargets.cmake
        NAMESPACE KerneTile::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/KerneTile"
    )
    # Resolve only the imported targets referenced by this build's static libraries.
    get_directory_property(KT_PACKAGE_PANGO DIRECTORY core DEFINITION KT_PANGO_FOUND)
    get_directory_property(KT_PACKAGE_VULKAN DIRECTORY core DEFINITION Vulkan_FOUND)
    get_directory_property(KT_PACKAGE_X11 DIRECTORY KTUI DEFINITION X11_FOUND)
    get_directory_property(KT_PACKAGE_XI DIRECTORY KTUI DEFINITION X11_Xi_FOUND)
    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/KerneTileConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/KerneTileConfig.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/KerneTile"
        PATH_VARS CMAKE_INSTALL_INCLUDEDIR CMAKE_INSTALL_LIBDIR
    )
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/KerneTileConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/KerneTileConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/KerneTileConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/KerneTile"
    )
endif()


