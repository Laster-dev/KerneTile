#!/usr/bin/env python3
"""
KerneTile + KTUI Single-File Amalgamation Generator
===================================================
Generates a drop-in two-file distribution:
  - kernetile.hpp : All public KerneTile & KTUI C++20 APIs
  - kernetile.cpp : Complete cross-platform implementation (CPU/D3D12/WebGPU/Pure-GDI,
                    NanoSVG, trimmed stb_image PNG/JPG/BMP/GIF, embedded shaders)
  - example_hello.cpp : Minimal 15-line quick-start example

Usage:
  python scripts/amalgamate.py --out dist/amalgamation
"""

from __future__ import annotations

import argparse
import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def resolve_core_root(cli_core_dir: str | None = None) -> Path:
    candidates: list[Path] = []
    if cli_core_dir:
        candidates.append(Path(cli_core_dir).expanduser())
    if env_dir := os.environ.get("KERNETILE_CORE_LOCAL_DIR"):
        candidates.append(Path(env_dir).expanduser())
    candidates.append(ROOT / "core")
    candidates.append(ROOT)
    candidates.append(ROOT.parent / "KerneTile-Core")
    preferred_dep = ROOT / "build" / "_deps" / "kernetile_core_dep-src"
    if preferred_dep.is_dir():
        candidates.append(preferred_dep)
    for dep in sorted(ROOT.glob("build*/_deps/kernetile_core_dep-src")):
        if dep != preferred_dep:
            candidates.append(dep)

    for cand in candidates:
        resolved = cand.resolve()
        if (resolved / "include" / "kernetile" / "renderer.hpp").is_file():
            return resolved

    raise FileNotFoundError(
        "Unable to locate KerneTile-Core (expected include/kernetile/renderer.hpp). "
        "Pass --core-dir <path> or run CMake once so build/_deps/kernetile_core_dep-src exists."
    )


def make_public_include_dirs(core_root: Path) -> list[Path]:
    return [
        core_root / "include",
        ROOT / "KTUI" / "include",
    ]


def make_private_include_dirs(core_root: Path) -> list[Path]:
    return [
        core_root / "include",
        ROOT / "KTUI" / "include",
        ROOT / "KTUI" / "src",
        ROOT / "KTUI" / "third_party" / "nanosvg",
        ROOT / "KTUI" / "third_party" / "stb",
        core_root / "src" / "hal" / "null",
        core_root / "src" / "hal" / "d3d12",
        core_root / "src" / "text",
        core_root / "src" / "fx",
        core_root / "src" / "input",
        core_root / "src" / "platform",
        core_root / "src" / "cpu",
        core_root / "src" / "compute",
    ]


X11_MACRO_UNDEFS = """\
#  undef CursorShape
#  undef None
#  undef Success
#  undef Status
#  undef Bool
#  undef True
#  undef False
#  undef TRUE
#  undef FALSE
#  undef Always
#  undef Above
#  undef Below
#  undef TopIf
#  undef BottomIf
#  undef Opposite
#  undef Complex
#  undef Convex
#  undef Unsorted
#  undef FontChange
#  undef AnyPropertyType
#  undef CurrentTime
#  undef NoSymbol
#  undef RevertToNone
#  undef RevertToPointerRoot
#  undef RevertToParent
#  undef InputOnly
#  undef InputOutput
#  undef NormalState
#  undef IconicState
#  undef DontCareState
#  undef ZoomState
#  undef InactiveState
#  undef AllocNone
#  undef AllocAll
#  undef GrabSuccess
#  undef GrabModeSync
#  undef GrabModeAsync
#  undef PropModeReplace
#  undef QueuedAfterReading
#  undef NotifyNormal
#  undef KeyPress
#  undef KeyRelease
#  undef ButtonPress
#  undef ButtonRelease
#  undef MotionNotify
#  undef EnterNotify
#  undef LeaveNotify
#  undef FocusIn
#  undef FocusOut
#  undef KeymapNotify
#  undef Expose
#  undef CreateNotify
#  undef DestroyNotify
#  undef UnmapNotify
#  undef MapNotify
#  undef ConfigureNotify
#  undef PropertyNotify
#  undef SelectionNotify
#  undef SelectionRequest
#  undef ClientMessage
#  undef GenericEvent
"""

INCLUDE_RE = re.compile(r'^(\s*)#\s*include\s*([<"])([^>"]+)[>"]')
PRAGMA_ONCE_RE = re.compile(r'^\s*#\s*pragma\s+once\b')


def read_text(path: Path) -> str:
    return path.read_text(encoding="utf-8-sig")


def resolve_include(inc_name: str, current_file: Path, search_dirs: list[Path]) -> Path | None:
    # 1. Relative to current file directory
    rel = (current_file.parent / inc_name).resolve()
    if rel.is_file():
        return rel
    # 2. Search configured include directories
    for d in search_dirs:
        cand = (d / inc_name).resolve()
        if cand.is_file():
            return cand
    return None


def make_shader_header_inline(core_root: Path, shader_rel: str, var_name: str = "shader_source") -> str:
    shader_text = read_text(core_root / shader_rel)
    return (
        "namespace kernetile::compute {\n"
        f'inline constexpr char {var_name}[] = R"KT_AMALG_SHADER(\n'
        + shader_text
        + '\n)KT_AMALG_SHADER";\n'
        "} // namespace kernetile::compute\n"
    )


