---
name: ktui
description: Complete self-contained guide for building lightweight, high-craft Microsoft WinUI 3 / Fluent 2 C++20 desktop, Web (WebGPU/Canvas), and Android GUIs with KerneTile & KTUI v2.3 (`import kernetile;` or `kernetile.hpp` + `kernetile.cpp`). Covers SwiftUI / Flutter-style Fluent Chaining DSL, v2.3 3-layer Data/Style/Logic separation & pluggable styles (`StyleRegistry` / `StyleScopeGuard` / `.style<T>()`), `State<T>` / `Derived<T>` reactive bindings, G2 squircle corners, IGN dithering, fractional-DPI pixel snapping, stem darkening, floating popup backdrop blur, full touch ergonomics, F12 Debug DevTools, Hybrid CRT binary/RAM minimization flags, and full widget catalog.
---

# KerneTile & KTUI Development Skill

> **TOKEN-SAVER RULE FOR AI AGENTS**:
> **Do NOT read the entire `kernetile.ixx` or `kernetile.hpp`** (~70,000 lines / 2.9 MB). Everything required to choose, design, lay out, bind, and compile full applications with the **SwiftUI / Flutter Fluent Chaining DSL** is already documented below.
> Only if you need an obscure sub-field not listed below, read **lines 1–160** of `kernetile.ixx` (the generated Table of Contents) to jump to its declaration, and **NEVER read past `module :private;`**.

- **Repository**: https://github.com/Laster-dev/KerneTile
- **Developer Manual (VitePress)**: https://laster-dev.github.io/KerneTile/docs/
- **Online Web Gallery**: https://laster-dev.github.io/KerneTile/
- **Releases**: https://github.com/Laster-dev/KerneTile/releases

---

## 0. Quick Download (One-Command SDK Setup)

Before writing code in a new project, fetch the latest SDK files directly into the workspace:

### Option A: Single-File C++20 Module (`kernetile.ixx` — Recommended)

- **Windows (PowerShell)**:
  ```powershell
  curl.exe -fsSL -o kernetile.ixx https://github.com/Laster-dev/KerneTile/releases/latest/download/kernetile.ixx
  ```
- **Linux / macOS / Git Bash**:
  ```bash
  curl -fsSL -o kernetile.ixx https://github.com/Laster-dev/KerneTile/releases/latest/download/kernetile.ixx
  ```

### Option B: Dual-File (`kernetile.hpp` + `kernetile.cpp`)

- **Windows (PowerShell)**:
  ```powershell
  curl.exe -fsSL -o kernetile-hpp-cpp.zip https://github.com/Laster-dev/KerneTile/releases/latest/download/kernetile-hpp-cpp.zip && tar -xf kernetile-hpp-cpp.zip && del kernetile-hpp-cpp.zip
  ```
- **Linux / macOS / Git Bash**:
  ```bash
  curl -fsSL -o kernetile-hpp-cpp.zip https://github.com/Laster-dev/KerneTile/releases/latest/download/kernetile-hpp-cpp.zip && unzip -o kernetile-hpp-cpp.zip && rm kernetile-hpp-cpp.zip
  ```

> For the rolling `main` build, replace `releases/latest/download` with `releases/download/latest`.

---

## 1. Hard Rules (Strict Compiler & Runtime Safety)

1. **SwiftUI / Flutter-Style Fluent Chaining DSL (Arbitrary Property Order)**:
   - Every widget puts its single most essential argument in the constructor (e.g. `Text("Hello")`, `Button("Save")`, `Checkbox("Enable")`); containers take children directly inside `{ ... }` (`VStack { child1, child2 }`, `Box { child }`, `ScrollView { body }`).
   - All remaining properties (`.spacing(12.0f)`, `.variant(ButtonVariant::Accent)`, `.padding(16.0f)`) and reactive bindings (`.bind(...)`, `.bind_two_way(...)`) are chained in **arbitrary order** using `&` / `&&` ref-qualified zero-copy setters before implicit conversion to `WidgetPtr`.
   - Plain non-widget configuration descriptors (`WindowDesc`, `OverlayEntry`, `FileDialogOptions`) remain regular aggregate/data structs.
2. **Zero Exceptions & Zero RTTI**:
   - Do **not** use `try`, `catch`, `throw`, or `dynamic_cast`. Check pointers/booleans directly. This keeps binaries compilable with `/EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0`.
3. **Include Order with C++20 Modules**:
   - Put any standard headers (`#include <string>`, `<cmath>`, `<vector>`, etc.) **before** `import kernetile;`:
     ```cpp
     #include <string>
     #include <vector>
     import kernetile;
     ```
4. **Windows Encoding**:
   - Always pass `/utf-8` on MSVC when source code contains Chinese or Unicode text.
5. **Reactive Binding Lifetime Safety (`State<T>` vs Raw `Property<T>` — CRITICAL)**:
   - `.bind(..., Property<T>&)` and `.bind_two_way(Property<T>&)` only hold a raw pointer + `weak_ptr<bool>` alive token (`Property<T>&&` rvalues are `= delete` at compile time).
   - **NEVER** bind to a stack-local `Property<T>` inside a page-builder function, and **NEVER** dereference `*ptr` on a `std::shared_ptr<Property<T>>` (e.g. `.bind(&RenderInfoBar::set_is_closable, *sp)`): the `Property` dies on scope exit and the binding silently becomes a dead no-op (printing a Debug `stderr` warning at mount time).
   - **Rule**: Use **`ktui::State<T>`** for all function/component-local state (`State<bool> open{true}; ... .bind_two_way(open)` — copied safely by value, impossible to `*` dereference), or pass `std::shared_ptr<Property<T>>` directly without `*`. For multi-dependency computed state, use **`ktui::computed([&]{ ... }, dep1, dep2)`** returning `Derived<T>` (inherits `State<T>`, memoized, auto-unsubscribes). Reserve plain `Property<T>` strictly for `AppState` / `ViewModel` structs outliving the `Window`.
   - **Namespace Discipline**: Prefer explicit `ktui::` prefixes (matches `amalgamate.py` examples and avoids collisions with `<windows.h>` macros/symbols).
   - **Default-Arg Setters**: Setters with a 2nd default parameter (`set_value(float, bool animate = true)`, `set_pane_open(bool, bool animate = true)`, `set_selected_index(int, bool notify = false)`) have 2-arg function pointer types and cannot bind via `&RenderT::set_xxx`; use the lambda applier `.bind(state, [](RenderT& n, T v) { n.set_xxx(v, false); })`.
   - **Input Controls**: Use `.bind_two_way(state)` (not one-way `.bind(...)`) on interactive inputs (`ToggleSwitch`, `Checkbox`, `Slider`, `TextBox`, `ComboBox`, etc.) so user edits flow back to `state`.
6. **Safe Widget / Child Mutation During Events**:
   - Never destroy a `RenderBox` inside its own `on_click` / `on_drop` if trailing hooks (like `on_drag_end`) will still touch it; drive UI updates via `ktui::State<T>` / `ktui::Property<T>` bindings or rebuild inside `on_drag_end`.
7. **Titlebar Cleanliness (STRICT)**:
   - Custom titlebars (`WindowDesc::custom_titlebar = true`) MUST stay clean: **Icon + Title + Minimize + Maximize + Close** only.
   - **NEVER** call `win->titlebar().set_pin_button_visible(true)` or `set_theme_button_visible(true)` by default. Put Theme & Always-on-Top switches inside the `"__settings__"` page instead.

---

## 2. High-Craft 2D Fluent UI Layout & Visual Hierarchy Rules (CRITICAL)

AI-generated desktop UIs often look amateurish because controls stretch across huge windows, keypads mix boxed and unboxed buttons, and all text has equal visual weight. **Strictly enforce these 2D layout and visual design laws:**

### A. Anti-Bloat & Window Sizing Discipline

1. **Compact Viewport Proportions**:
   - Compact utilities (calculator, converter, timer, launcher): `~440–780px` width, `min_size = {360, 500}` (or `{660, 540}` with split drawer).
   - Dashboards / IDEs / Multi-pane editors: `~960–1280px` width. Never leave mostly empty whitespace around tiny controls.
