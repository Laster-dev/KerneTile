# KerneTile & KTUI 代码审计与重构清单

> 本文档基于对 KerneTile 核心引擎（`include/`、`src/`、`CMakeLists.txt`）、KTUI 核心框架与平台层（`KTUI/include/`、`KTUI/src/`、`KTUI/CMakeLists.txt`）及全部 70+ 控件与 Gallery 示例的源码级排查整理而成，按「开发体验与 API 歧义」「体积与编译膨胀」「逻辑缺陷与内存/并发隐患」「工程与代码规范」「优先改造路线」五个维度归类，供后续重构逐项推进。

---

## 总览

| 维度 | 核心问题摘要 | 影响面 |
| :--- | :--- | :--- |
| **一、开发体验与 API 歧义** | `Property<T>` 裸指针 UAF 与生命周期陷阱、`Box` 字段顺序陷阱、回调与 `.content` 命名分裂、`VStack` 默认值反直觉、`corner_radius = 0` 失效 | 业务开发手感、稳定性 |
| **二、体积与编译膨胀** | 5 万行纯头文件控件全量引入、零调用死模块 `PUBLIC` 链接、Windows 双图像解码器（WIC + `stb_image`）、公有头拉入 `<windows.h>` / 残留 `<functional>`、`RenderBox` 单节点 ~700B | 编译耗时、二进制体积、运行时内存 |
| **三、逻辑缺陷与并发隐患** | 全局线程池数据竞争与 DLL 卸载死锁、无锁环缺少 `seq_cst`、零尺寸除零/UB、后台 `post_task()` 无法唤醒空闲主循环、`OverlayManager`/`EventDispatcher` 悬空节点、动画管线断联 | 正确性、崩溃、死锁 |
| **四、工程与代码规范** | CMake 全局污染编译选项并导出私有 `src/`、`KerneTileRenderer` 虚表受 `NDEBUG` 影响、`widgets.h` 扩展名与 3 文件规范破裂、`UiPrimitive` 隐式字段复用 | 跨工程集成、ABI 安全、可维护性 |

---

## 一、写法反直觉、容易歧义与开发体验（DX）痛点