def format_rel_display(resolved: Path, core_root: Path) -> str:
    try:
        return resolved.relative_to(ROOT).as_posix()
    except ValueError:
        try:
            return f"KerneTile-Core/{resolved.relative_to(core_root).as_posix()}"
        except ValueError:
            return resolved.as_posix()


def expand_file(
    path: Path,
    search_dirs: list[Path],
    visited: set[Path],
    out_lines: list[str],
    *,
    core_root: Path,
    is_source: bool = False,
    shader_rel: str | None = None,
    overlay_shader_rel: str | None = None,
    inlined_shaders: set[tuple[str, str]] | None = None,
    allow_reinclude_third_party: bool = False,
) -> None:
    resolved = path.resolve()
    if not is_source:
        if resolved in visited:
            return
        visited.add(resolved)

    rel_display = format_rel_display(resolved, core_root)
    out_lines.append(f"// ===== BEGIN {rel_display} =====\n")

    text = read_text(resolved)
    is_third_party_file = "third_party" in resolved.parts
    if is_third_party_file:
        # nanosvgrast.h includes "nanosvg.h", which is already inlined right before it.
        if resolved.name == "nanosvgrast.h":
            text = re.sub(r'^\s*#\s*include\s*"nanosvg\.h"\s*$', '// (nanosvg.h already inlined)', text, flags=re.MULTILINE)
        out_lines.append(text)
        if not text.endswith("\n"):
            out_lines.append("\n")
        out_lines.append(f"// ===== END {rel_display} =====\n\n")
        return

    for line in text.splitlines(keepends=True):
        if not is_source and PRAGMA_ONCE_RE.match(line):
            continue

        m = INCLUDE_RE.match(line)
        if m:
            inc_name = m.group(3)
            # Generated shader headers
            if inc_name == "ui_compute_shader.hpp" and shader_rel:
                key = (inc_name, shader_rel)
                if inlined_shaders is None or key not in inlined_shaders:
                    if inlined_shaders is not None:
                        inlined_shaders.add(key)
                    out_lines.append(f"// Inlined shader from {shader_rel}\n")
                    out_lines.append(make_shader_header_inline(core_root, shader_rel, "shader_source"))
                else:
                    out_lines.append(f"// ({inc_name} from {shader_rel} already inlined)\n")
                continue
            if inc_name == "ui_overlay_blit_shader.hpp" and overlay_shader_rel:
                key = (inc_name, overlay_shader_rel)
                if inlined_shaders is None or key not in inlined_shaders:
                    if inlined_shaders is not None:
                        inlined_shaders.add(key)
                    out_lines.append(f"// Inlined overlay shader from {overlay_shader_rel}\n")
                    out_lines.append(make_shader_header_inline(core_root, overlay_shader_rel, "overlay_blit_shader_source"))
                else:
                    out_lines.append(f"// ({inc_name} from {overlay_shader_rel} already inlined)\n")
                continue

            target = resolve_include(inc_name, resolved, search_dirs)
            if target is not None:
                # For third-party single-header implementations (nanosvg / stb_image),
                # expand at the exact point where *_IMPLEMENTATION is defined.
                is_third_party = "third_party" in target.parts
                if is_third_party and allow_reinclude_third_party:
                    expand_file(
                        target,
                        search_dirs,
                        visited,
                        out_lines,
                        core_root=core_root,
                        is_source=True,
                        shader_rel=shader_rel,
                        overlay_shader_rel=overlay_shader_rel,
                        inlined_shaders=inlined_shaders,
                    )
                else:
                    expand_file(
                        target,
                        search_dirs,
                        visited,
                        out_lines,
                        core_root=core_root,
                        is_source=False,
                        shader_rel=shader_rel,
                        overlay_shader_rel=overlay_shader_rel,
                        inlined_shaders=inlined_shaders,
                    )
                continue

        out_lines.append(line)

    if not text.endswith("\n"):
        out_lines.append("\n")
    out_lines.append(f"// ===== END {rel_display} =====\n\n")