2. **Visual Surface Restraint (Fluent 2 Layering)**:
   - Use **at most 2 nested visual surfaces** (`Window Mica Base` -> `Card` -> `Controls`). Do **not** wrap buttons inside bordered cards inside another bordered container.
   - Memory / toolbars (`MC / MR / M+`) use borderless `ButtonVariant::Subtle` (`corner_radius = 4.0f`).
   - Primary execute action (`=`, Save, Run) uses **1** `ButtonVariant::Accent`; numeric/primary grid uses `ButtonVariant::Standard`.

### B. 2D Spacing, Typography & Clipping Safety

1. **Consistent Spacing Scale (`4 / 8 / 12 / 16 / 24 px`)**:
   - Dense keypad/matrix: `4–6px` gap; form rows: `8–12px`; cards: `padding = EdgeInsets(14.0f, 16.0f)`, `corner_radius = 8.0f`; outer page: `EdgeInsets(20.0f, 24.0f)`.
2. **Typography Hierarchy**:
   - Hero readout / metric: `32–44px` Bold; Page title: `20–24px` SemiBold; Card header: `14–16px` SemiBold; Body: `13–14px` Regular; Muted caption/formula: `12px`, `ThemeContext::current().colors.text_secondary`.
3. **Prevent Text Wrapping & Clipping Bugs**:
   - Give toolbar buttons sufficient horizontal padding (`EdgeInsets(6.0f, 12.0f)`) and avoid squishing `HStack` items without `Spacer()`.
   - Never hardcode a tight `.height` (like `height = 36.0f`) on a `Box` containing `font_size >= 28.0f` text (`Box` clips content by default) — omit `.height` or leave at least `font_size * 1.45f`.
4. **Navigation vs Tabs vs Segment Discipline (WinUI 3)**:
   - Use **`Pivot`** (borderless underline tabs) for local panel headers (`[ 历史记录 | 内存 ]`, `[ 日期差值 | 加减天数 ]`) — **NEVER** use boxed `SegmentedControl` for panel headers!
   - Reserve **`SegmentedControl`** strictly for compact form/card discrete toggles (e.g., `浅色 / 深色`, `列表 / 网格`).

---

## 3. Microsoft WinUI 3 App Shell & Settings Conventions

Unless the user asks for a bare single-widget demo, structure every desktop application to match **Microsoft WinUI 3 / Fluent 2** standards:

1. **Shell & Material**:
   - Use `NavigationView` with `NavigationPaneDisplayMode::Auto` (or `LeftCompact` for canvas/editor tools), `.is_back_button_visible(true)`, and **`.is_settings_visible(true)`**.
   - Keep `WindowBackdrop::Mica` enabled (default) and group sections into `Box { child }.theme_card(true).corner_radius(8.0f).padding(16.0f)` or `SettingsCard("Header")`.
   - Set a crisp titlebar icon symbol: `win->titlebar().set_icon_text("❖");`.
2. **Mandatory Settings Route (`page_id == "__settings__"`)**:
   Whenever `NavigationView` is used, **always implement `"__settings__"`** inside `ScrollView` using `SettingsCard` and `SettingsExpander`:
   - **外观与材质 (Appearance & Backdrop)**: Theme (`ToggleSwitch` -> `app.set_theme(...)`), Backdrop (`ComboBox` -> `win->set_backdrop(...)`)
   - **窗口行为 (Window Behavior)**: Always on Top (`ToggleSwitch` -> `win->set_always_on_top(on)`), Titlebar shortcuts (`ToggleSwitch` -> `win->titlebar().set_pin_button_visible(on)` / `set_theme_button_visible(on)`)
   - **关于本应用 (About)** (`SettingsExpander`): version, `"由 KerneTile & KTUI 强力驱动"`, shortcuts.
3. **Unified Desktop / Web / Android Shell & Touch Ergonomics**:
   - **No separate mobile shell**: Android and narrow Web viewports use the **exact same `NavigationView` desktop layout** with `desc.custom_titlebar = false` (no titlebar on mobile/Web). `NavigationView` automatically collapses into a `LeftMinimal` overlay drawer on narrow viewports, and `HStack` / `SettingsCard` auto-reflow to prevent overflow.
   - **Built-in Touch Ergonomics**: Interactive controls expand touch hit zones to >=44px (`hit_test_touch`); 480ms stationary touch long-press synthesizes secondary click / context menus; `ScrollView` / `VirtualList` / `DataGrid` / `TreeView` / `ComboBox` / `TextArea` support **mid-fling touch interruption** (immediate stop & continue drag without waiting for inertia to finish) and 24px touch scrollbar scrubbing; `TextBox` & `TextArea` include **anti-jump click/selection logic** (distance-checked multi-click + 3.5px drag slop) and **teardrop touch selection/caret handles** rendered in a top-level passthrough overlay.
4. **Built-in Rendering Polish, Popups & Diagnostics**:
   - **High-Craft Defaults**: G2 continuous squircle corners, IGN gradient dithering (`dithering_enabled`), fractional-DPI physical pixel snapping (`pixel_snapping_enabled`), stem darkening / font gamma (`font_gamma_enabled`), and heavy backdrop blur for floating popups (`MenuFlyout` / `ContentDialog` / `ComboBox`) are enabled out of the box (acrylic micro-grain defaults to `false`).
   - **F12 UI Inspector (Debug-Only, 0 bytes in Release)**: Press `F12` in Debug builds to open the live KTUI DevTools window (`Shift+F12` toggles 16x16 dirty-tile heatmap), or call `win->set_inspector_enabled(true)`.
   - **Zero-Overhead Logging**: Use `KT_LOG_INFO` / `KT_LOG_WARN` / `KT_LOG_ERR` (`#include <kernetile/core/log.hpp>`); compiled out completely in Release unless `-DKERNETILE_ENABLE_LOGS` is defined.

---

## 4. Binary Size & Memory Minimization ("把内存和磁盘还给用户")

KerneTile + KTUI achieves **~500–710 KB** single-file Windows executables with **zero VC++ Redistributable dependencies** and ultra-low RAM usage (Pure-GDI). Unused widgets and unused fluent property setters are automatically dead-stripped (DCE) by `/GL /Gy /Gw` + `/LTCG /OPT:REF` (or Clang-CL `-Oz -flto -ffunction-sections`). Moreover, the zero-wrapper `FluentMixin` binding system allocates **zero binding heap storage** when `.bind()` / `.bind_two_way()` is not called.

> **CRITICAL MSVC PITFALLS**:
> 1. **Avoid pure static `/MT` bloat**: Passing plain `cl ... main.cpp kernetile.obj` embeds all of `libucrt.lib` (~350–450 KB)! **Always use Hybrid CRT** (`/MT` + `/NODEFAULTLIB:libucrt.lib ucrt.lib`), statically linking `libvcruntime`/`libcpmt` while calling Windows 10/11 OS `ucrtbase.dll`.
> 2. **`kernetile.ixx` under `/O2` needs `/bigobj`**: When compiling the C++20 module `kernetile.ixx` with `/O2` or Debug flags on MSVC (instead of `/O1 /GL` size mode), pass `/bigobj` to avoid COFF section limit `fatal error C1128`.

### A. Build Profiles (MSVC, Clang-CL & Linux)

- **Smallest Single-File Module (`kernetile.ixx`) — MSVC D3D12 + Hybrid CRT (~530–650 KB)**:
  ```powershell
  cl /nologo /std:c++20 /O1 /Ob1 /GL /GF /Gy /Gw /GS- /Zc:inline /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 /interface /c kernetile.ixx
  cl /nologo /std:c++20 /O1 /Ob1 /GL /GF /Gy /Gw /GS- /Zc:inline /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 main.cpp kernetile.obj /Fe:app.exe /link /LTCG /OPT:REF /OPT:ICF=5 /INCREMENTAL:NO /NODEFAULTLIB:libucrt.lib ucrt.lib
  ```