### 1.1 `Property<T>` 生命周期陷阱与真实的 Use-After-Free
- **现象与位置**：
  - [`KTUI/include/ktui/binding/binding.hpp`](../KTUI/include/ktui/binding/binding.hpp#L111-L184)：`BoundWidgetBuilder::bind()` 与 `bind_two_way()` 仅接受裸引用 `Property<T>&`（`bind()` 甚至通过 `const_cast<Property<T>&>` 强行去 `const` 订阅），内部仅保存裸指针 `Property<T>* p`。
  - `binding.hpp:181` 及全部 28 个 `ktui_bind_two_way` 重载（如 [`textbox_widget.hpp`](../KTUI/include/ktui/widgets/textbox/textbox_widget.hpp#L47-L53)、[`slider_logic.hpp`](../KTUI/include/ktui/widgets/slider/slider_logic.hpp#L605-L611)）在控件写回 `Property` 的 lambda 中直接解引用裸指针 `p->set(v)`，**未检查 `prop.alive_token()`**。
  - [`one_way_binding.hpp`](../KTUI/include/ktui/binding/one_way_binding.hpp#L15-L49)、[`two_way_binding.hpp`](../KTUI/include/ktui/binding/two_way_binding.hpp#L17-L57)、[`converter_binding.hpp`](../KTUI/include/ktui/binding/converter_binding.hpp#L16-L52)：构造函数在订阅回调里捕获 `[this]`，而移动构造/移动赋值只转移了 `m_sub_id` 未重新订阅；`ktui::bind(prop)` 按值返回后一旦发生移动，下次 `Property::set()` 即触发 UAF。三者析构也未使用 `alive_token()`。
  - `BoundWidget::update_render_node()`（[`binding.hpp`](../KTUI/include/ktui/binding/binding.hpp#L82-L95)）清空 `m_bindings` 并重跑 hook，会重复挂载 `bind_two_way` 的写回回调而未卸载旧回调。
- **实际写法的痛苦**：
  - Gallery 中被迫出现 **41 次** `std::make_shared<Property<...>>`，依靠兄弟控件 lambda 偶然捕获来“续命”（如 [`data_grid_page.cpp`](../examples/ktui_gallery/pages/collections/data_grid_page.cpp#L36-L74)、[`tactile_inset_shadow_page.cpp`](../examples/ktui_gallery/pages/tactile/tactile_inset_shadow_page.cpp#L1058-L1060)），并被迫在 [`gallery_app.hpp`](../examples/ktui_gallery/gallery_app.hpp#L10-L169) 中维护一个 155 字段的上帝结构体。
- **改进方案**：
  - 引入值语义句柄 `State<T>`（内部持有 `std::shared_ptr<Property<T>>`），并为 `.bind()` / `.bind_two_way()` 提供 `State<T>` / `std::shared_ptr<Property<T>>` 重载，由 `BoundWidget` 共同持有生命周期。
  - 所有写回 lambda 统一使用 `alive = prop.alive_token()` 守卫。
  - `OneWayBinding` / `TwoWayBinding` / `ConverterBinding` 改为不可移动或将回调状态放入 `shared_ptr` / 移动时重订阅。

### 1.2 C++20 指定初始化器成员顺序陷阱与巨型扁平结构体
- **现象与位置**：
  - [`Box`](../KTUI/include/ktui/widgets/box/box_logic.hpp#L365-L398) 拥有 **32 个扁平字段**，`width`/`height` 在 L366-367（`.child` 之前），而 `clip_content`、`min_width`、`max_width`、`min_height`、`max_height`、`alignment` 却排在 **`.child`（L391）之后**（L392-397）。按直觉写 `Box { .min_width = 200, .child = ... }` 直接编译报错，[`layout_flex_page.cpp`](../examples/ktui_gallery/pages/layout/layout_flex_page.cpp#L11-L26) 被迫将 `.alignment` 写在 `.child` 之后。
  - `Box` 中 18 个字段属于低频触感特效（`directional_rim`、`acrylic_grain`、`inset_shadow*`、`tactile_press*`、`concentric_inner*`），全部平铺在顶层。其他超大扁平结构体还有 `Button`（22 字段）、`NavigationView`（20）、`DataGrid`（20）、`VirtualList`（18）、`TextBox`（17）、`ScrollView`（17）、`Slider`（16）。
  - [`Button`](../KTUI/include/ktui/widgets/button/button_logic.hpp#L653-L654) 混入了一个孤立的链式方法 `.pointer_reveal(bool)`，若链在 `.bind(...)` 之后（返回 `BoundWidgetBuilder<RenderButton>`）会直接编译失败。
- **改进方案**：
  - 制定硬约束：所有容器结构体中 **`.child` / `.children` 永远作为最后一个字段**。
  - 将可选视觉特效收拢为嵌套结构体（如 `std::optional<RimLight>`、`std::optional<InsetShadow>`、`std::optional<TactilePress>`）。

### 1.3 回调与容器字段命名严重分裂
- **值/选中变更回调存在 7+ 套命名**：
  - `on_change`（9 个控件：`Checkbox`、`ComboBox`、`PasswordBox`、`Radio`、`Slider`、`TextArea`、`TextBox`、`ToggleSwitch` 等）
  - `on_changed`（`GhostTextBox`、`IpPortInput`、`ScrubNumberBox`）
  - `on_value_changed`（`InspectorGrid`、`NumberBox`、`RatingControl`）
  - `on_selected_index_changed`（`FlipView`、`PipsPager`、`SegmentedControl`）
  - `on_selection_changed`（`NavigationView`、`Pivot`、`TabView`、`TreeView`）
  - 其他：`on_select`、`on_selected`、`on_row_selected`、`on_text_changed`、`on_date_changed`、`on_time_changed`、`on_color_changed`。
- **子内容字段一词多义**：
  - `.content` 同时充当 `std::vector<WidgetPtr>`（`VStack`/`HStack`/`Wrap`/`ZStack`/`Grid`）、单个 `WidgetPtr`（`DockPanel`/`Expander`/`NavigationView`/`SettingsCard`）以及 `std::string`（`ContentDialogDesc`）。
  - `.items` 同时充当 `std::vector<WidgetPtr>`（`FlipView`/`RadioGroup`/`SettingsExpander`）和数据项数组（`ComboBox`）。
- **改进方案**：
  - 统一主变更回调为 `.on_change`。
  - 统一单子容器为 `.child`，多子容器为 `.children`，数据集合为 `.items`。

### 1.4 绑定泄漏内部 `RenderXxx` 类型且 setter 命名不一致
- **现象与位置**：
  - 业务层必须显式写出内部渲染节点类名与成员函数指针，例如 `.bind(&RenderText::set_color, ...)`。
  - `Render*` setter 命名不统一（12 个控件共 14 处多余的 `_value` 后缀）：[`RenderText::set_text`](../KTUI/include/ktui/widgets/text/text_logic.hpp#L27) vs [`RenderLabel::set_text_value`](../KTUI/include/ktui/widgets/label/label_logic.hpp#L58)、[`RenderTextArea::set_text_value`](../KTUI/include/ktui/widgets/text_area/text_area_logic.hpp#L87)、[`RenderPasswordBox::set_password_value`](../KTUI/include/ktui/widgets/password_box/password_box_logic.hpp#L62)、[`RenderNumberBox::set_numeric_value`](../KTUI/include/ktui/widgets/number_box/number_box_logic.hpp#L166) 等。
  - `Text` 缺少语义化文本角色（如 `TextRole::Secondary` / `Muted` / `Accent` / `Title`），导致 [`gallery_app.cpp`](../examples/ktui_gallery/gallery_app.cpp#L223-L232) 手工维护 `muted_text` / `accent_text` 属性并在 48 个页面复制 `page_header()`。
- **改进方案**：统一去掉 `_value` 后缀；为 `Text` 增加 `TextRole`（自动从当前主题解析颜色与字号）。

### 1.5 反直觉的默认值、哨兵与名不副实的 API
- **`VStack` 默认 `align_items = FlexStart`**（[`vstack_logic.hpp`](../KTUI/include/ktui/widgets/vstack/vstack_logic.hpp#L84)）：Gallery 中被迫重复写了 **261 次** `.align_items = AlignItems::Stretch`。应默认 `AlignItems::Stretch`（与 CSS/WinUI `StackPanel` 一致）。
- **`FlexDirection::Row` 偷偷自动换行**（[`flex_engine.hpp`](../KTUI/include/ktui/layout/flex_engine.hpp#L107-L225)）：超出宽度或 `rem / total_grow < 72.0f`（硬编码魔法阈值）时自动折行，破坏单行工具栏布局；换行逻辑应交给独立的 `Wrap` 控件或显式 `wrap = true` 开关。
- **`corner_radius = 0.0f` 无法生效**：[`Button`](../KTUI/include/ktui/widgets/button/button_logic.hpp#L702) 与 [`TextBox`](../KTUI/include/ktui/widgets/textbox/textbox_widget.hpp#L94) 使用 `corner_radius > 0.0f` 判断是否覆盖默认值，无法表达“显式直角”；同时“未设置哨兵”不统一（`RenderText` 用 `a < 0`，`Button`/`TextBox` 用 `r < 0`，旁侧又混用 `std::optional<bool>`）。建议统一使用 `-1.0f` / `Color::unset()` 或 `std::optional<T>`。
- **[`Computed<T>`](../KTUI/include/ktui/binding/computed.hpp#L10-L26) 并非响应式**：无依赖追踪、无缓存、无 `subscribe()`、不能传入 `.bind()`，容易误导使用者。
- **`PointerScroll` 复用 `on_pointer_move`**：[`event_dispatcher.hpp`](../KTUI/include/ktui/event/event_dispatcher.hpp#L257-L258) 与 [`overlay.hpp`](../KTUI/include/ktui/tree/overlay.hpp#L397-L400) 将滚轮事件路由到 `on_pointer_move`，应拆出独立的 `on_pointer_scroll`。
- **[`Application::theme`](../KTUI/include/ktui/app/application.hpp#L74-L90) 设为 `public`**：直接调用 `app.theme.set(t)` 会静默跳过 `app.set_theme(t)` 的主题切换涟漪动画。应改为 `const Property<Theme>& theme() const`。
- **`ktui_core.hpp` 与 `ktui.hpp` 职责混乱**：`ktui_core.hpp` 遗漏了 `dispatcher.hpp`/`paint_context.hpp`/`flex_engine.hpp` 等核心非控件头，却拉入了 18 个控件头；`ktui.hpp` 反而遗漏了 `reconciliation.hpp`/`motion.hpp`/`svg_engine.hpp`/`text_measure.hpp`。

---

## 二、引入了不该引入的、导致体积与编译膨胀的地方

### 2.1 近 5 万行纯头文件控件全量拉入每个编译单元
- `KTUI/include/ktui/widgets/` 共 **49,756 行**，**0 个 `.cpp` 文件**。
- [`ktui.hpp`](../KTUI/include/ktui/ktui.hpp#L74) 无条件包含 [`widgets.h`](../KTUI/include/ktui/widgets/widgets.h)，将全部 70+ 控件（包括 [`terminal_backend.hpp`](../KTUI/include/ktui/widgets/terminal/terminal_backend.hpp#L15) 的 `<thread>`、[`vt_parser.hpp`](../KTUI/include/ktui/widgets/terminal/vt_parser.hpp#L9) 的 `<deque>`、[`tree_view_data.hpp`](../KTUI/include/ktui/widgets/tree_view/tree_view_data.hpp#L9) 与 [`virtual_list_data.hpp`](../KTUI/include/ktui/widgets/virtual_list/virtual_list_data.hpp#L7) 的 `<unordered_map>`）全部拖入所有业务 TU。
- 单个巨型 `*_logic.hpp` 动辄近千行（`data_grid_logic.hpp` 1062 行、`calendar_date_picker_logic.hpp` 991 行、`settings_card_logic.hpp` 989 行、`combobox_logic.hpp` 922 行、`tree_view_logic.hpp` 903 行），Gallery 的 87 个 `.cpp` 反复解析这 5 万行代码。
- **改进方案**：
  - 将非模板的 `RenderXxx::perform_layout()` / `paint()` / 事件处理拆到 `KTUI/src/widgets/*.cpp`。
  - 提供按控件拆分的自包含入口头（如 `<ktui/widgets/button.hpp>`），业务按需包含。
  - 提取 `SimpleWidget<Desc, RenderT>` 模板基类与统一的 `ktui_bind_two_way_impl`，消除 70 个控件中 ~2000+ 行重复样板（以及复制粘贴的 `VStackWidget` / `HStackWidget`）。

### 2.2 零调用的死模块被 `PUBLIC` 链接进 `kernetile_engine`
- [`CMakeLists.txt`](../CMakeLists.txt#L384-L393) 将以下**全仓 0 调用**的模块无条件编译并 `PUBLIC` 链接：
  - `kernetile_input`（`PointerPipeline`、`ImeStateMachine`）
  - `kernetile_platform`（`PresentationSync`）
  - `include/kernetile/ring/`（`SubmissionChannel`、`LockFreeFrameRing`、`PinnedPagePool`、`ThreadEvent`）
  - `include/kernetile/math/sdf.hpp`、`shadow.hpp`
  - [`KTUI/include/ktui/presentation/ui_compositor.hpp`](../KTUI/include/ktui/presentation/ui_compositor.hpp)（`UICompositor` 被 `ktui.hpp:71` 包含但全仓未使用）
  - [`src/hal/d3d12/embedded_vs_blit.hpp`](../src/hal/d3d12/embedded_vs_blit.hpp) 与 [`embedded_ps_blit.hpp`](../src/hal/d3d12/embedded_ps_blit.hpp)（被编入 `d3d12_device.cpp`，但 [`ui_compute_d3d12.cpp`](../src/compute/ui_compute_d3d12.cpp#L30) 传入 `init_blit = false`）
  - [`include/kernetile/cpu/image_compare.hpp`](../include/kernetile/cpu/image_compare.hpp)（仅测试使用，却被纳入总头文件 `kernetile.hpp:49`）

### 2.3 Windows 双图像解码器与缺少按需裁剪开关
- [`KTUI/CMakeLists.txt`](../KTUI/CMakeLists.txt#L59) 链接了 `windowscodecs.lib`，[`mica_wallpaper.cpp`](../KTUI/src/pal/mica_wallpaper.cpp#L95-L166) 引入 `<wincodec.h>` + `<wrl/client.h>` + COM 仅用于解码桌面壁纸，而 [`image_decoder.cpp`](../KTUI/src/presentation/image_decoder.cpp#L19-L38) 已经编入了精简版 `stb_image`。统一用 `stb_image` 即可去掉 `windowscodecs.lib` 与 WIC 代码。
- [`KTUI/CMakeLists.txt`](../KTUI/CMakeLists.txt#L8-L18) 中 `svg_engine.cpp`（整套 `nanosvg` + `nanosvgrast`）、`image_decoder.cpp`（`stb_image`）、`file_dialog.cpp`、`mica_wallpaper.cpp` 均无可选 CMake 开关（不同于 `KTUI_ENABLE_SYSTEM_TRAY` / `KTUI_ENABLE_RICH_CLIPBOARD`）。

### 2.4 公有头文件污染与残留重型 STL Include
- **拉入 `<windows.h>`**：[`kernetile.hpp`](../include/kernetile/kernetile.hpp) -> `submission_channel.hpp` -> [`thread_event.hpp`](../include/kernetile/ring/thread_event.hpp#L13) 在公有头中包含 `<windows.h>`（非 Win 下包含 `<mutex>`/`<condition_variable>`/`<chrono>`）。
- **纯虚接口头包含 9 个内部子系统头**：[`include/kernetile/renderer.hpp`](../include/kernetile/renderer.hpp#L7-L15)（包含 `text_streamer.hpp` -> `<unordered_map>`），应改用前置声明。
- **残留未使用的 `<functional>`**：项目已迁移至轻量 `ktui::Fn`，但 **13 个核心公有头 + 30+ 控件头** 仍残留 `#include <functional>`；[`reconciliation.hpp`](../KTUI/include/ktui/tree/reconciliation.hpp#L6) 与 [`win32_backend.hpp`](../KTUI/src/pal/win32_backend.hpp#L15) 残留未使用的 `<unordered_map>`；多个 `include/kernetile/` 公有头残留未使用的 `<vector>`/`<chrono>`/`<string>`。
- **单节点内存过重**：[`RenderBox`](../KTUI/include/ktui/tree/render_box.hpp#L165-L181) 直接内嵌 **15 个 `Fn<...>` 成员**（约 600–720 字节/节点），即使纯布局/文本/占位节点也会占用这部分内存；建议抽离为按需分配的 `std::unique_ptr<EventHandlers>`。

---

## 三、逻辑缺陷、并发隐患与性能问题

### 3.1 KerneTile 核心引擎
1. **全局 `CpuTileThreadPool` 数据竞争 & DLL 卸载死锁**（[`src/cpu/cpu_rasterizer.cpp`](../src/cpu/cpu_rasterizer.cpp#L23-L151)）
   - `CpuTileThreadPool::instance()` 无调用方互斥锁，多线程并发调用 `CpuTileRasterizer::render()` 会直接覆写 `m_task_ctx`/`m_task_fn`/`m_generation`，引发 UB 或 `m_done_cv` 死锁。
   - 析构函数在静态对象生命周期内 `t.join()`，在 Windows DLL 卸载期间会因 loader lock 死锁。
2. **无锁队列内存序 Bug 与回绕 Bug**
   - [`LockFreeFrameRing::submit_batch`](../include/kernetile/ring/lockfree_ring.hpp#L83-L92)：`m_avail.idx.store(release)` 后紧跟 `m_used.flags.load(relaxed)`，在 x86/ARM 的 StoreLoad 重排下会丢失唤醒；中间需要 `std::atomic_thread_fence(std::memory_order_seq_cst)`。
   - [`PinnedPagePool::get_available_page_count`](../include/kernetile/ring/pinned_page_pool.hpp#L84-L88)：`(head >= tail) ? (head - tail) : 0` 在 32 位无符号回绕时失效，应直接返回 `head - tail`。
3. **零尺寸（最小化窗口）除零与 UB**（[`tile_grid.hpp`](../include/kernetile/tile/tile_grid.hpp#L34-L58)、[`dirty_tracker.cpp`](../src/tile/dirty_tracker.cpp#L110)）
   - 当 `width == 0 || height == 0` 时 `m_num_tiles_x == 0`，触发 `std::clamp(x0, 0, -1)`（UB）、模/除零以及 `0 / 0 = NaN`。
4. **`present_computed_frame(true)` 忽略 `force_present`**（[`src/renderer.cpp`](../src/renderer.cpp#L850-L851)）
   - L850 的 `if (!m_gpu_full_frame && dirty.empty() && m_gpu_active) return true;` 排在 `!force_present` 判断之前，导致 `WM_PAINT` 等强制重绘场景被静默跳过。
5. **首帧空瓦片跳过 & 无法强制写入新缓冲区**（[`src/renderer.cpp`](../src/renderer.cpp#L13-L28)、[`L940-L943`](../src/renderer.cpp#L940-L943)）
   - `KerneTileRendererImpl` 构造未调用 `m_dirty_tracker.reset()`，首帧哈希为 0 的空/Mica 瓦片不会被判脏；`render_to_rgba8()` 在 `dirty_count == 0` 时直接返回，调用方传入全新 buffer 时无法强制输出。
6. **帧内 `m_color_atlas->reset()` 破坏已录制图元**（[`src/renderer.cpp`](../src/renderer.cpp#L691-L707)）
   - `draw_image()` 在一帧中途图集溢出时重置图集并清空像素，导致本帧前面已经入队的 `IsIcon` 图元 UV 失效。
7. **遮挡剔除忽略羽化裁剪**（[`src/tile/tile_binner.cpp`](../src/tile/tile_binner.cpp#L124-L138)）
   - `can_occlude` 只判断 `!clip_has_radius`，未排除 `kClipFlagFeatherTop` / `kClipFlagFeatherBottom`，会误剔除羽化半透明边缘后的图元。
8. **背景模糊（Backdrop Blur）多面板 Z 序与后端缺失**（[`cpu_rasterizer.cpp`](../src/cpu/cpu_rasterizer.cpp#L1624-L1683)、[`ui_compute_vulkan.cpp`](../src/compute/ui_compute_vulkan.cpp#L545-L593)）
   - CPU 光栅器按 `first_backdrop_id` 一刀切分两趟渲染，超过 1 个背景模糊面板时 Z 序错乱；且 CPU 局部脏块未强制全帧刷新，会对已模糊像素二次模糊。
   - Vulkan 后端未实现多 pass 背景模糊。
9. **忽略不抛异常的 `throw_if_failed()` 导致空指针解引用**（[`d3d12_common.hpp`](../src/hal/d3d12/d3d12_common.hpp#L14-L20)、[`d3d12_device.cpp`](../src/hal/d3d12/d3d12_device.cpp#L225)、[`ui_compute_d3d12.cpp`](../src/compute/ui_compute_d3d12.cpp#L53)）
   - 禁异常编译下 `throw_if_failed()` 仅打日志返回 `bool`，调用方忽略返回值直接调用 `serialized_sig->GetBufferPointer()` / `binary->GetBufferPointer()`。
10. **文本/输入细节缺陷**：
    - [`text_streamer.hpp`](../include/kernetile/text/text_streamer.hpp#L63-L75)：按 `glyph_id == ' '/' \t'/'\n'/'\r'` 跳过空白会误杀真实字体中 glyph index 为 9/10/13/32 的字形；且 L75 硬编码 `enable_stem_darkening = true` 忽略入参及缓存键。
    - [`cpu_rasterizer.cpp`](../src/cpu/cpu_rasterizer.cpp#L213-L218)：`uint16_t` 哨兵 `0xFFFF` 拓宽后与 `INVALID_INDEX_U32 (0xFFFFFFFF)` 比较。
    - [`pointer_pipeline.cpp`](../src/input/pointer_pipeline.cpp#L23-L44)：无符号时间戳相减可能下溢，`m_tracks` 永不淘汰旧 `pointer_id`。
    - [`ime_state_machine.cpp`](../src/input/ime_state_machine.cpp#L45-L110)：`is_valid_utf8()` 接受过长编码与代理项；`execute_wayland_commit()` 忽略 `delete_after`。
    - [`shared_text_engine.cpp`](../src/text/shared_text_engine.cpp#L43-L66)：`thread_local` 引擎若 `KerneTileRenderer` 跨线程使用会存在悬空/线程安全隐患，且每线程缓存上限高达 4096 条。

### 3.2 KTUI 框架与平台层
1. **后台线程 `Dispatcher::post_task()` 无法唤醒空闲主循环**（[`dispatcher.hpp`](../KTUI/include/ktui/app/dispatcher.hpp#L30-L34)、[`application.cpp`](../KTUI/src/app/application.cpp#L200-L262)）
   - 空闲时主循环以 `wait_events(0)` 无限阻塞，`post_task()` 未发送 `PostMessage` / `eventfd` / pipe 唤醒信号，跨线程 UI 任务会一直卡死直到下次 OS 输入到达。
2. **动画与虚拟时钟管线断联**
   - [`Application::step(float dt)`](../KTUI/src/app/application.cpp#L283-L287) 是空壳（`(void)dt`）。
   - [`AnimationManager::tick_all()`](../KTUI/include/ktui/animation/motion.hpp#L171-L227) 全仓从未被调用。
   - [`Window::render_frame()`](../KTUI/src/app/window.cpp#L275) 按窗口调用 `FrameClock::global().begin_frame()`，多窗口场景下破坏 `dt()` 与 `frame_index()`。
   - 窗口过渡动画（[`window.cpp`](../KTUI/src/app/window.cpp#L221)）与 35+ 控件共 **151 次** 直接调用 `std::chrono::steady_clock::now()`，绕过 `FrameClock` 并产生大量多余系统调用。
3. **悬空 `RenderBox*` 与重入安全问题**
   - [`OverlayManager`](../KTUI/include/ktui/tree/overlay.hpp#L510-L512) 持有裸 `m_captured_target` / `m_hovered_target`，但 [`Window::on_render_box_destroyed()`](../KTUI/src/app/window.cpp#L34-L44) 未通知清理。
   - [`EventDispatcher`](../KTUI/include/ktui/event/event_dispatcher.hpp#L81-L142) 仅在指针冒泡循环检查了 `m_tree_mutated`，隧道、悬停进出、键盘派发（L327-336）均未检查。
   - [`FocusManager::request_focus()`](../KTUI/include/ktui/event/focus_tree.hpp#L20-L42) 在 `lost_event` 回调后才更新 `m_focused_node`，重入请求焦点会被覆写。
4. **`FnStorage::move_from` 与 `Property::operator=(&&)` 违背 `noexcept`**（[`fn.hpp`](../KTUI/include/ktui/core/fn.hpp#L56-L68)、[`property.hpp`](../KTUI/include/ktui/binding/property.hpp#L34-L39)）
   - `FnStorage::move_from` 对堆/非平凡对象执行 `new` + 拷贝 + 销毁（而非指针转移），标 `noexcept` 一旦抛异常即 `std::terminate`；且调用空的非 `void` `Fn` 会空函数指针解引用。
5. **`SvgEngine` 并发 UAF 与无限增长缓存**（[`svg_engine.cpp`](../KTUI/src/presentation/svg_engine.cpp#L46-L148)）
   - `rasterize_base_r8()` 释放锁后返回 `static std::vector` 元素引用，并发扩容即悬空；`file_cache`/`base_cache` 无上限；失败读取被永久缓存且用 `std::fopen`（Windows UTF-8 路径失效）。
6. **`RenderText::perform_layout()` 换行 Bug 与 `O(N^2)` 测量**（[`text_logic.hpp`](../KTUI/include/ktui/widgets/text/text_logic.hpp#L90-L118)）
   - 仅当整行宽度 `> max_w` 时才进入换行分支，导致短多行文本（如 `"Line 1\nLine 2"`）不换行；且每次布局无条件计算 `grapheme_boundaries`，换行循环逐字形重测前缀宽度。
7. **冗余 Hit-Test 与高频堆分配**
   - [`window.cpp`](../KTUI/src/app/window.cpp#L663-L700)：`PointerMove` 与 `PointerDown` 均重复执行两次全树 `hit_test()`。
   - [`event_dispatcher.hpp`](../KTUI/include/ktui/event/event_dispatcher.hpp#L105-L129)：每次鼠标移动都堆分配 `std::unordered_set<RenderBox*>` 和两个 `std::vector`。
8. **其他逻辑/平台缺陷**：
   - [`BoxConstraints`](../KTUI/include/ktui/layout/box_constraints.hpp#L21-L25)：传入负值时 `max_width` 与未 clamp 的 `min_w` 比较，产生 `min_width > max_width` -> `std::clamp` UB。
   - [`Reconciler::sync_owned_children_keyed()`](../KTUI/include/ktui/tree/reconciliation.hpp#L82-L102)：每次先全部移除再重插（对未变节点重复触发 `on_unmounted`/`on_mounted`）且为 `O(N^2)` 线性查找；`RenderNode::on_mounted()` 未向子树传播。
   - Linux [`FileDialog`](../KTUI/src/pal/file_dialog.cpp#L318) 给 zenity 传 `--separator='\n'`（单引号字面量导致多选拆分失败）；Win32 [`FileDialog`](../KTUI/src/pal/file_dialog.cpp#L93) 泄漏 `LoadLibraryW` 句柄。
   - Linux X11 后端（[`linux_backend.hpp`](../KTUI/src/pal/linux_backend.hpp)）：漏了 `Mod4Mask`（Super 键）、`refresh_rate()` 写死 `60`、`set_ime_cursor_rect()` 未乘 DPI。
   - [`Window::on_close_requested`](../KTUI/src/app/window.cpp#L878-L897) 漏调 `UiInspector::close_devtools_window(this)`；未实现 `Tab`/`Shift+Tab` 焦点遍历。
   - [`LightMutex`](../KTUI/include/ktui/core/light_mutex.hpp#L14-L20) 纯忙等无 pause/yield，却在 [`mica_wallpaper.cpp`](../KTUI/src/pal/mica_wallpaper.cpp#L327-L328) 同步磁盘 I/O + 模糊期间全程持有。
   - [`TextBoxWidget::apply_desc_to_node`](../KTUI/include/ktui/widgets/textbox/textbox_widget.hpp#L78-L100) 重复设置 `text` 和 `placeholder`。

---

## 四、工程与代码不规范的地方

### 4.1 CMake 构建反模式
- **全局污染编译器与链接器选项**（[`CMakeLists.txt`](../CMakeLists.txt#L18-L146)）：直接调用 `add_compile_options`、`add_compile_definitions(_HAS_EXCEPTIONS=0 _HAS_STATIC_RTTI=0)` 并修改 `CMAKE_CXX_FLAGS` / `CMAKE_EXE_LINKER_FLAGS`（强制 `-fno-exceptions -fno-rtti`、`-Oz`、`-static-libstdc++`）。一旦被外部项目通过 `add_subdirectory()` / `FetchContent` 引入，会直接破坏父工程。应收敛为 `target_*` 并仅在 `PROJECT_IS_TOP_LEVEL` 时设置全局策略。
- **泄露私有源码目录为 `PUBLIC`**：`kernetile_hal`、`kernetile_text`、`kernetile_fx`、`kernetile_input`、`kernetile_platform`、`kernetile_cpu`（[`CMakeLists.txt`](../CMakeLists.txt#L180-L268)）及 [`ktui_pal`](../KTUI/CMakeLists.txt#L38-L43) 均把 `src/...`（以及 `third_party/nanosvg`）暴露为 `PUBLIC` include 目录。
- **缺少子工程开关与小瑕疵**：未提供 `KERNETILE_BUILD_EXAMPLES` / `KERNETILE_BUILD_KTUI`；测试工作目录误用 `CMAKE_SOURCE_DIR`（[`CMakeLists.txt`](../CMakeLists.txt#L467)）；硬编码 `"C:/Program Files (x86)/Windows Kits/10/bin/*/x64"`（L286）。

### 4.2 ABI 隐患、目录分裂与头文件不自包含
- **虚表布局依赖 `NDEBUG`**：[`KerneTileRenderer`](../include/kernetile/renderer.hpp#L253-L265) 将 3 个 `virtual` 方法包裹在 `#if !defined(NDEBUG)` 中，若调用方与库对 `NDEBUG` 定义不一致，会导致静默虚表错位崩溃。
- **文件扩展名与 3 文件规范破裂**：[`widgets.h`](../KTUI/include/ktui/widgets/widgets.h) 是全仓唯一的 `.h` 文件；宣称的 `_data`/`_style`/`_logic` 3 文件规范在 `text_area`、`textbox`、`dock_panel`、`navigation_view`、`terminal` 5 个控件中裂变为 5–10 个文件，且 DSL 结构体位置不统一（69 个在 `*_logic.hpp`，4 个在 `*_widget.hpp`）。
- **头文件不自包含**：`hstack_logic.hpp`、`password_box_logic.hpp`、5 个 `*_widget.hpp` 均缺失必需 `#include`（强依赖 `widgets.h` 包含顺序）；`computed.hpp` / `observable_list.hpp` 使用 `ktui::Fn` 却未 `#include <ktui/core/fn.hpp>`。
- **PAL 后端与锁风格不统一**：`linux_backend.hpp`（1589 行）与 `web_backend.hpp`（1029 行）把实现全塞进 `.hpp` 而 `.cpp` 仅 10 行占位，与 `win32`/`android` 相反；且二者仍使用 `std::mutex`，其余模块却为了减体积使用 `LightMutex`。
- **分层倒置**：[`image_decoder.cpp`](../KTUI/src/presentation/image_decoder.cpp#L1)（presentation 层）反过来 `#include <ktui/widgets/image/image_logic.hpp>`；`binding.hpp` 与 `hero_transition.hpp` 反向依赖 `widgets/widget.hpp`。

### 4.3 其他代码规范问题
- **[`UiPrimitive`](../include/kernetile/core/primitives.hpp#L20-L53) 隐式字段复用**：`shadow_blur`/`border_width`/`atlas_u0..v1` 等字段被暗中复用为渐变、边缘光、metaball、字号、图片版本号，既无 `union` 也无类型安全封装，导致 [`tile_binner.cpp`](../src/tile/tile_binner.cpp#L88-L90) 与 [`renderer.cpp`](../src/renderer.cpp#L1039-L1044) 维护脆弱的 flag 排除列表；同时 `draw_rect`/`draw_shadowed_box` 不设置 `PrimitiveFlags`，语义不一致。
- **全局可变单例泛滥**：`Application::s_instance`、`Window::s_active_window`/`s_live_windows`、`RenderBox::s_destroy_hook`、`FrameClock::global()`、`HeroCoordinator::instance()`（析构期访问存在静态析构顺序风险）、`AnimationManager::instance()` 等超过 10 处进程级全局状态。
- **零星规范瑕疵**：
  - [`log.hpp`](../include/kernetile/core/log.hpp#L11-L13) 使用 GNU 扩展 `##__VA_ARGS__`，在 C++20 `-Wpedantic` 下应改为 `__VA_OPT__(,)`。
  - [`font_engine.hpp`](../include/kernetile/text/font_engine.hpp#L37) 在非 Windows 平台无条件声明 `create_directwrite_engine()`。
  - [`ui_compute_d3d12.cpp`](../src/compute/ui_compute_d3d12.cpp#L22-L23) 使用 `using namespace hal; using namespace hal::d3d12;`。
  - [`mica_backdrop.hpp`](../KTUI/include/ktui/presentation/mica_backdrop.hpp#L17) 注释中残留个人本地绝对路径 `D:\CUI\...`。

---

## 五、优先改造路线（按 ROI 排序）

### P0：安全与正确性红线
- [x] 为 `bind_two_way` 全部写回回调补齐 `alive_token()` 守卫，修复 `OneWay/TwoWay/ConverterBinding` 移动 UAF。
- [x] 修复 `FnStorage::move_from` 指针转移语义与空非 `void` `Fn` 判空。
- [x] 修复 `Dispatcher::post_task()` 唤醒空闲主循环机制（`IPlatformBackend::wake()` + Win32 `PostThreadMessageW` / Linux self-pipe）。
- [x] 为 `OverlayManager` 增加 `forget_node()`，补全 `EventDispatcher` 各循环的 `m_tree_mutated` 守卫与 `FocusManager` 重入安全。
- [x] 修复 `CpuTileThreadPool` 并发竞争、`LockFreeFrameRing` 缺少 `seq_cst`、`PinnedPagePool` 回绕、`TileGrid`/`DirtyTracker` 零尺寸 UB、`KerneTileRenderer` 虚表受 `NDEBUG` 影响、`present_computed_frame(true)` 与 `TileBinner` 羽化遮挡剔除。
- [x] 修复 `RenderText::perform_layout()` 短多行 `\n` 失效与 `SvgEngine::rasterize_base_r8()` 解锁后返回引用 UAF。

### P1：显著改善开发手感（DX）
- [x] 提供 `State<T>` / `std::shared_ptr<Property<T>>` 绑定重载，消除业务层手动 `make_shared` 续命与上帝状态结构体。
- [x] 规范所有容器结构体：将 `Box` 的 `.clip_content`/`.min_*`/`.max_*`/`.alignment` 移到 `.child` 之前；将全部 9 个容器的 `.content` 统一为多子 `.children`（`VStack`/`HStack`/`Wrap`/`ZStack`/`Grid`）和单子 `.child`（`DockPane`/`Expander`/`NavigationView`/`SettingsCard`），并同步迁移全仓 91 个文件。
- [x] `VStack::align_items` 默认值改为 `AlignItems::Stretch`；`FlexEngine::Params` 增加 `allow_reflow` 开关（保持默认 `true` 以兼容移动端窄屏防溢出验收，需要严格单行工具栏时可显式置 `false`）。
- [x] 统一 17 个输入/选择控件的主变更回调为 `.on_change`（同步更新 `devtools_window.cpp` 与 21 个示例/测试文件）；统一 `Button`/`TextBox` 的 `corner_radius = -1.0f` 未设置哨兵；在 `RenderBox` / `EventDispatcher` / `OverlayManager` 拆分独立的 `on_pointer_scroll`（向后兼容回退到 `on_pointer_move`）。
- [x] 为 12 个 `Render*` 控件补齐 14 个无 `_value` 后缀的标准 setter 别名，并为 `Text` 增加语义化 `TextRole`（`Primary`/`Secondary`/`Muted`/`Accent`/`Title`/`Subtitle`/`Caption`）。

### P2：编译提速与二进制/内存瘦身
- [x] 清理 43 个头文件中未使用的 `<functional>`、`reconciliation.hpp`/`win32_backend.hpp` 中未使用的 `<unordered_map>`、`EventDispatcher` 去除 `<unordered_set>` 并改为零堆分配扁平复用缓冲、以及清理 `kernetile.hpp` 中拉入 `<windows.h>` 的头文件与 `ktui.hpp` 中未使用的 `ui_compositor.hpp`。
- [x] 从 `kernetile_engine` 默链移除零调用的 `kernetile_input` 与 `kernetile_platform`。
- [x] 让 `mica_wallpaper.cpp` 复用 `stb_image`，移除 `windowscodecs.lib` / WIC 依赖；在 `KTUI/CMakeLists.txt` 为 `svg_engine`/`image_decoder`/`file_dialog`/`mica_wallpaper` 增加可选 CMake 开关（默认 `ON`）。
- [x] 将 `RenderBox` 的 6 个低频拖拽回调（`on_drag_*` / `on_drop`）抽离为按需惰性分配的 `DragHandlers`（每个非拖拽 UI 节点立省 232 字节）；重型控件进一步拆分 `.cpp` 可按需渐进推进。

### P3：工程与架构规范化
- [x] 根 `CMakeLists.txt` 全局编译选项收敛至顶层构建生效、新增 `KERNETILE_BUILD_KTUI`/`KERNETILE_BUILD_EXAMPLES`、修正 `CMAKE_CURRENT_SOURCE_DIR`、`KTUI/CMakeLists.txt` 将 `third_party/nanosvg` 改为 `PRIVATE`。
- [x] `widgets.h` 规范化为 `widgets.hpp`（保留 `widgets.h` 转发头兼容）；补齐 `computed.hpp`/`observable_list.hpp`/`hstack_logic.hpp`/`password_box_logic.hpp` 自包含；修复 `BoxConstraints` 负值不变量、`LightMutex` 增加 CPU pause 提示、Win32 `FileDialog` `FreeLibrary` 泄漏、X11 `Mod4Mask`、`Window::on_close_requested` 关闭 DevTools、D3D12 空指针解引用保护；打通 `Application::step(dt)` 与 `AnimationManager::tick_all`。
- [x] 为 `UiPrimitive` 补齐零开销类型安全标志与字段复用查询辅助方法（保持严格 80B GPU 布局），清理 `mica_backdrop.hpp` 残留个人本地路径 `D:\CUI\...`、`log.hpp` 改用 C++20 `__VA_OPT__(,)`、`font_engine.hpp` 加 `_WIN32` 守卫。