def generate_public_header(core_root: Path) -> tuple[str, set[Path]]:
    public_include_dirs = make_public_include_dirs(core_root)
    visited: set[Path] = set()
    lines: list[str] = [
        "// ============================================================================\n",
        "// KerneTile + KTUI Single-File Public Header (kernetile.hpp)\n",
        "// Auto-generated by scripts/amalgamate.py — DO NOT EDIT MANUALLY.\n",
        "//\n",
        "// Usage:\n",
        '//   1. #include "kernetile.hpp" in your C++20 source files.\n',
        "//   2. Add kernetile.cpp to your project / compiler command line.\n",
        "//   3. Optional compile-time macros (define before compiling kernetile.cpp):\n",
        "//        -DKERNETILE_PURE_GDI=1        (Windows pure-GDI CPU mode, zero D3D12)\n",
        "//        -DKTUI_HAS_X11=1              (Linux X11/XWayland windowing backend)\n",
        "//        -DKTUI_HAS_XI2=1              (Linux XInput2 multi-touch support)\n",
        "//        -DKTUI_ENABLE_SYSTEM_TRAY=1   (Enable optional native OS system tray)\n",
        "//        -DKTUI_ENABLE_RICH_CLIPBOARD=1 (Enable optional clipboard image/file API)\n",
        "// ============================================================================\n",
        "#pragma once\n\n",
        "#if defined(_WIN32)\n",
        "#  ifndef WIN32_LEAN_AND_MEAN\n",
        "#    define WIN32_LEAN_AND_MEAN\n",
        "#  endif\n",
        "#  ifndef NOMINMAX\n",
        "#    define NOMINMAX\n",
        "#  endif\n",
        "#endif\n\n",
    ]

    public_entries = [
        core_root / "include" / "kernetile" / "renderer.hpp",
        ROOT / "KTUI" / "include" / "ktui" / "ktui.hpp",
        ROOT / "KTUI" / "include" / "ktui" / "pal" / "system_tray.hpp",
        ROOT / "KTUI" / "include" / "ktui" / "pal" / "android_bridge.hpp",
    ]
    for entry in public_entries:
        expand_file(entry, public_include_dirs, visited, lines, core_root=core_root, is_source=False)

    return "".join(lines), visited


def resolve_source_path(rel_path: str, core_root: Path) -> Path:
    ktui_candidate = ROOT / rel_path
    if ktui_candidate.is_file():
        return ktui_candidate
    return core_root / rel_path


def find_precompiled_dxbc_dir(core_root: Path) -> Path | None:
    required = (
        "ui_compute_dxbc.hpp",
        "ui_compute_cs50_dxbc.hpp",
        "ui_compute_fast_cs50_dxbc.hpp",
        "ui_compute_solid_cs50_dxbc.hpp",
        "ui_overlay_vs_dxbc.hpp",
        "ui_overlay_ps_dxbc.hpp",
    )
    hlsl_src = core_root / "shaders" / "ui_compute_d3d12.hlsl"
    hlsl_mtime = hlsl_src.stat().st_mtime if hlsl_src.is_file() else 0.0
    candidates = [
        ROOT / "build-d3d11" / "core" / "generated",
        ROOT / "build" / "core" / "generated",
        core_root / "build" / "generated",
        *(p / "core" / "generated" for p in sorted(ROOT.glob("build*")) if p.is_dir()),
    ]
    best_dir: Path | None = None
    best_mtime = -1.0
    seen: set[Path] = set()
    for cand in candidates:
        if cand in seen or not cand.is_dir():
            continue
        seen.add(cand)
        if not all((cand / f).is_file() for f in required):
            continue
        cs_mtime = min(
            (cand / "ui_compute_dxbc.hpp").stat().st_mtime,
            (cand / "ui_compute_cs50_dxbc.hpp").stat().st_mtime,
            (cand / "ui_compute_fast_cs50_dxbc.hpp").stat().st_mtime,
            (cand / "ui_compute_solid_cs50_dxbc.hpp").stat().st_mtime,
        )
        if cs_mtime < hlsl_mtime:
            continue
        if cs_mtime > best_mtime:
            best_mtime = cs_mtime
            best_dir = cand
    return best_dir