- **Ultra-Low-RAM Pure-GDI Mode (~8.2 MB RAM, ~500–590 KB, zero `d3d12.dll`/`dxgi.dll`)**:
  ```powershell
  cl /nologo /std:c++20 /O1 /Ob1 /GL /GF /Gy /Gw /GS- /Zc:inline /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 /DKERNETILE_PURE_GDI=1 /interface /c kernetile.ixx
  cl /nologo /std:c++20 /O1 /Ob1 /GL /GF /Gy /Gw /GS- /Zc:inline /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 main.cpp kernetile.obj /Fe:app_gdi.exe /link /LTCG /OPT:REF /OPT:ICF=5 /INCREMENTAL:NO /NODEFAULTLIB:libucrt.lib ucrt.lib
  ```

- **Dual-File (`kernetile.hpp` + `kernetile.cpp`) Equivalent**:
  ```powershell
  cl /nologo /std:c++20 /O1 /Ob1 /GL /GF /Gy /Gw /GS- /Zc:inline /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 main.cpp kernetile.cpp /Fe:app.exe /link /LTCG /OPT:REF /OPT:ICF=5 /INCREMENTAL:NO /NODEFAULTLIB:libucrt.lib ucrt.lib
  ```

- **Standard MSVC `/O2` Development Build (`kernetile.ixx`, requires `/bigobj`)**:
  ```powershell
  cl /nologo /std:c++20 /O2 /utf-8 /EHsc /bigobj /interface /c kernetile.ixx
  cl /nologo /std:c++20 /O2 /utf-8 /EHsc main.cpp kernetile.obj /Fe:app.exe
  ```

- **Clang-CL Extreme Size Mode (~420–520 KB, with Dual-File `kernetile.cpp`)**:
  ```powershell
  clang-cl /nologo /std:c++20 /MT /GS- /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 -Oz -flto -ffunction-sections -fdata-sections -fmerge-all-constants -fno-asynchronous-unwind-tables -fno-unwind-tables main.cpp kernetile.cpp /Fe:app.exe /link /OPT:REF /OPT:ICF /INCREMENTAL:NO /NODEFAULTLIB:libucrt.lib ucrt.lib
  ```

- **Linux (Clang + LLD)**:
  ```bash
  clang++ -std=c++20 -Oz -flto=thin -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections main.cpp kernetile.cpp -o app -Wl,--gc-sections -Wl,--icf=all -s $(pkg-config --cflags --libs pangocairo) -lX11 -lXi -lpthread -ldl
  ```

- **Web (Emscripten + WebGPU / Canvas 2D Fallback)**:
  - Repo ships `scripts/build_web.bat` and `scripts/run_web.bat` (auto-builds single-file `ktui_gallery-web.html` and serves over local HTTP).

### B. User-Code Size & Memory Discipline

1. **Avoid `<iostream>`, `<sstream>`, `<regex>`, `<filesystem>`**: `<iostream>` + `<regex>` alone inflate binaries by **+200–400 KB**. Use `<cstdio>` (`std::snprintf`), `<string>`, `<string_view>`, `<charconv>`, `<cmath>`.
2. **Avoid heavy `std::variant` / deep template instantiations** in UI pages; drive state through `ktui::Property<T>` bindings.
3. **Never ship `/MT` without `/NODEFAULTLIB:libucrt.lib ucrt.lib`** on MSVC Release builds unless targeting pre-Win10 systems.
4. **Optional OS modules stay OFF by default**: Only define `-DKTUI_ENABLE_SYSTEM_TRAY=1` or `-DKTUI_ENABLE_RICH_CLIPBOARD=1` when using `SystemTray` or `Clipboard::set_image / get_files`.
5. **Large Images/GIFs**: `ImageBuffer::load_file(path, max_dim)` caps GIF memory at 48 MB and downscales huge bitmaps automatically (default `max_dim = 2048`).

---

## 5. High-Craft WinUI 3 App Template (`NavigationView` + `Pivot` + Settings)

```cpp
#include <string>
import kernetile; // or #include "kernetile.hpp"

int main() {
    ktui::Application app;
    ktui::WindowDesc desc;
    desc.title = "My WinUI 3 App";
    desc.size = {880.0f, 620.0f};
    desc.min_size = {520.0f, 420.0f};

    auto win = app.create_window(desc);
    if (!win) return 1;

    win->titlebar().set_icon_text("❖");

    ktui::State<std::string> nav_selected{"home"};
    ktui::State<int> sub_tab{0};
    ktui::State<bool> is_dark{true};
    ktui::State<bool> always_on_top{false};
    ktui::State<int> backdrop_idx{0}; // 0=Mica, 1=MicaAlt, 2=None

    auto build_settings_page = [&]() -> ktui::WidgetPtr {
        return ktui::ScrollView {
            ktui::Box {
                ktui::VStack {
                    ktui::Text("设置")
                        .font_size(22.0f)
                        .font_weight(ktui::FontWeight::SemiBold),
                    ktui::SettingsCard("应用主题")
                        .description("在浅色与深色 Fluent 2 主题之间即时切换（带波纹过渡）")
                        .child(
                            ktui::ToggleSwitch("深色模式")
                                .checked(is_dark.get())
                                .on_change([&](bool dark) {
                                    app.set_theme(dark ? ktui::Theme::dark() : ktui::Theme::light());
                                })
                                .bind_two_way(is_dark)
                        ),
                    ktui::SettingsCard("窗口背景材质")
                        .description("调整 Windows 11 原生云母 (Mica) 与纯色背景效果")
                        .child(
                            ktui::ComboBox {
                                ktui::ComboBoxItem("Mica 云母"),
                                ktui::ComboBoxItem("MicaAlt 深层云母"),
                                ktui::ComboBoxItem("纯色背景")
                            }
                            .selected_index(backdrop_idx.get())
                            .width(160.0f)
                            .on_change([&](int idx, const std::string&) {
                                static constexpr ktui::WindowBackdrop kMap[] = {
                                    ktui::WindowBackdrop::Mica,
                                    ktui::WindowBackdrop::MicaAlt,
                                    ktui::WindowBackdrop::None
                                };
                                if (idx >= 0 && idx < 3) win->set_backdrop(kMap[idx]);
                            })
                            .bind_two_way(backdrop_idx)
                        ),
                    ktui::SettingsCard("窗口置顶")
                        .description("使应用窗口始终保持在其他窗口最前方")
                        .child(
                            ktui::ToggleSwitch()
                                .checked(always_on_top.get())
                                .on_change([&](bool on) { win->set_always_on_top(on); })
                                .bind_two_way(always_on_top)
                        ),
                    ktui::SettingsExpander("关于本应用")
                        .description("v2.3.0 — 由 KerneTile & KTUI (C++20) 强力驱动")
                        .expanded(true)
                        .items({
                            ktui::SettingsCard("极致轻量引擎")
                                .description("零外部依赖 / 16x16 Tile 光栅管线 / 支持 D3D12 与 Pure-GDI")
                                .is_nested(true)
                        })
                }
                .align_items(ktui::AlignItems::Stretch)
                .spacing(12.0f)
            }.padding(20.0f, 28.0f)
        };
    };

    win->set_content(ktui::NavigationView()
        .menu_items({
            ktui::NavigationViewItem("home", "主页", ktui::NavigationIcon::Home)
        })
        .selected_id("home")
        .pane_title("My App")
        .is_back_button_visible(true)
        .is_settings_visible(true)
        .page_builder([&](const std::string& id) -> ktui::WidgetPtr {
            if (id == "__settings__") return build_settings_page();
            return ktui::ScrollView {
                ktui::Box {
                    ktui::VStack {
                        ktui::HStack {
                            ktui::Text("主页")
                                .font_size(22.0f)
                                .font_weight(ktui::FontWeight::SemiBold),
                            ktui::Spacer(),
                            ktui::Pivot {
                                ktui::PivotItem("概览"),
                                ktui::PivotItem("活动记录")
                            }.bind_two_way(sub_tab)
                        }.align_items(ktui::AlignItems::Center),
                        ktui::Box {
                            ktui::Text("在此构建具备清晰视觉层级的 2D Fluent 界面。")
                                .font_size(14.0f)
                        }
                        .theme_card(true)
                        .corner_radius(8.0f)
                        .padding(16.0f, 20.0f)
                    }
                    .align_items(ktui::AlignItems::Stretch)
                    .spacing(14.0f)
                }.padding(20.0f, 28.0f)
            };
        })
        .bind_two_way(nav_selected));

    win->show();
    return app.run();
}
```