def generate_implementation_cpp(public_visited: set[Path], core_root: Path) -> str:
    private_include_dirs = make_private_include_dirs(core_root)
    dxbc_dir = find_precompiled_dxbc_dir(core_root)
    if dxbc_dir is not None:
        private_include_dirs.append(dxbc_dir)
    visited: set[Path] = set(public_visited)
    win_backend_defaults = (
        "#if defined(_WIN32) && !defined(KERNETILE_PURE_GDI)\n"
        "#  if !defined(KERNETILE_D3D12) && !defined(KERNETILE_D3D11)\n"
        "#    define KERNETILE_D3D11 1\n"
        "#  endif\n"
        + (
            "#  ifndef KT_PRECOMPILED_DXBC\n"
            "#    define KT_PRECOMPILED_DXBC 1\n"
            "#  endif\n"
            if dxbc_dir is not None
            else ""
        )
        + "#endif\n\n"
    )
    lines: list[str] = [
        "// ============================================================================\n",
        "// KerneTile + KTUI Single-File Implementation (kernetile.cpp)\n",
        "// Auto-generated by scripts/amalgamate.py — DO NOT EDIT MANUALLY.\n",
        "// ============================================================================\n\n",
        "#if defined(_WIN32)\n",
        "#  ifndef WIN32_LEAN_AND_MEAN\n",
        "#    define WIN32_LEAN_AND_MEAN\n",
        "#  endif\n",
        "#  ifndef NOMINMAX\n",
        "#    define NOMINMAX\n",
        "#  endif\n",
        "#  ifndef _CRT_SECURE_NO_WARNINGS\n",
        "#    define _CRT_SECURE_NO_WARNINGS\n",
        "#  endif\n",
        "#endif\n\n",
        win_backend_defaults,
        "#if defined(__APPLE__) && defined(__OBJC__) && !defined(KTUI_HAS_APPLE_BACKEND)\n"
        "#  define KTUI_HAS_APPLE_BACKEND 1\n"
        "#endif\n\n"
        '#include "kernetile.hpp"\n\n',
        "// Auto-link required Windows system libraries on MSVC / Clang-CL\n",
        "// (d3d11.dll, d3d12.dll, dxgi.dll, d3dcompiler_47.dll, dwrite.dll, dwmapi.dll, shcore.dll are dynamically loaded on demand)\n",
        "#if defined(_MSC_VER) && defined(_WIN32)\n",
        '#  pragma comment(lib, "user32.lib")\n',
        '#  pragma comment(lib, "advapi32.lib")\n',
        '#  pragma comment(lib, "gdi32.lib")\n',
        '#  pragma comment(lib, "imm32.lib")\n',
        '#  pragma comment(lib, "ole32.lib")\n',
        '#  pragma comment(lib, "oleaut32.lib")\n',
        '#  pragma comment(lib, "shell32.lib")\n',
        "#endif\n\n",
    ]

    inlined_shaders: set[tuple[str, str]] = set()

    def append_unit(
        rel_path: str,
        *,
        shader_rel: str | None = None,
        overlay_shader_rel: str | None = None,
        reinclude_tp: bool = False,
    ) -> None:
        expand_file(
            resolve_source_path(rel_path, core_root),
            private_include_dirs,
            visited,
            lines,
            core_root=core_root,
            is_source=True,
            shader_rel=shader_rel,
            overlay_shader_rel=overlay_shader_rel,
            inlined_shaders=inlined_shaders,
            allow_reinclude_third_party=reinclude_tp,
        )
        # Guard against platform header macro pollution between units
        lines.append(
            "#if defined(_WIN32)\n"
            "#  undef min\n"
            "#  undef max\n"
            "#  undef DrawText\n"
            "#  undef CreateWindow\n"
            "#  undef LoadImage\n"
            "#elif !defined(__APPLE__) && !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)\n"
            f"{X11_MACRO_UNDEFS}"
            "#endif\n\n"
        )

    # 0. Internal shared diagnostic macros (ensure visible across all platform units)
    expand_file(
        core_root / "include" / "kernetile" / "core" / "log.hpp",
        private_include_dirs,
        visited,
        lines,
        core_root=core_root,
        is_source=False,
    )

    # 1. Core cross-platform engine units
    common_sources = [
        "src/tile/tile_binner.cpp",
        "src/tile/dirty_tracker.cpp",
        "src/hal/null/null_device.cpp",
        "src/text/shared_text_engine.cpp",
        "src/fx/dual_kawase_blur.cpp",
        "src/fx/clip_stack.cpp",
        "src/input/pointer_pipeline.cpp",
        "src/input/ime_state_machine.cpp",
        "src/platform/presentation_sync.cpp",
        "src/cpu/cpu_rasterizer.cpp",
        "src/renderer.cpp",
        "KTUI/src/pal/headless_backend.cpp",
        "KTUI/src/pal/platform_backend.cpp",
        "KTUI/src/pal/file_dialog.cpp",
        "KTUI/src/pal/mica_wallpaper.cpp",
        "KTUI/src/app/application.cpp",
        "KTUI/src/app/window.cpp",
        "KTUI/src/app/router.cpp",
    ]
    widget_src_dir = ROOT / "KTUI" / "src" / "widgets"
    if widget_src_dir.is_dir():
        for wcpp in sorted(widget_src_dir.rglob("*.cpp")):
            common_sources.append(wcpp.relative_to(ROOT).as_posix())
    for src in common_sources:
        append_unit(src)

    # Third-party single-header implementations (nanosvg + trimmed stb_image)
    append_unit("KTUI/src/presentation/svg_engine.cpp", reinclude_tp=True)
    append_unit("KTUI/src/presentation/image_decoder.cpp", reinclude_tp=True)

    # 2. Optional desktop modules
    lines.append("#if defined(KTUI_ENABLE_SYSTEM_TRAY)\n")
    append_unit("KTUI/src/pal/system_tray.cpp")
    lines.append("#endif // KTUI_ENABLE_SYSTEM_TRAY\n\n")

    lines.append("#if defined(KTUI_ENABLE_RICH_CLIPBOARD)\n")
    append_unit("KTUI/src/pal/rich_clipboard.cpp")
    lines.append("#endif // KTUI_ENABLE_RICH_CLIPBOARD\n\n")

    lines.append("#if defined(KTUI_ENABLE_INSPECTOR) && KTUI_ENABLE_INSPECTOR && !defined(NDEBUG)\n")
    append_unit("KTUI/src/app/devtools_window.cpp")
    lines.append("#endif // KTUI_ENABLE_INSPECTOR (Debug-only)\n\n")

    # 3. Platform-specific backends (Windows / Emscripten / Android / Linux)
    lines.append("#if defined(_WIN32)\n")
    append_unit("src/text/dwrite_text_engine.cpp")
    append_unit("KTUI/src/pal/win32_uia.cpp")
    append_unit("KTUI/src/pal/win32_backend.cpp")
    lines.append("#  if !defined(KERNETILE_PURE_GDI)\n")
    append_unit(
        "src/compute/ui_compute_d3d11.cpp",
        shader_rel="shaders/ui_compute_d3d12.hlsl",
        overlay_shader_rel="shaders/ui_overlay_blit_d3d12.hlsl",
    )
    lines.append("#    if !defined(KERNETILE_D3D11)\n")
    append_unit("src/hal/d3d12/d3d12_device.cpp")
    append_unit(
        "src/compute/ui_compute_d3d12.cpp",
        shader_rel="shaders/ui_compute_d3d12.hlsl",
        overlay_shader_rel="shaders/ui_overlay_blit_d3d12.hlsl",
    )
    append_unit("src/compute/ui_compute_d3d9.cpp")
    lines.append("#    endif\n")
    lines.append("#  else\n")
    append_unit("src/compute/ui_compute_null.cpp")
    lines.append("#  endif\n")

    lines.append("#elif defined(__EMSCRIPTEN__)\n")
    append_unit("src/text/web_text_engine.cpp")
    append_unit("src/compute/ui_compute_web.cpp", shader_rel="shaders/ui_compute.wgsl")
    append_unit("KTUI/src/pal/web_backend.cpp")

    lines.append("#elif defined(__ANDROID__)\n")
    append_unit("src/text/android_text_engine.cpp")
    append_unit("src/compute/ui_compute_null.cpp")
    append_unit("KTUI/src/pal/android_backend.cpp")

    lines.append("#elif defined(__APPLE__)\n")
    append_unit("src/text/coretext_text_engine.cpp")
    lines.append("#  if defined(__OBJC__)\n")
    append_unit("src/compute/ui_compute_metal.mm", shader_rel="shaders/ui_compute.metal")
    append_unit("KTUI/src/pal/macos_backend.mm")
    lines.append("#  else\n")
    append_unit("src/compute/ui_compute_null.cpp")
    lines.append("#  endif\n")

    lines.append("#else // Linux\n")
    append_unit("src/text/pango_text_engine.cpp")
    append_unit("src/compute/ui_compute_null.cpp")
    append_unit("KTUI/src/pal/linux_backend.cpp")
    lines.append("#  if defined(KTUI_HAS_WAYLAND)\n")
    append_unit("KTUI/src/pal/wayland_backend.cpp")
    lines.append("#  endif\n")
    lines.append("#endif\n")

    return "".join(lines)


SYS_INCLUDE_LINE_RE = re.compile(r'^\s*#\s*include\s*<[^>]+>.*$')
LOCAL_HPP_INCLUDE_RE = re.compile(r'^\s*#\s*include\s*"kernetile\.hpp"\s*$')


def strip_includes_for_module(text: str) -> str:
    """Remove #include <...> and #pragma once / #include "kernetile.hpp" when placing code inside a C++20 module."""
    out: list[str] = []
    for line in text.splitlines(keepends=True):
        if PRAGMA_ONCE_RE.match(line):
            continue
        if SYS_INCLUDE_LINE_RE.match(line):
            continue
        if LOCAL_HPP_INCLUDE_RE.match(line):
            continue
        out.append(line)
    return "".join(out)


def generate_cpp20_module(hpp_text: str, cpp_text: str) -> str:
    """Generate a single-file C++20 module (kernetile.ixx) with an exact line-numbered AI TOC and module :private;."""
    toc_placeholder = "// __KT_AI_TOC_PLACEHOLDER__"
    global_fragment = f"""// ============================================================================
// KerneTile + KTUI Single-File C++20 Module (kernetile.ixx)
// Auto-generated by scripts/amalgamate.py — DO NOT EDIT MANUALLY.
//
// Usage (just ONE file & ONE line in your C++20 code):
//   #include <string>
//   import kernetile;
//
{toc_placeholder}
//
// MSVC quick compile:
//   cl /std:c++20 /O1 /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /interface /c kernetile.ixx
//   cl /std:c++20 /O1 /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 example_module.cpp kernetile.obj /Fe:hello_mod.exe
// ============================================================================
module;

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef _CRT_SECURE_NO_WARNINGS
#    define _CRT_SECURE_NO_WARNINGS
#  endif
#endif

// Standard C / C++20 headers
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <climits>
#include <clocale>
#include <cmath>
#include <concepts>
#include <condition_variable>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cwctype>
#include <deque>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <list>
#include <math.h>
#include <memory>
#include <mutex>
#include <new>
#include <numbers>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#  include <emmintrin.h>
#endif
#if defined(__ARM_NEON) || defined(__aarch64__) || defined(_M_ARM64)
#  include <arm_neon.h>
#endif
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
#  include <intrin.h>
#endif

// Platform headers
#if defined(_WIN32)
#  include <windows.h>
#  include <dwmapi.h>
#  include <ole2.h>
#  include <uiautomation.h>
#  include <dwrite_3.h>
#  include <imm.h>
#  include <shellapi.h>
#  include <shlobj.h>
#  include <shobjidl.h>
#  include <wincodec.h>
#  include <wrl/client.h>
#  if !defined(KERNETILE_PURE_GDI)
#    include <d3d12.h>
#    include <d3d11.h>
#    include <d3d9.h>
#    include <d3dcompiler.h>
#    include <dxgi1_6.h>
#    include <dcomp.h>
#  endif
#  undef min
#  undef max
#  undef DrawText
#  undef CreateWindow
#  undef LoadImage
#elif defined(__EMSCRIPTEN__)
#  include <emscripten.h>
#  include <emscripten/html5.h>
#elif defined(__ANDROID__)
#  include <android/keycodes.h>
#  include <android/log.h>
#  include <android/native_window.h>
#  include <jni.h>
#elif defined(__APPLE__)
#  include <CoreFoundation/CoreFoundation.h>
#  include <CoreGraphics/CoreGraphics.h>
#  include <CoreText/CoreText.h>
#  include <dispatch/dispatch.h>
#  if defined(__OBJC__)
#    include <Cocoa/Cocoa.h>
#    include <Metal/Metal.h>
#    include <QuartzCore/CAMetalLayer.h>
#    include <QuartzCore/QuartzCore.h>
#    include <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#  endif
#else
#  include <dlfcn.h>
#  include <fcntl.h>
#  include <pango/pangocairo.h>
#  include <poll.h>
#  include <unistd.h>
#  if defined(KTUI_HAS_X11)
#    include <X11/Xatom.h>
#    include <X11/Xlib.h>
#    include <X11/Xutil.h>
#    include <X11/cursorfont.h>
#    if defined(KTUI_HAS_XI2)
#      include <X11/extensions/XInput2.h>
#    endif
#    include <X11/keysym.h>
#  endif
// Clean up X11/GLib macro pollution (even if pulled transitively via Cairo/window headers under Wayland)
{X11_MACRO_UNDEFS}#endif

export module kernetile;

export {{
"""

    interface_body = strip_includes_for_module(hpp_text)
    private_banner = (
        "\n} // export\n\n"
        "// ============================================================================\n"
        "// PRIVATE IMPLEMENTATION SECTION (module :private;)\n"
        "// AI / USER NOTE: STOP READING HERE — Everything below is internal C++20\n"
        "// module implementation (~38% of file) and NEVER needs to be read to use KTUI!\n"
        "// ============================================================================\n"
        "module :private;\n\n"
        "#ifndef NANOSVG_CPLUSPLUS\n"
        "#  define NANOSVG_CPLUSPLUS 1\n"
        "#endif\n"
        "#ifndef NANOSVGRAST_CPLUSPLUS\n"
        "#  define NANOSVGRAST_CPLUSPLUS 1\n"
        "#endif\n"
        "#ifndef STBI_NO_EXTERN_C\n"
        "#  define STBI_NO_EXTERN_C 1\n"
        "#endif\n\n"
    )
    private_body = strip_includes_for_module(cpp_text)
    raw_text = global_fragment + interface_body + private_banner + private_body

    # Build an exact line-numbered Table of Contents so AI tools can read just the header
    # or jump straight to any declaration without ever reading implementation code.
    watch_markers = [
        ("export {  (Public API Surface Start)", "export {"),
        ("WindowDesc / Color / Rect / Enums", "// ===== BEGIN KTUI/include/ktui/pal/platform_types.hpp ====="),
        ("Property<T> Reactive Binding", "// ===== BEGIN KTUI/include/ktui/binding/property.hpp ====="),
        ("WindowTitlebar (Opt-in Pin/Theme)", "// ===== BEGIN KTUI/include/ktui/app/window_titlebar.hpp ====="),
        ("Window Class", "// ===== BEGIN KTUI/include/ktui/app/window.hpp ====="),
        ("Application Class", "// ===== BEGIN KTUI/include/ktui/app/application.hpp ====="),
        ("Layouts: Box / VStack / HStack / Grid", "// ===== BEGIN KTUI/include/ktui/widgets/box/box_logic.hpp ====="),
        ("Layouts: Grid & GridItem", "// ===== BEGIN KTUI/include/ktui/widgets/grid/grid_logic.hpp ====="),
        ("Layouts: ScrollView / SplitView / Dock", "// ===== BEGIN KTUI/include/ktui/widgets/scroll_view/scroll_view_logic.hpp ====="),
        ("Controls: Button", "// ===== BEGIN KTUI/include/ktui/widgets/button/button_logic.hpp ====="),
        ("Controls: Text / TextBox / NumberBox", "// ===== BEGIN KTUI/include/ktui/widgets/text/text_logic.hpp ====="),
        ("Controls: NavigationView", "// ===== BEGIN KTUI/include/ktui/widgets/navigation_view/navigation_view_logic.hpp ====="),
        ("Controls: SettingsCard / Expander", "// ===== BEGIN KTUI/include/ktui/widgets/settings_card/settings_card_logic.hpp ====="),
        ("Controls: Pivot / TabView / TreeView", "// ===== BEGIN KTUI/include/ktui/widgets/tab_view/tab_view_logic.hpp ====="),
        ("Controls: Pivot (Fluent 2 Underline Tabs)", "// ===== BEGIN KTUI/include/ktui/widgets/pivot/pivot_logic.hpp ====="),
        ("Dialogs: ContentDialog / FileDialog", "// ===== BEGIN KTUI/include/ktui/widgets/content_dialog/content_dialog_logic.hpp ====="),
        ("Dialogs: Native FileDialog", "// ===== BEGIN KTUI/include/ktui/pal/file_dialog.hpp ====="),
        ("Media: Image (PNG/JPG/BMP/GIF) & Svg", "// ===== BEGIN KTUI/include/ktui/widgets/image/image_logic.hpp ====="),
        ("module :private;  (STOP READING HERE)", "module :private;"),
    ]
    raw_lines = raw_text.splitlines()
    found: list[tuple[str, int]] = []
    for label, marker in watch_markers:
        for idx, line in enumerate(raw_lines, start=1):
            if line.strip() == marker:
                found.append((label, idx))
                break

    found.sort(key=lambda item: item[1])
    toc_header = [
        "// AI / TOKEN-SAVER NOTICE:",
        "//   Prefer reading skills/ktui/SKILL.md instead of scanning this file.",
        "//   If inspecting declarations here, NEVER read past `module :private;`.",
        "//",
        "// TABLE OF CONTENTS (Exact Line Numbers):",
    ]
    # Account for replacing the 1 placeholder line with len(toc_lines) lines
    shift = len(toc_header) + len(found) - 1
    toc_lines = toc_header + [f"//   Line {ln + shift:>6d} : {lbl}" for lbl, ln in found]
    return raw_text.replace(toc_placeholder, "\n".join(toc_lines), 1)