---

## 6. Widget Catalog & Scenario Selection Playbook ("什么场景该用什么控件")

Always pick the idiomatic WinUI 3 / Fluent 2 widget for the interaction instead of forcing generic buttons or bordered boxes:

> **Core vs. `KTUI-Extras` Scope Note**: Items marked `[KTUI-Extras]` live in the sibling [KTUI-Extras](https://github.com/Laster-dev/KTUI-Extras) repository and are **not** bundled inside single-file `kernetile.ixx` / `kernetile.hpp`. All unmarked widgets below are built directly into core KTUI (`kernetile.ixx`).

### 6.1 导航与视图切换 (Navigation & Tabs — Do NOT Mix Up!)

| 场景 | 正确控件 | 为什么 / 注意事项 |
| :--- | :--- | :--- |
| 应用主侧边栏 / 顶部主导航 + 自动设置页 | `NavigationView` | 支持响应式折叠、返回栈与固定 `"__settings__"` 入口 |
| 局部面板 / 侧栏头部切换（计算器 `[历史记录 \| 内存]`、`[差值 \| 加减天数]`） | **`Pivot`** | **WinUI 3 无边框下划线页签**，自然贴合文字宽 + 主题色滑动下划线，可只作头部或配 `.content_builder` |
| 设置项/卡片/工具条内的紧凑互斥开关（`浅色 \| 深色`、`列表 \| 网格`） | `SegmentedControl` | 轻量凹槽 + 悬浮卡片滑块，只适合 2~4 个短名词枚举，不要当页签头部 |
| 多文档 / 浏览器 / 终端可关闭与可新建标签 | `TabView` | 支持标签融底、`×` 关闭与 `+` 新建 |
| 文件夹 / 层级路径导航 | `BreadcrumbBar` | 点击路径节点跳回并支持同级下拉 |
| 多页卡片轮播 / 图库 / 新手引导分页 | `FlipView` + `PipsPager` `[KTUI-Extras]` | 左右翻页与圆点分页器 |
| 桌面级传统菜单栏 / 紧凑操作工具栏 | `MenuBar` / `CommandBar` | 标准文件/编辑顶栏用 `MenuBar`，图标操作栏用 `CommandBar`（自动溢出折叠） |

### 6.2 布局容器 (Layout & Structure)

| 场景 | 正确控件 | 说明 |
| :--- | :--- | :--- |
| 垂直/水平线性排布 | `VStack` / `HStack` | 配合 `Expanded`、`Flexible`、`Spacer`、`AlignItems`；容器直接 `{ child1, child2 }` |
| 等分键位矩阵 / 多列表格布局（计算器键盘、仪表盘卡片） | `Grid` / `ResponsiveGrid` + `GridItem` | 支持固定列数、列权重 `column_weights`、跨列 `column_span` 与自适应 `min_item_width` |
| 自动换行标签云 / 紧凑筛选器列表 | `Wrap` | 超出宽度自动换行 |
| 圆角背景卡片 / 描边 / 阴影 / 剪裁容器 | `Box` | `.theme_card(true)` 自动适配深浅色 Fluent 卡片材质；可选 `directional_rim`、`inset_shadow`、`tactile_press`、`concentric_inner`、`acrylic_grain`；注意 `clip_content` 默认开启 |
| 图层叠加 / 悬浮角标 / 绝对定位 | `ZStack` + `Positioned` | 背景层与悬浮控件叠加 |
| 内边距 / 居中 / 对齐 / 宽高比 / 显隐 / 分割线 | `Padding`, `Center`, `Align`, `AspectRatio`, `Visibility`, `Divider` | `Align` 仅在父级 Tight 约束下扩展，不会撑爆有限列宽 |
| 超出视口滚动区域 / 滚动视差吸顶容器 | `ScrollView` (核心), `StickyParallaxScrollView` `[KTUI-Extras]` | 大表单与长内容标配；支持橡皮筋越界 `rubber_band_overscroll`、边缘羽化 `edge_feather` 与触控惯性随时打断续滑 |
| 可拖拽调宽/调高的双栏分屏 | `SplitView` | 主从视图、侧栏历史抽屉、代码+预览分屏 |
| IDE / 工作站多停靠面板（可拖拽停靠与拖出独立窗口） | `DockPanel` + `DockPane` `[KTUI-Extras]` | 类似 VS Code / Visual Studio 停靠工作区 |

### 6.3 操作、开关与选择 (Actions & Toggles)

| 场景 | 正确控件 | 说明 |
| :--- | :--- | :--- |
| 常规触发按钮 / 工具栏按钮 | `Button` | 主操作 `Accent`、次要 `Standard`、无边框工具键 `Subtle`、危险操作 `Danger`；支持 `.pointer_reveal(...)` 与 `.tactile_press(...)` |
| 状态锁存开关按钮（科学计算器 `2nd`/`HYP`、格式 `B/I/U`） | `ToggleButton` | 自带按压选中状态与双向 `bool` 绑定 |
| 带下拉菜单的按钮 / 主操作+下拉扩展 | `DropDownButton` / `SplitButton` | 支持嵌入 `MenuFlyoutItem` 子菜单 |
| 高危操作防误触长按确认（格式化、清空、删库） | `HoldConfirmButton` `[KTUI-Extras]` | 支持胶囊进度条 `PillBar` 与环形 `CircularRing` |
| 开关设置项（即时生效） | `ToggleSwitch` | Windows 11 设置页标准开关 |
| 多选勾选（含半选三态） | `Checkbox` | 支持 `Unchecked/Checked/Indeterminate` |
| 单选互斥（垂直列表 / 横向 / 图标卡片） | `RadioButton`, `RadioGroup`, `RadioCard` | `RadioCard` 适合视觉主题/对齐方式等图卡单选 |
| 下拉单选枚举（5~30 项） | `ComboBox` | 节省纵向空间；下拉浮层带重度背景模糊 |
| 连续数值拖动调整 / 区间选择 | `Slider` | 支持水平/垂直、刻度线与双滑块区间模式 `.range_mode(true)` |
| 1~5 星评分 | `RatingControl` `[KTUI-Extras]` | 支持半星与清除 |

### 6.4 文本、数值、日期与专业输入 (Text, Numeric & Pro Inputs)

| 场景 | 正确控件 | 说明 |
| :--- | :--- | :--- |
| 普通文本 / 翻滚数字 / 淡入切换文本 / 富文本 | `Text`, `Label` (核心); `RollingNumber`, `CrossfadeText`, `RichTextBlock` `[KTUI-Extras]` | `Text` 支持等宽数字 `tabular_nums` 与 `font_family` |
| 单行文本 / 密码 / 多行编辑器 | `TextBox`, `PasswordBox`, `TextArea` | 带标准 Fluent 2 焦点底线、弹簧平滑光标 `smooth_caret`、点击防乱跳与水滴形触控选区/光标手柄；`TextArea` 内置撤销重做栈 |
| 带实时下拉候选补全的搜索框 | `AutoSuggestBox` | 支持搜索图标、输入建议过滤与提交回调 |
| 命令栏 / AI 幽灵内联补全输入框（按 Tab 接受） | `GhostTextBox` | 终端命令或参数预测输入 |
| 精确数值输入 + 表达式求值 + 微调步进按钮 | `NumberBox` | 支持四则表达式、`precision` 与 `spin_button_placement` |
| 媒体/CAD 参数鼠标左右拖拽极速调参 | `ScrubNumberBox` `[KTUI-Extras]` | 按住标签左右拖拽实时调值，Shift 微调 |
| 专用 IPv4 + 端口分段输入框 | `IpPortInput` `[KTUI-Extras]` | 自动校验点分段跳跃与端口 |
| 结构化筛选芯片构建 / 类 Wireshark 语法过滤栏 | `QueryFilterBuilder` / `SyntaxFilterBar` `[KTUI-Extras]` | 支持 `key:value` 胶囊或语法高亮校验表达式 |
| 日期 / 时间 / RGBA 取色器 | `CalendarDatePicker`, `TimePicker`, `ColorPicker` `[KTUI-Extras]` | `CalendarDatePicker` 支持单选与起止日期区间 `range_mode` |
| 紧凑底部状态栏 / 波形时间轴区间缩略图滑块 | `StatusBar` / `MinimapTimelineSlider` `[KTUI-Extras]` | 日志/图表时间窗口缩放与底部状态分段 |

### 6.5 数据展示与设置页 (Data Display & Settings)

| 场景 | 正确控件 | 说明 |
| :--- | :--- | :--- |
| 2D 自由矢量/图形画布 & 数据图表 | `Canvas`, `Chart` | `Chart` 支持折线 / 柱状 / 饼图 / 环形 / 实时波形 |
| Microsoft 设置页条目与可折叠子项 | `SettingsCard`, `SettingsExpander`, `Expander` | 原生 WinUI 3 设置页面与可折叠区域，窄屏自动双行堆叠防挤压 |
| 百万行超长列表高性能虚拟化滚动 | `VirtualList` | 仅渲染可视区 + `overscan` 行，支持橡皮筋越界、边缘羽化与触控惯性打断 |
| 多列可排序表格（任务管理器、账单） | `DataGrid` | 支持列宽、排序、数值右对齐、`tabular_nums` 与触控惯性打断 |
| 树形目录 / 嵌套大纲 | `TreeView` | 支持单选/多选勾选与 SVG 节点图标 |
| 属性检查器面板 / 十六进制查看器 / 嵌入式终端 | `InspectorGrid`, `HexViewer`, `Terminal` `[KTUI-Extras]` | 重型 IDE / 调试工具专业组件 |
| 图片、SVG 矢量图标与用户头像（含在线状态） | `Image`, `Svg`, `PersonPicture` | `Image` 原生解码 PNG/JPG/BMP/GIF 动图 |

### 6.6 弹窗、提示与进度反馈 (Overlays, Dialogs & Feedback)

| 场景 | 正确控件 | 说明 |
| :--- | :--- | :--- |
| 模态确认弹窗 / 表单对话框 | `ContentDialog` (`ContentDialog("...")...show()`) | 主/次/取消三按钮异步结果 |
| OS 原生打开文件/保存/选目录对话框 | `FileDialog::open_file / save_file / select_folder` | 原生 Win32 / Linux / macOS 对话框 |
| 右键菜单 / 上下文弹出菜单 | `MenuFlyout` / `ContextMenuArea` | 支持快捷键提示、复选/单选组、子菜单与嵌套自定义控件 |
| 悬停简短说明 / 气泡引导 / 聚光灯导览 | `Tooltip` (核心); `TeachingTip`, `SpotlightTour` `[KTUI-Extras]` | 短说明用 `Tooltip`，分步引导可用 `KTUI-Extras` |
| 右上角轻通知 / 页面内嵌状态横幅 / 数字红点 | `Toast("...")...show()`, `InfoBar`, `InfoBadge` | 短操作反馈用 `Toast`，持久警示用 `InfoBar` |
| 确定百分比进度 / 不确定加载动画 | `ProgressBar`, `ProgressRing` | 行内条用 `ProgressBar`，紧凑加载转圈用 `ProgressRing` |

---

## 7. Complete Fluent Chaining DSL & Enum Reference

> **SwiftUI / Flutter Chaining Rules**: Put the primary argument in the constructor (or `{ child1, child2 }` for containers), then chain `.prop(value)` and `.bind(...)` / `.bind_two_way(...)` in **any order**. Zero order restrictions, zero wrapper allocation!

### 7.1 Core Types, Application & Window

* `Vec2 { float x{0}, y{0}; }`, `PointF` (`Vec2` alias), `EdgeInsets(all)` / `EdgeInsets(vert, horiz)` / `EdgeInsets(t, r, b, l)`
* `Color { float r, g, b, a; }` (`Color::white()`, `Color::black()`, `Color::transparent()`)
* `WindowBackdrop`: `None`, `Mica`, `MicaAlt`
* `WindowDesc`:
  `title`, `size`, `min_size`, `max_size`, `position`, `resizable`, `decorated`, `custom_titlebar`, `transparent`, `always_on_top`, `type` (`WindowType::Normal/ToolWindow/ModalDialog/Popup`), `parent_handle`, `dithering_enabled`, `pixel_snapping_enabled`, `font_gamma_enabled`, `acrylic_grain_enabled`
* `Application`:
  * `create_window(WindowDesc)`, `close_window(id)`, `main_window()`, `windows()`
  * `set_theme(Theme)` (smooth ripple), `set_theme_with_ripple(Theme, Vec2)`, `theme` (`Property<Theme>`)
  * `run()`, `quit(code)`, `dispatcher().post(fn)` (marshal background thread work onto UI thread)
* `Window`:
  * `set_content(WidgetPtr)`, `show()`, `hide()`, `close()`, `set_size(Vec2)`, `size()`, `center_on_screen()`
  * `set_always_on_top(bool)`, `set_backdrop(WindowBackdrop)`, `set_title(str)`, `titlebar()`, `start_theme_crossfade(old, new, duration)`
  * `set_dithering_enabled(bool)`, `set_pixel_snapping_enabled(bool)`, `set_font_gamma_enabled(bool)`, `set_acrylic_grain_enabled(bool)`
  * `set_inspector_enabled(bool)` *(Debug-only F12 DevTools)*, `set_inspector_dirty_tiles(bool)`
  * `on_resize(fn)`, `on_close(fn)`, `on_dpi_changed(fn)`, `on_focus_changed(fn)`, `on_files_dropped(Fn<void(const std::vector<std::string>&, PointF)>)`, `set_on_system_back(fn)`, `set_custom_hit_test(fn)`
* `OverlayEntry`: `id`, `content`, `global_pos`, `size`, `dismiss_on_outside_click`, `is_modal`, `center_in_viewport`, `allow_hit_passthrough`, `barrier_color`, `on_dismiss`, `on_request_dismiss`
* `WindowTitlebar` (`win->titlebar()`):
  * `set_icon_text(str)`, `add_action(glyph, tooltip, on_click)`
  * `set_pin_button_visible(bool)` *(default false)*, `set_theme_button_visible(bool)` *(default false)*
  * `set_minimize_button_visible(bool)`, `set_maximize_button_visible(bool)`, `set_close_button_visible(bool)`
* `State<T>` / `Property<T>` / `Derived<T>`: `.get()`, `.set(v)`, `.subscribe(fn)`; prefer **`State<T>`** for local UI state and **`ktui::computed(fn, deps...)`** (`Derived<T>`) for multi-dependency reactive values; use plain `Property<T>` only on `AppState` structs outliving `Window`. Bind via `.bind(&RenderCls::setter, state)` (1-arg setters), `.bind(state, [](RenderCls& n, T v){ ... })` (default-arg setters), or `.bind_two_way(state)` in any position in a widget chain (never `*shared_ptr`; `Property<T>&&` rvalues are `= delete`; allocates `WidgetBindingStorage` lazily, zero heap overhead when unbound)
* `Clipboard`: `Clipboard::set_text(str)`, `Clipboard::get_text()`
* `Logging` (`<kernetile/core/log.hpp>`): `KT_LOG_INFO(fmt, ...)`, `KT_LOG_WARN(fmt, ...)`, `KT_LOG_ERR(fmt, ...)` *(no-op in Release unless `KERNETILE_ENABLE_LOGS` is defined)*

### 7.2 Layouts & Containers (Direct `{ ... }` Children + Chained Setters)

* `VStack { child... }`: `.justify(...)`, `.align_items(...)` / `.align(...)`, `.spacing(v)`, `.padding(...)`, `.reverse(bool)`
* `HStack { child... }`: `.justify(...)`, `.align_items(...)` / `.align(...)`, `.spacing(v)`, `.padding(...)`, `.reverse(bool)`
  *(Enums: `JustifyContent::{FlexStart, FlexEnd, Center, SpaceBetween, SpaceAround, SpaceEvenly}`, `AlignItems::{FlexStart, FlexEnd, Center, Stretch}`)*
* `Box { child }` (or `Box()`): `.size(w, h)`, `.width(w)`, `.height(h)`, `.background_color(c)` / `.background(c)`, `.border(c, w)`, `.border_color(c)`, `.border_width(w)`, `.corner_radius(r)`, `.padding(...)`, `.theme_card(bool)`, `.directional_rim(...)`, `.acrylic_grain(...)`, `.inset_shadow(...)`, `.tactile_press(...)`, `.concentric_inner(...)`, `.clip_content(bool)`, `.min_width(...)`, `.max_width(...)`, `.min_height(...)`, `.max_height(...)`, `.alignment(...)`, `.pointer_reveal(bool)`, `.on_click(fn)`
* `Grid { child... }`: `.columns(n)`, `.min_item_width(w)`, `.column_weights({...})`, `.column_spacing(v)`, `.row_spacing(v)`, `.spacing(v)`, `.cell_height(v)`, `.padding(...)`; `ResponsiveGrid` shares same grid API
* `GridItem { child }`: `.column_span(n)`, `.row_span(n)`
* `Wrap { child... }`: `.direction(...)`, `.spacing(v)`, `.run_spacing(v)`, `.alignment(...)`, `.cross_alignment(...)`
* `ZStack { child... }`: `.alignment(...)`, `.fit(StackFit::Loose / Expand)`, `.padding(...)`, `.width(v)`, `.height(v)`, `.size(w, h)`
* `Positioned { child }`: `.left(v)`, `.top(v)`, `.right(v)`, `.bottom(v)`, `.width(v)`, `.height(v)`
* `Expanded { child }`: `.flex(v)`, `.align_self(...)`
* `Flexible { child }`: `.flex_grow(v)`, `.flex_shrink(v)`, `.fit(FlexFit::Loose / Tight)`, `.align_self(...)`
* `Spacer(flex)` (or `Spacer()`): `.flex(v)`, `.min_length(v)`
* `Align { child }` / `Center { child }`: `.alignment(...)`, `.width_factor(v)`, `.height_factor(v)`
* `Padding { child }`: `.padding(...)` / `.insets(...)`
* `AspectRatio(ratio)` / `AspectRatio { child }.ratio(r)`
* `Divider()`: `.vertical(bool)`, `.thickness(v)`, `.length(v)`, `.indent(v)`, `.end_indent(v)`, `.color(c)`
* `Visibility { child }`: `.visible(bool)`, `.maintain_size(bool)`
* `ScrollView { child }`: `.size(w, h)`, `.width(w)`, `.height(h)`, `.max_height(h)`, `.rubber_band(bool)` / `.rubber_band_overscroll(bool)`, `.edge_feather(bool)`, `.feather_size(v)`, `.on_scroll(fn)`
* `SplitView(first, second)` (or `SplitView().first(...).second(...)`): `.vertical(bool)`, `.ratio(v)`, `.min_first(v)`, `.min_second(v)`, `.splitter_size(v)`, `.on_ratio_changed(fn)`

### 7.3 Basic Input Controls & Toggles

* `Button("text")`: `.variant(Standard/Accent/Subtle/Danger)`, `.size(Compact/Normal/Large)`, `.height(v)`, `.max_width(v)`, `.corner_radius(r)`, `.padding(...)`, `.background_color(c)`, `.hover_color(c)`, `.active_color(c)`, `.text_color(c)`, `.border_color(c)`, `.border_width(w)`, `.font_size(v)`, `.icon(s)`, `.svg_path(p)`, `.svg_xml(s)`, `.svg_file(p)`, `.svg_preserve_color(b)`, `.image(img)`, `.image_src(p)`, `.image_size(sz)`, `.image_corner_radius(r)`, `.icon_placement(Leading/Trailing/Top/Bottom)`, `.icon_gap(v)`, `.text_wrap(b)`, `.child(w)`, `.toggleable(b)`, `.checked(b)`, `.disabled(b)`, `.loading(b)`, `.focusable(b)`, `.enable_ripple(b)`, `.pointer_reveal(b)`, `.tactile_press(b)`, `.tactile_press_scale(v)`, `.tactile_tilt_shift(v)`, `.style<T>()` / `.style(proto)` / `.style_factory(fn)`, `.on_click(fn)`, `.on_double_click(fn)`, `.on_press(fn)`, `.on_release(fn)`, `.on_checked_change(fn)`
* `ToggleButton("text")`: `.checked(bool)`, `.svg_path(p)`, `.disabled(bool)`, `.pointer_reveal(bool)`, `.tactile_press(bool)`, `.on_change(fn)`
* `SegmentedItem("label")` / `SegmentedItem("label").svg_path(p).disabled(bool)`
* `SegmentedControl { items... }` (or `SegmentedControl(vec)`): `.selected_index(i)`, `.width(w)`, `.disabled(bool)`, `.inset_shadow(bool)`, `.pointer_reveal(bool)`, `.on_change(fn)` / `.on_selected_index_changed(fn)`
* `DropDownButton("text")`: `.svg_path(p)`, `.items({...})`, `.items_builder(fn)`, `.disabled(bool)`, `.pointer_reveal(bool)`, `.tactile_press(bool)`
* `SplitButton("text")`: `.svg_path(p)`, `.accent(bool)`, `.items({...})`, `.items_builder(fn)`, `.disabled(bool)`, `.on_click(fn)`, `.pointer_reveal(bool)`, `.tactile_press(bool)`
* `Checkbox("label")`: `.checked(bool)`, `.state(CheckState::...)`, `.is_three_state(bool)`, `.size(v)`, `.corner_radius(r)`, `.font_size(v)`, `.gap(v)`, `.disabled(bool)`, `.on_change(fn)`, `.on_state_change(fn)`
* `ToggleSwitch("label")`: `.checked(bool)`, `.header(str)`, `.on_content(str)`, `.off_content(str)`, `.track_width(v)`, `.track_height(v)`, `.font_size(v)`, `.gap(v)`, `.disabled(bool)`, `.inset_shadow(bool)`, `.on_change(fn)`
* `RadioButton("label")`: `.selected_value(i)`, `.value(i)`, `.disabled(bool)`, `.font_size(v)`, `.on_change(fn)`
* `RadioGroup({ RadioOption("label", val)... })`: `.selected_value(i)`, `.horizontal(bool)`, `.spacing(v)`, `.font_size(v)`, `.on_change(fn)`
* `RadioCard("label")`: `.selected_value(i)`, `.value(i)`, `.icon_text(str)`, `.icon_painter(fn)`, `.disabled(bool)`, `.tile_size(w, h)`, `.corner_radius(r)`, `.font_size(v)`, `.on_change(fn)`
* `RadioCardGroup({ RadioOption(...) })`: same tile & layout chainers
* `ComboBoxItem("label", disabled)` / `.label(str).disabled(bool)`
* `ComboBox { ComboBoxItem("...")... }` (or `ComboBox(vec)`): `.selected_index(i)`, `.placeholder(str)`, `.width(w)`, `.height(h)`, `.item_height(h)`, `.font_size(v)`, `.max_visible_items(n)`, `.max_dropdown_height(h)`, `.disabled(bool)`, `.pointer_reveal(bool)`, `.popup_mode(...)`, `.on_change(fn)`
* `Slider(val)` (or `Slider()`): `.min(v)` / `.min_value(v)`, `.max(v)` / `.max_value(v)`, `.step(v)`, `.width(w)`, `.height(h)`, `.track_height(v)`, `.thumb_radius(v)`, `.disabled(bool)`, `.orientation(...)`, `.tick_frequency(v)`, `.show_ticks(bool)`, `.range_mode(bool)`, `.range_start(v)`, `.range_end(v)`, `.on_change(fn)`, `.on_change_end(fn)`, `.on_range_changed(fn)`

### 7.4 Text & Numeric Inputs

* `Text("text")`: `.font_size(v)`, `.color(c)`, `.font_weight(Thin/Light/Regular/Medium/SemiBold/Bold)`, `.overflow(Clip/Ellipsis/Wrap)`, `.tabular_nums(bool)`, `.font_family(str)`
* `TextBlock("text")`: `.font_size(v)`, `.color(c)`, `.selection_highlight_color(c)`, `.role(TextRole)`, `.font_weight(...)`, `.bold(bool)`, `.italic(bool)`, `.underline(bool)`, `.strikethrough(bool)`, `.overflow(Clip/Ellipsis/Wrap)`, `.max_lines(n)`, `.line_height(v)`, `.text_alignment(Left/Center/Right)`, `.is_text_selection_enabled(bool)` (`.selectable(bool)`), `.padding(...)`, `.on_selection_changed(fn)` (supports drag selection, double/triple-click, `Ctrl+C`/`Ctrl+A`, right-click copy menu)
* `Label("text")`: `.variant(...)`, `.pill(bool)`, `.required(bool)`, `.svg_path(p)`, `.font_size(v)`, `.disabled(bool)`, `.bold(bool)`, `.italic(bool)`, `.underline(bool)`, `.strikethrough(bool)`
* `TextBox()`: `.text(str)`, `.placeholder(str)`, `.height(v)`, `.corner_radius(r)`, `.padding(...)`, `.font_size(v)`, `.is_password(bool)`, `.is_read_only(bool)`, `.disabled(bool)`, `.show_reveal_button(bool)`, `.smooth_caret(bool)`, `.inset_shadow(bool)`, `.on_change(fn)`, `.on_submit(fn)`
* `TextArea()`: `.text(str)`, `.placeholder(str)`, `.header(str)`, `.width(w)`, `.height(h)`, `.disabled(bool)`, `.smooth_caret(bool)`, `.on_change(fn)`
* `PasswordBox()`: `.password(str)`, `.placeholder(str)`, `.header(str)`, `.reveal_mode(Peek/Hidden/Visible)`, `.max_length(n)`, `.width(w)`, `.disabled(bool)`, `.on_change(fn)`, `.on_submit(fn)`
* `AutoSuggestBox()`: `.text(str)`, `.placeholder(str)`, `.header(str)`, `.items({...})`, `.width(w)`, `.disabled(bool)`, `.on_text_changed(fn)`, `.on_suggestion_chosen(fn)`, `.on_query_submitted(fn)`
* `GhostTextBox()`: `.text(str)`, `.placeholder(str)`, `.suggestions({...})`, `.predictor(fn)`, `.on_changed(fn)`, `.on_accepted(fn)`
* `NumberBox(val)`: `.value(v)`, `.minimum(v)`, `.maximum(v)`, `.small_change(v)`, `.large_change(v)`, `.precision(n)`, `.accepts_expression(bool)`, `.spin_button_placement(Inline/Compact/Hidden)`, `.placeholder(str)`, `.header(str)`, `.width(w)`, `.disabled(bool)`, `.on_value_changed(fn)`

### 7.5 Navigation, Settings, Collections & Viewers

* `NavigationIcon`: `None`, `Home`, `Controls`, `Inputs`, `Progress`, `ComboBox`, `Layout`, `Palette`, `Settings`, `Info`, `Star`, `Search`, `Folder`, `Code`, `Sparkles`, `BasicInput`, `Collections`, `DateTime`, `Dialogs`, `LayoutPanel`, `Media`, `MenusToolbars`, `Motion`, `Navigation`, `Scrolling`, `System`, `Text`, `Windowing`
* `NavigationViewItem("id", "label", icon)`: `.kind(...)`, `.badge(str)`, `.disabled(bool)`, `.expanded(bool)`, `.children({...})`, `.icon_painter(fn)` (`::header(title)`, `::separator()`)
* `NavigationView { NavigationViewItem(...) }` (or `NavigationView()`): `.menu_items({...})`, `.footer_items({...})`, `.selected_id(str)`, `.pane_title(str)`, `.header(w)`, `.child(w)`, `.pane_display_mode(Auto/Left/LeftCompact/LeftMinimal/Top)`, `.is_pane_open(bool)`, `.is_pane_toggle_button_visible(bool)`, `.is_back_button_visible(bool)`, `.is_back_enabled(bool)`, `.is_settings_visible(bool)`, `.is_search_box_visible(bool)`, `.search_placeholder(str)`, `.settings_label(str)`, `.open_pane_length(w)`, `.page_builder(fn)`, `.on_selection_changed(fn)`, `.on_back_requested(fn)`, `.on_pane_toggled(fn)`, `.pointer_reveal(bool)`
* `PivotItem("header")`: `.svg_path(p)`, `.id(str)`, `.disabled(bool)`
* `Pivot { PivotItem(...)... }`: `.selected_index(i)`, `.width(w)`, `.height(h)`, `.font_size(v)`, `.item_spacing(v)`, `.equal_width(bool)`, `.show_divider(bool)`, `.content_builder(fn)`, `.on_selection_changed(fn)`
* `TabViewItem("header")`: `.id(str)`, `.svg_path(p)`, `.is_closable(bool)`
* `TabView(tabs)`: `.selected_index(i)`, `.show_add_button(bool)`, `.height(h)`, `.content_builder(fn)`, `.on_selection_changed(fn)`, `.on_tab_close(fn)`, `.on_add_tab(fn)`
* `SettingsCard("header")`: `.description(str)`, `.header_icon_svg(p)`, `.action_icon_svg(p)`, `.is_click_enabled(bool)`, `.disabled(bool)`, `.is_nested(bool)`, `.child(w)`, `.on_click(fn)`, `.pointer_reveal(bool)`, `.directional_rim(bool)`
* `SettingsExpander("header")`: `.description(str)`, `.header_icon_svg(p)`, `.expanded(bool)`, `.disabled(bool)`, `.header_content(w)`, `.items({...})`, `.on_expanded_changed(fn)`, `.pointer_reveal(bool)`
* `Expander("header")`: `.subtitle(str)`, `.svg_path(p)`, `.is_expanded(bool)`, `.disabled(bool)`, `.content_padding(...)`, `.child(w)`, `.corner_radii(...)`, `.on_expanded_changed(fn)`
* `BreadcrumbItem("label")`: `.id(str)`, `.svg_path(p)`, `.siblings({...})`
* `BreadcrumbBar { items... }`: `.font_size(v)`, `.on_item_clicked(fn)`, `.on_sibling_selected(fn)`
* `VirtualList(item_count)`: `.item_height(h)`, `.width(w)`, `.height(h)`, `.overscan(n)`, `.item_builder(fn)`, `.bind_items(ObservableList<T>& / ListState<T>, [](size_t, const T&){ ... })` (localized pool diff), `.rubber_band(bool)`, `.edge_feather(bool)`, `.feather_size(v)`
* `DataGridColumn("title")`: `.summary(str)` (enables Windows 11 Task Manager two-row KPI summary header), `.width(w)`, `.sortable(bool)`, `.numeric(bool)`
* `DataGridRow({"col0", "col1"})`: `.id(str)`, `.icon_svg(p)`, `.is_group_header(bool)`, `.is_expanded(bool)`, `.cell_meta({ DataGridCellMeta{.heat = 0.8f, .icon_svg = ..., .icon_tint = ...} })`, `.children({ DataGridRow(...) })`
* `DataGrid` / `TreeDataGrid`: `.columns({...})`, `.rows({...})`, `.tree_rows({...})`, `.on_row_expanded(fn)`, `.bind_rows(ObservableList<T>& / ListState<T>, [](const T&){ ... })`, `.row_height(h)`, `.width(w)`, `.height(h)`, `.on_row_selected(fn)`, `.cell_overflow(...)`, `.tabular_nums(bool)`, `.rubber_band(bool)` (`RenderDataGrid::update_column_summary(col, str)` / `toggle_row_expanded(idx)`)
* `Router` & `RouterView` (`<ktui/app/router.hpp>`): `auto r = Router::create("/home"); r->route("/users/:id", builder, title, nav_id, RouteTransition::SlideHorizontal); r->attach_window(*win);` (auto-bridges Android system back + Web URL `#hash`), `push/replace/back/forward/go`, `build_breadcrumbs()`, `build_tab_items(...)`, `RouterView(r).transition(Fade/SlideHorizontal/None)`
* `TreeViewNode("label")`: `.id(str)`, `.svg_path(p)`, `.is_expanded(bool)`, `.is_checked(bool)`, `.sub_columns({...})`, `.children({...})`
* `TreeView(nodes)`: `.columns({...})`, `.selection_mode(Single/Multiple/None)`, `.selected_id(str)`, `.width(w)`, `.height(h)`, `.on_selection_changed(fn)`, `.on_checked_changed(fn)`

### 7.6 Dialogs, Menus, Status & Notifications

* `ContentDialog("title").content("...").primary_button("确定").secondary_button("否").close_button("取消").width(420.0f).on_result([](ContentDialogResult r){}).show()`
* `FileDialog`: `open_file(opt, cb)`, `save_file(opt, cb)`, `select_folder(opt, cb)` (`FileDialogOptions`: plain struct)
* `MenuBarItem("title")`: `.items({...})`, `.items_builder(fn)`, `.disabled(bool)`; `MenuBar { items... }`
* `CommandBarItem("label")`: `.svg_path(p)`, `.shortcut(s)`, `.is_toggle(bool)`, `.checked(bool)`, `.disabled(bool)`, `.on_click(fn)`, `.on_toggle(fn)` (`::separator()`)
* `CommandBar { primary_commands... }`: `.content(str)`, `.secondary_commands({...})`, `.label_position(Right/Bottom/Collapsed)`, `.width(w)`
* `MenuFlyoutItem("label")`: `.shortcut(s)`, `.svg_path(p)`, `.is_checkable(bool)`, `.checked(bool)`, `.disabled(bool)`, `.on_click(fn)`, `.is_radio(bool)`, `.keep_open_on_click(bool)`, `.on_toggle(fn)`, `.sub_items({...})`, `.trailing_widget(w)`, `.custom_widget(w)` (`::separator()`, `::widget(w, h)`)
* `ContextMenuArea { child }`: `.items({...})`, `.items_builder(fn)`, `.popup_mode(...)`
* `InfoBar("message")`: `.title(str)`, `.severity(Informational/Success/Warning/Error)`, `.is_open(bool)`, `.is_closable(bool)`, `.action_text(str)`, `.on_action(fn)`, `.on_close(fn)`
* `InfoBadge("text")` / `InfoBadge(count)`: `.severity(Attention/Informational/Success/Caution/Critical)`, `.svg_path(p)`, `.max_value(n)`
* `ProgressBar(val)`: `.indeterminate(bool)`, `.state(...)`, `.track_height(v)`, `.width(w)`, `.corner_radius(r)`, `.disabled(bool)`
* `ProgressRing(val)`: `.indeterminate(bool)`, `.size(v)`, `.stroke_width(v)`, `.show_track(bool)`, `.disabled(bool)`
* `Toast("message").title("...").severity(ToastSeverity::Success).show()`
* `Tooltip { child }`: `.text(str)`, `.delay_sec(v)`, `.popup_mode(...)`

### 7.7 Media (PNG / JPG / BMP / GIF), Canvas, Chart & Drag-and-Drop

* `Image(path)` / `Image(img_ptr)`: `.src(path)`, `.bmp_path(path)`, `.max_dim(n)`, `.auto_play(bool)`, `.width(w)`, `.height(h)`, `.stretch(None/Fill/Uniform/UniformToFill)`, `.corner_radius(r)`, `.tint(c)`, `.opacity(v)`
* `Svg(path)`: `.xml(str)`, `.path(d)`, `.viewbox_size(v)`, `.stroke_width(w)`, `.fill(bool)`, `.width(w)`, `.height(h)`, `.tint(c)`, `.rotation(rad)`
* `PersonPicture("name")`: `.initials(str)`, `.diameter(v)`, `.presence(...)`, `.background_color(c)`
* `Canvas(painter)`: `.width(w)`, `.height(h)`, `.corner_radius(r)`, `.background_color(c)`, `.border(c, w)`, `.on_pointer_down/move/up(fn)`
* `Chart()`: `.type(Line/Bar/Pie/Donut/Waveform)`, `.title(str)`, `.series({...})`, `.slices({...})`, `.x_labels({...})`, `.donut_ratio(v)`, `.y_min(v)`, `.y_max(v)`, `.y_range(min, max)`, `.show_grid(b)`, `.show_legend(b)`, `.show_points(b)`, `.show_tooltip(b)`, `.width(w)`, `.height(h)`, `.live(bool)`, `.on_tick(fn)`
* `Hero("tag") { child }`
* `OS File Drop`: `win->on_files_dropped([&](const std::vector<std::string>& files, ktui::PointF pos) { ... });`
* `In-Window Drag`: On `RenderBox`: `is_draggable = true`, `on_drag_start` (`ev.accepted = true; ev.payload.mime_type = ...;`), `on_drag_end`; on drop target: `is_drop_target = true`, `on_drag_enter`, `on_drag_over` (`ev.accepted = true`), `on_drag_leave`, `on_drop`.

---

## 8. v2.3 Pluggable Styles (Zero-RTTI 3-Layer Architecture)

Every visual widget is split into **Data (`*_data.hpp`) / Style (`*_style.hpp`) / Logic (`*_logic.hpp`)**. Style resolution priority (highest to lowest):
1. **Per-widget**: `.style<MyStyle>()`, `.style(MyStyle{...})`, or `.style_factory(fn)`
2. **RAII Scoped**: `ktui::StyleScopeGuard scope; scope.use<ktui::IButtonStyle, MyButtonStyle>();`
3. **Global**: `ktui::use_style<ktui::IButtonStyle, MyButtonStyle>();` (reset via `ktui::reset_style<ktui::IButtonStyle>()`)
4. **Built-in Default**: `Fluent*Style`

### Custom `IButtonStyle` Pattern
Implement `measure(...)`, `paint(..., StyleHost& host)` (call `host.request_paint()` / `host.request_layout()` for animations; never depend on `RenderBox`), and optional `on_event(const ButtonStyleEvent&, ..., StyleHost&)`.

### All 45 Pluggable `I*Style` Interfaces
- **Inputs**: `IButtonStyle`, `ICheckboxStyle`, `IToggleSwitchStyle`, `IRadioButtonStyle`, `IRadioCardStyle`, `ISliderStyle`, `ISegmentedControlStyle`, `IComboBoxStyle`, `IDropDownButtonStyle`, `ISplitButtonStyle`
- **Text**: `ITextStyle`, `ITextBlockStyle`, `ILabelStyle`, `ITextBoxStyle`, `IPasswordBoxStyle`, `ITextAreaStyle`, `INumberBoxStyle`, `IAutoSuggestBoxStyle`
- **Layout**: `IBoxStyle`, `IScrollViewStyle`, `ISplitViewStyle`, `IExpanderStyle`, `ISettingsCardStyle`, `ISettingsExpanderStyle`
- **Navigation & Menus**: `INavigationViewStyle`, `IPivotStyle`, `ITabViewStyle`, `IBreadcrumbBarStyle`, `IMenuBarStyle`, `ICommandBarStyle`, `IMenuFlyoutStyle`
- **Collections & Media**: `IVirtualListStyle`, `ITreeViewStyle`, `IDataGridStyle`, `IImageStyle`, `ISvgStyle`, `IPersonPictureStyle`, `IChartStyle`
- **Dialogs & Feedback**: `IContentDialogStyle`, `IInfoBadgeStyle`, `IInfoBarStyle`, `IProgressBarStyle`, `IProgressRingStyle`, `IToastStyle`, `ITooltipStyle`