EXAMPLE_MODULE_CPP = """#include <string>
import kernetile;

int main() {
    ktui::Application app;
    ktui::WindowDesc desc;
    desc.title = "KerneTile KTUI C++20 Module Demo";
    desc.size = {520.0f, 320.0f};
    auto win = app.create_window(desc);
    if (!win) return 1;

    ktui::Property<std::string> status{"一行 import kernetile; 零头文件解析开销！"};
    int clicks = 0;

    win->set_content(ktui::Box {
        ktui::VStack {
            ktui::Text("Hello, C++20 Module!")
                .font_size(22.0f)
                .font_weight(ktui::FontWeight::SemiBold),
            ktui::Text()
                .font_size(13.0f)
                .bind(&ktui::RenderText::set_text, status),
            ktui::Button("点我计数")
                .variant(ktui::ButtonVariant::Accent)
                .on_click([&]() {
                    clicks++;
                    status.set("已点击 " + std::to_string(clicks) + " 次 — import kernetile; 编译成功！");
                })
        }
        .align_items(ktui::AlignItems::Center)
        .spacing(14.0f)
    }.padding(24.0f));

    win->show();
    return app.run();
}
"""


EXAMPLE_HELLO_CPP = """#include "kernetile.hpp"

int main() {
    ktui::Application app;
    ktui::WindowDesc desc;
    desc.title = "KerneTile KTUI Single-File Demo";
    desc.size = {520.0f, 320.0f};
    auto win = app.create_window(desc);
    if (!win) return 1;

    ktui::Property<std::string> status{"点击下方按钮体验单文件版 KerneTile + KTUI"};
    int clicks = 0;

    win->set_content(ktui::Box {
        ktui::VStack {
            ktui::Text("Hello, KerneTile & KTUI!")
                .font_size(22.0f)
                .font_weight(ktui::FontWeight::SemiBold),
            ktui::Text()
                .font_size(13.0f)
                .bind(&ktui::RenderText::set_text, status),
            ktui::Button("点我计数")
                .variant(ktui::ButtonVariant::Accent)
                .on_click([&]() {
                    clicks++;
                    status.set("已点击 " + std::to_string(clicks) + " 次 — 零配置单文件构建成功！");
                })
        }
        .align_items(ktui::AlignItems::Center)
        .spacing(14.0f)
    }.padding(24.0f));

    win->show();
    return app.run();
}
"""

README_MD = """# KerneTile + KTUI Single-File Distribution

提供两种极简接入方式，无需 CMake 子工程，按需任选其一：

## 方式一：C++20 单文件模块（推荐，仅 1 个文件 `kernetile.ixx`，增量编译极快）

把 `kernetile.ixx` 拖进 Visual Studio 2022/2026（C++20）项目，业务代码只需一行 `import kernetile;`：

- **MSVC 命令行编译（D3D12 版）**：
  ```powershell
  cl /std:c++20 /O2 /utf-8 /EHsc /bigobj /interface /c kernetile.ixx
  cl /std:c++20 /O2 /utf-8 /EHsc example_module.cpp kernetile.obj /Fe:hello_mod.exe
  ```
- **MSVC 命令行编译（纯 GDI 极致低内存版，零 D3D12/DXGI）**：
  ```powershell
  cl /std:c++20 /O2 /utf-8 /EHsc /DKERNETILE_PURE_GDI=1 /bigobj /interface /c kernetile.ixx
  cl /std:c++20 /O2 /utf-8 /EHsc example_module.cpp kernetile.obj /Fe:hello_mod_gdi.exe
  ```

## 方式二：传统双文件版（`kernetile.hpp` + `kernetile.cpp`，100% 兼容任意 C++20 构建系统）

- **默认 D3D12 硬件加速版**（`kernetile.cpp` 内置 `#pragma comment(lib, ...)` 自动链接系统库）：
  ```powershell
  cl /std:c++20 /O2 /utf-8 /EHsc /bigobj example_hello.cpp kernetile.cpp /Fe:hello.exe
  ```
- **Windows 纯 GDI 极致低内存版**：
  ```powershell
  cl /std:c++20 /O2 /utf-8 /EHsc /bigobj /DKERNETILE_PURE_GDI=1 example_hello.cpp kernetile.cpp /Fe:hello_gdi.exe
  ```
- **macOS 版 (Apple Silicon arm64 / Intel x86_64，Cocoa + CoreText + Metal)**：
  ```bash
  clang++ -std=c++20 -O2 -fno-exceptions -fno-rtti -c example_hello.cpp -o example_hello.o
  clang++ -std=c++20 -O2 -fno-exceptions -fno-rtti -x objective-c++ -fobjc-arc -c kernetile.cpp -o kernetile.o
  clang++ example_hello.o kernetile.o -framework Cocoa -framework QuartzCore -framework CoreText -framework CoreGraphics -framework CoreFoundation -framework Metal -weak_framework UniformTypeIdentifiers -o hello_macos
  ```
- **Linux 版（X11 / XWayland + PangoCairo，需安装 `libpango1.0-dev libcairo2-dev libx11-dev libxi-dev`）**：
  ```bash
  clang++ -std=c++20 -O2 -DNDEBUG -fno-exceptions -fno-rtti -DKTUI_HAS_X11=1 -DKTUI_HAS_XI2=1 \
    example_hello.cpp kernetile.cpp \
    $(pkg-config --cflags --libs pangocairo pango cairo) \
    -lX11 -lXi -lpthread -lm -ldl -o hello_linux
  ```
  如使用 C++20 模块 `kernetile.ixx`：
  ```bash
  clang++ -std=c++20 -O2 -DNDEBUG -DKTUI_HAS_X11=1 $(pkg-config --cflags pangocairo) -x c++-module --precompile kernetile.ixx -o kernetile.pcm
  clang++ -std=c++20 -O2 -DNDEBUG -c kernetile.pcm -o kernetile.o
  clang++ -std=c++20 -O2 -DNDEBUG -fmodule-file=kernetile=kernetile.pcm example_module.cpp kernetile.o $(pkg-config --libs pangocairo) -lX11 -lpthread -lm -ldl -o hello_mod_linux
  ```

## 可选编译宏
- `-DKERNETILE_PURE_GDI=1`：Windows 纯 GDI + CPU 瓦片光栅模式（不依赖 D3D12/DXGI）
- `-DKTUI_HAS_X11=1` / `-DKTUI_HAS_XI2=1`：Linux 启用 X11/XWayland 窗口后端与 XInput2 触控支持
- `-DKTUI_ENABLE_SYSTEM_TRAY=1`：启用可选原生系统托盘模块
- `-DKTUI_ENABLE_RICH_CLIPBOARD=1`：启用可选剪贴板图像/文件模块
- `-DKTUI_ENABLE_INSPECTOR=1`：**仅 Debug 模式生效**（Release/`NDEBUG` 下自动彻底剥离，零体积开销），启用内置 `F12` DevTools 控件树与脏瓦片热力淡出图
"""


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate KerneTile + KTUI single-file amalgamation")
    parser.add_argument("--out", default="dist/amalgamation", help="Output directory")
    parser.add_argument("--core-dir", default=None, help="Path to KerneTile-Core root directory")
    args = parser.parse_args()

    core_root = resolve_core_root(args.core_dir)

    out_dir = Path(args.out)
    if not out_dir.is_absolute():
        out_dir = ROOT / out_dir
    out_dir.mkdir(parents=True, exist_ok=True)

    hpp_text, pub_visited = generate_public_header(core_root)
    cpp_text = generate_implementation_cpp(pub_visited, core_root)
    ixx_text = generate_cpp20_module(hpp_text, cpp_text)

    hpp_path = out_dir / "kernetile.hpp"
    cpp_path = out_dir / "kernetile.cpp"
    ixx_path = out_dir / "kernetile.ixx"
    ex_path = out_dir / "example_hello.cpp"
    ex_mod_path = out_dir / "example_module.cpp"
    readme_path = out_dir / "README.md"

    hpp_path.write_text(hpp_text, encoding="utf-8", newline="\n")
    cpp_path.write_text(cpp_text, encoding="utf-8", newline="\n")
    ixx_path.write_text(ixx_text, encoding="utf-8", newline="\n")
    ex_path.write_text(EXAMPLE_HELLO_CPP, encoding="utf-8", newline="\n")
    ex_mod_path.write_text(EXAMPLE_MODULE_CPP, encoding="utf-8", newline="\n")
    readme_path.write_text(README_MD, encoding="utf-8", newline="\n")

    print(f"Generated {hpp_path} ({hpp_path.stat().st_size / 1024:.1f} KB, {len(pub_visited)} headers)")
    print(f"Generated {cpp_path} ({cpp_path.stat().st_size / 1024:.1f} KB)")
    print(f"Generated {ixx_path} ({ixx_path.stat().st_size / 1024:.1f} KB)")
    print(f"Generated {ex_path}")
    print(f"Generated {ex_mod_path}")
    print(f"Generated {readme_path}")


if __name__ == "__main__":
    main()
