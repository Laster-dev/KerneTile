#pragma once

#include "kernetile/core/types.hpp"
#include "kernetile/core/primitives.hpp"
#include "kernetile/math/rect.hpp"
#include "kernetile/math/color.hpp"
#include "kernetile/hal/hal.hpp"
#include "kernetile/tile/tile_grid.hpp"
#include "kernetile/tile/tile_binner.hpp"
#include "kernetile/tile/dirty_tracker.hpp"
#include "kernetile/atlas/dynamic_atlas.hpp"
#include "kernetile/text/font_engine.hpp"
#include "kernetile/text/text_streamer.hpp"
#include "kernetile/fx/clip_stack.hpp"
#include "kernetile/cpu/cpu_rasterizer.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace kernetile {

// 外部 D3D12 Overlay 注入配置（供游戏 Present Hook / 宿主渲染循环叠加绘制，不创建 SwapChain 且不调用 Present）
struct ExternalD3D12Target {
    void* device{nullptr};          // ID3D12Device* (游戏/宿主已有设备)
    void* command_queue{nullptr};   // ID3D12CommandQueue* (当 draw_params.command_list 为 nullptr 时必填)
    uint32_t rtv_format{28};        // DXGI_FORMAT (默认 28 = DXGI_FORMAT_R8G8B8A8_UNORM)
    uint32_t frame_count{2};        // 并发帧槽数量 (建议与宿主 SwapChain BufferCount 一致，范围 2..4)
};

// 单帧外部 D3D12 Overlay 叠加参数
struct ExternalD3D12DrawParams {
    void* command_list{nullptr};       // 可选: ID3D12GraphicsCommandList* (已 Reset 处于录制状态)。为 nullptr 时内部录制并提交到 command_queue
    void* back_buffer{nullptr};        // ID3D12Resource* (当 transition_back_buffer 为 true 时必填)
    uintptr_t rtv_handle{0};           // D3D12_CPU_DESCRIPTOR_HANDLE::ptr，指向当前帧目标 RTV
    uint32_t state_before{0};          // D3D12_RESOURCE_STATES (默认 0 = D3D12_RESOURCE_STATE_PRESENT)
    uint32_t state_after{0};           // D3D12_RESOURCE_STATES (默认 0 = D3D12_RESOURCE_STATE_PRESENT)
    bool transition_back_buffer{true}; // 是否自动在 state_before <-> RENDER_TARGET <-> state_after 之间插入屏障
};

// 外部 D3D11 Overlay 注入配置（纯 GPU cs_5_0 计算着色器 + 预乘 Alpha 叠加，不创建 SwapChain 且不调用 Present）
struct ExternalD3D11Target {
    void* device{nullptr};          // ID3D11Device*
    void* device_context{nullptr};  // 可选: ID3D11DeviceContext* (若为 nullptr 则自动获取 ImmediateContext)
};

// 单帧外部 D3D11 Overlay 叠加参数
struct ExternalD3D11DrawParams {
    void* rtv{nullptr};                  // 可选: ID3D11RenderTargetView* (为空时从 back_buffer 创建或复用当前 OM 绑定的 RTV[0])
    void* back_buffer{nullptr};          // 可选: ID3D11Texture2D* (当 rtv 为 nullptr 时用于创建/缓存 RTV)
    bool save_and_restore_state{true};   // 保存并恢复宿主 OM/RS/CS/Shader/Viewport 状态
};

// 外部 D3D9 Overlay 注入配置（基于多核 CPU 脏瓦片光栅 + D3DUSAGE_DYNAMIC 预乘 Alpha 叠加，兼容 D3D9 与 D3D9Ex）
struct ExternalD3D9Target {
    void* device{nullptr};          // IDirect3DDevice9*
};

// 单帧外部 D3D9 Overlay 叠加参数
struct ExternalD3D9DrawParams {
    bool save_and_restore_state{true};   // 使用 IDirect3DStateBlock9 保存并恢复宿主 D3D9 渲染状态
};

struct RendererConfig {
    uint32_t width{1920};
    uint32_t height{1080};
    uint32_t atlas_size{1024};           // 动态字形/蒙版图集边长 (默认 1024x1024 仅 1MB，溢出自动驱逐；辅助/浮动窗可设为 512)
    uint32_t color_atlas_size{512};      // 彩色 RGBA8 位图/ClearType 图集初始边长 (按需惰性分配，初始 512x512 仅 1MB，超容自动扩容至 2048)
    bool prefer_warp{false};             // 是否优先使用 D3D12 WARP 软件适配器
    bool force_cpu_fallback{false};      // 是否强制使用纯 CPU 瓦片光栅器
    bool enable_occlusion_culling{true}; // 是否启用前端实心矩形遮挡剔除
    bool enable_dithering{true};         // R1: 是否启用 8-bit IGN 抖动降噪 (默认开启，可手动关闭)
    bool enable_pixel_snapping{true};    // R2: 是否启用分数 DPI 物理像素网格对齐 (默认开启，可手动关闭)
    bool enable_font_gamma{true};        // 暗色/亮色文字光渗补偿 (Irradiation Illusion Compensation，默认开启，可手动关闭)
    bool enable_acrylic_grain{false};    // 零纹理亚克力微颗粒噪点 (Zero-Texture Acrylic Micro-Grain，按需开启)
    bool transparent_swapchain{false};   // 透明合成交换链 (Windows DirectComposition 预乘 Alpha，用于系统原生 Mica/Acrylic)
    uint32_t cpu_thread_count{0};        // CPU 光栅化并发上限，含调用线程。0 自适应，1 单线程
};

struct FrameStats {
    uint32_t frame_index{0};
    uint32_t total_primitives{0};
    uint32_t total_tiles{0};
    uint32_t dirty_tiles{0};
    double   culling_ratio{0.0};       // 脏块剔除百分比 (0.0% - 100.0%)
    double   cpu_binning_time_us{0.0}; // CPU 瓦片分箱耗时 (微秒)
    double   render_time_us{0.0};      // 渲染通道耗时 (微秒)
};

// ============================================================================
// KerneTile 引擎统一工业级渲染器门面 API
// 串联 HAL、计算着色器、瓦片分箱、动态图集、文本排版、视觉特效与软件回退
// ============================================================================
class KerneTileRenderer {
public:
    static std::unique_ptr<KerneTileRenderer> create(const RendererConfig& config = {});
    static void prewarm_gpu_async(void* native_handle, bool prefer_warp = false);
    virtual ~KerneTileRenderer() = default;

    virtual void resize(uint32_t new_width, uint32_t new_height) = 0;

    // 帧生命周期控制
    virtual void begin_frame() = 0;
    virtual void end_frame() = 0;
    [[nodiscard]] virtual bool has_atlas_overflowed() const noexcept { return false; }
    virtual void reset_text_atlases() {}

    // 绘制命令录入
    virtual void push_primitive(const core::UiPrimitive& prim) = 0;
    virtual uint32_t push_clip(math::Rect rect, float corner_radius = 0.0f) = 0;
    virtual uint32_t push_feathered_clip(
        math::Rect rect,
        float corner_radius = 0.0f,
        float top_feather_px = 0.0f,
        float bottom_feather_px = 0.0f,
        float left_feather_px = 0.0f,
        float right_feather_px = 0.0f) {
        (void)top_feather_px; (void)bottom_feather_px;
        (void)left_feather_px; (void)right_feather_px;
        return push_clip(rect, corner_radius);
    }
    virtual void pop_clip() = 0;

    // 高层便捷绘制 API
    virtual void draw_rect(
        math::Rect rect,
        math::Color color,
        float corner_radius = 0.0f,
        float border_width = 0.0f) = 0;

    virtual void draw_shadowed_box(
        math::Rect rect,
        math::Color color,
        float corner_radius,
        float shadow_blur,
        float shadow_spread,
        math::Vec2 shadow_offset) = 0;

    virtual void draw_text(
        std::string_view text,
        float x,
        float y,
        float font_size,
        math::Color color) = 0;

    virtual void draw_text_scaled(std::string_view text, float x, float y, float font_size,
                                  math::Color color, float scale, uint16_t font_weight = 400,
                                  bool italic = false, std::string_view font_family = "",
                                  bool tabular_nums = false, bool font_gamma = true) {
        (void)font_weight; (void)italic; (void)font_family; (void)tabular_nums; (void)font_gamma;
        draw_text(text, x * scale, y * scale, font_size * scale, color);
    }

    virtual void set_dithering_enabled(bool enabled) { (void)enabled; }
    [[nodiscard]] virtual bool is_dithering_enabled() const noexcept { return true; }

    virtual void set_pixel_snapping_enabled(bool enabled) { (void)enabled; }
    [[nodiscard]] virtual bool is_pixel_snapping_enabled() const noexcept { return true; }

    virtual void set_font_gamma_enabled(bool enabled) { (void)enabled; }
    [[nodiscard]] virtual bool is_font_gamma_enabled() const noexcept { return true; }
    virtual void set_cleartype_enabled(bool enabled) { (void)enabled; }
    [[nodiscard]] virtual bool is_cleartype_enabled() const noexcept { return false; }

    virtual void set_acrylic_grain_enabled(bool enabled) { (void)enabled; }
    [[nodiscard]] virtual bool is_acrylic_grain_enabled() const noexcept { return false; }
    virtual void set_cpu_thread_count(uint32_t count) noexcept { (void)count; }

    virtual void draw_linear_gradient(
        math::Rect rect,
        math::Color start_color,
        math::Color end_color,
        math::Vec2 start_pt,
        math::Vec2 end_pt,
        float corner_radius = 0.0f,
        float border_width = 0.0f,
        bool oklab = true) {
        (void)rect; (void)start_color; (void)end_color; (void)start_pt; (void)end_pt;
        (void)corner_radius; (void)border_width; (void)oklab;
    }

    // 方向性玻璃高光内描边 (Directional Fresnel Rim Highlight)
    virtual void draw_directional_rim(
        math::Rect rect,
        math::Color top_highlight,
        math::Color bottom_shadow,
        float corner_radius = 8.0f,
        float border_width = 1.0f,
        math::Vec2 light_dir = {0.0f, -1.0f},
        float inner_glow = 0.35f) {
        (void)rect; (void)top_highlight; (void)bottom_shadow;
        (void)corner_radius; (void)border_width; (void)light_dir; (void)inner_glow;
    }

    // 零纹理亚克力微颗粒噪点表面 (Zero-Texture Acrylic Micro-Grain)
    virtual void draw_acrylic_panel(
        math::Rect rect,
        math::Color tint,
        float corner_radius = 8.0f,
        float grain_amount = 0.028f,
        float grain_scale = 1.0f) {
        (void)rect; (void)tint; (void)corner_radius; (void)grain_amount; (void)grain_scale;
    }

    // 实时重度背景毛玻璃模糊表面 (Backdrop Blur Filter, 无颗粒噪点)
    virtual void draw_backdrop_blur(
        math::Rect rect,
        math::Color tint,
        float corner_radius = 8.0f,
        float blur_radius = 36.0f) {
        (void)rect; (void)tint; (void)corner_radius; (void)blur_radius;
    }

    // 解析高斯内阴影 (Analytic SDF Inset Shadow)
    virtual void draw_inset_shadow(
        math::Rect rect,
        math::Color shadow_color,
        float corner_radius = 6.0f,
        float blur_sigma = 6.0f,
        float spread = 0.0f,
        math::Vec2 offset = {0.0f, 2.0f}) {
        (void)rect; (void)shadow_color; (void)corner_radius; (void)blur_sigma; (void)spread; (void)offset;
    }

    // 原生解析抗锯齿胶囊线段 (物理像素坐标，单图元免千级圆点采样)
    virtual void draw_line(
        math::Vec2 p1,
        math::Vec2 p2,
        math::Color color,
        float stroke_width = 1.0f) {
        (void)p1; (void)p2; (void)color; (void)stroke_width;
    }

    // 原生波形/面积带图元 (物理像素坐标，1 序列 = 1 图元)
    // bounds 为图元覆盖盒；采样点 i 的坐标 x = x0 + i*dx, y = y_base + h[i]*y_scale
    // heights 为归一化高度 [0,1]，内部追加到 1D 高度缓冲并返回起始下标
    virtual void draw_waveform(
        math::Rect bounds,
        float x0, float dx,
        float y_base, float y_scale,
        std::span<const float> heights,
        math::Color stroke_color,
        float stroke_width,
        float fill_alpha,
        float dash_period = 0.0f,
        float dash_duty = 0.5f) {
        (void)bounds; (void)x0; (void)dx; (void)y_base; (void)y_scale;
        (void)heights; (void)stroke_color; (void)stroke_width;
        (void)fill_alpha; (void)dash_period; (void)dash_duty;
    }

    virtual void draw_pointer_reveal(
        math::Rect widget_bounds,
        math::Vec2 cursor_pos,
        float radius,
        math::Color color,
        float corner_radius = 0.0f,
        float border_width = 0.0f,
        float edge_intensity = 1.0f) {
        (void)widget_bounds; (void)cursor_pos; (void)radius; (void)color;
        (void)corner_radius; (void)border_width; (void)edge_intensity;
    }

    virtual void draw_pointer_reveal_rounded(
        math::Rect widget_bounds,
        math::Vec2 cursor_pos,
        float radius,
        math::Color color,
        float radius_tl,
        float radius_tr,
        float radius_br,
        float radius_bl,
        float border_width = 0.0f,
        float edge_intensity = 1.0f) {
        const float max_r = (radius_tl > radius_tr ? radius_tl : radius_tr);
        const float max_b = (radius_br > radius_bl ? radius_br : radius_bl);
        draw_pointer_reveal(widget_bounds, cursor_pos, radius, color,
                            max_r > max_b ? max_r : max_b, border_width, edge_intensity);
    }

    // R8 Alpha 蒙版缓存绘制 (供 NanoSVG 矢量图标等光栅化至 DynamicAtlas 后单图元极速着色渲染)
    [[nodiscard]] virtual bool has_cached_mask(uint64_t cache_key) const noexcept {
        (void)cache_key;
        return false;
    }

    virtual void draw_alpha_mask(
        uint64_t cache_key,
        math::Rect dst_rect_px,
        uint32_t mask_width,
        uint32_t mask_height,
        const uint8_t* alpha_pixels,
        math::Color tint) {
        (void)cache_key; (void)dst_rect_px; (void)mask_width; (void)mask_height; (void)alpha_pixels; (void)tint;
    }

    // 彩色 RGBA8 位图缓存绘制 (支持圆角裁剪、着色调制与子区域 UV 裁剪，覆盖 CPU / D3D12 / Vulkan / WebGPU 全后端)
    [[nodiscard]] virtual bool has_cached_image(uint64_t cache_key) const noexcept {
        (void)cache_key;
        return false;
    }

    virtual void invalidate_cached_image(uint64_t cache_key) {
        (void)cache_key;
    }

    virtual void draw_image(
        uint64_t cache_key,
        math::Rect dst_rect_px,
        uint32_t img_width,
        uint32_t img_height,
        const uint8_t* rgba8_pixels,
        float corner_radius = 0.0f,
        math::Color tint = {1.0f, 1.0f, 1.0f, 1.0f},
        math::Rect uv_rect = {0.0f, 0.0f, 1.0f, 1.0f},
        uint32_t frame_revision = 0) {
        (void)cache_key; (void)dst_rect_px; (void)img_width; (void)img_height;
        (void)rgba8_pixels; (void)corner_radius; (void)tint; (void)uv_rect; (void)frame_revision;
    }

    // 持久化动态缓冲直通绘制 (调用方保证 rgba8_pixels 存活至本帧渲染完毕；纯 CPU 模式免图集二次拷贝，GPU 模式自动回退 draw_image)
    virtual void draw_direct_image(
        uint64_t cache_key,
        math::Rect dst_rect_px,
        uint32_t img_width,
        uint32_t img_height,
        const uint8_t* rgba8_pixels,
        float corner_radius = 0.0f,
        math::Color tint = {1.0f, 1.0f, 1.0f, 1.0f},
        math::Rect uv_rect = {0.0f, 0.0f, 1.0f, 1.0f},
        uint32_t frame_revision = 0) {
        draw_image(cache_key, dst_rect_px, img_width, img_height, rgba8_pixels,
                   corner_radius, tint, uv_rect, frame_revision);
    }

    // 离屏渲染呈现输出至内存缓冲 (RGBA8 格式)
    virtual void render_to_rgba8(uint8_t* dst_buffer) = 0;

    // 离屏渲染呈现输出至 BGRA8 内存缓冲 (供 Win32 GDI DIBSection 零拷贝直出，默认回退 RGBA8)
    virtual void render_to_bgra8(uint8_t* dst_buffer) {
        render_to_rgba8(dst_buffer);
    }

    // 路线 3: 局部脏矩形直写 BGRA8 (彻底绕过全屏 TileBinner 与 4000 瓦片 DirtyTracker Hash，不污染全屏哈希状态)
    virtual void render_region_to_bgra8(
        uint8_t* dst_buffer,
        uint32_t dirty_x, uint32_t dirty_y,
        uint32_t dirty_w, uint32_t dirty_h) {
        (void)dirty_x; (void)dirty_y; (void)dirty_w; (void)dirty_h;
        render_to_bgra8(dst_buffer);
    }

    // 局部脏矩形直写 RGBA8 (与 render_region_to_bgra8 对称，不污染全屏哈希状态)
    virtual void render_region_to_rgba8(
        uint8_t* dst_buffer,
        uint32_t dirty_x, uint32_t dirty_y,
        uint32_t dirty_w, uint32_t dirty_h) {
        (void)dirty_x; (void)dirty_y; (void)dirty_w; (void)dirty_h;
        render_to_rgba8(dst_buffer);
    }

    // 局部脏矩形直写并临时覆盖 Mica 背景色场（不修改 m_mica_grid 也不重置 DirtyTracker）
    virtual void render_region_with_mica(
        uint8_t* dst_buffer,
        uint32_t dirty_x, uint32_t dirty_y,
        uint32_t dirty_w, uint32_t dirty_h,
        bool output_bgra8,
        bool mica_enabled,
        const std::array<uint32_t, 16>& mica_grid) {
        (void)mica_enabled; (void)mica_grid;
        if (output_bgra8) {
            render_region_to_bgra8(dst_buffer, dirty_x, dirty_y, dirty_w, dirty_h);
        } else {
            render_region_to_rgba8(dst_buffer, dirty_x, dirty_y, dirty_w, dirty_h);
        }
    }

    // 供路线 1-B 局部直通滚动捕获前序背景图元并精确回放 (零色差还原任意多层嵌套容器背景)
    [[nodiscard]] virtual size_t recorded_primitive_count() const noexcept { return 0; }
    virtual void capture_backdrop_primitives(
        math::Rect region_px, size_t max_prim_index, std::vector<core::UiPrimitive>& out) const {
        (void)region_px; (void)max_prim_index; out.clear();
    }
    [[nodiscard]] virtual bool has_overlapping_primitives_after(
        math::Rect region_px, size_t min_prim_index) const {
        (void)region_px; (void)min_prim_index; return true;
    }
    [[nodiscard]] virtual bool capture_intersecting_backdrop_primitives(
        math::Rect region_px, size_t max_prim_index, std::vector<core::UiPrimitive>& out) const {
        (void)region_px; (void)max_prim_index; out.clear(); return false;
    }
    virtual void invalidate_dirty_region(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
        (void)x; (void)y; (void)w; (void)h;
    }
    virtual void push_raw_primitives(std::span<const core::UiPrimitive> prims) {
        (void)prims;
    }

    // 通知本帧 CPU 光栅化跳过已由 Scroll-Blit 搬移的完整安全矩形 (仅对下一次 render_to_* 生效)
    virtual void set_scroll_blit_skip_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
        (void)x; (void)y; (void)w; (void)h;
    }

    // 通知本帧 GPU 计算呈现执行局部 Scroll-Blit 并跳过安全内区瓦片重绘 (仅对下一次 present_computed_frame 生效)
    virtual void set_gpu_scroll_blit(uint32_t vx0, uint32_t vy0, uint32_t vx1, uint32_t vy1, int32_t dy_px,
                                     const float* extra_dirty_ltrb = nullptr, uint32_t extra_dirty_count = 0) {
        (void)vx0; (void)vy0; (void)vx1; (void)vy1; (void)dy_px;
        (void)extra_dirty_ltrb; (void)extra_dirty_count;
    }

    // 图表水平滚动增量搬移：多区域整数像素平移 + 每区域额外强制重绘矩形 (ltrb 以像素为单位)
    struct ChartScrollRegionPx {
        uint32_t x0{0};
        uint32_t y0{0};
        uint32_t x1{0};
        uint32_t y1{0};
        int32_t dx_px{0};
        const uint32_t* extra_ltrb{nullptr};
        uint32_t extra_count{0};
    };
    virtual void set_gpu_chart_scroll_blits(const ChartScrollRegionPx* regions, size_t count) {
        (void)regions; (void)count;
    }

    virtual void set_compute_target(void* window, void* display = nullptr) { (void)window; (void)display; }
    virtual bool compute_ready() const noexcept { return false; }
    virtual bool present_computed_frame(bool force_present = false) { (void)force_present; return false; }

    // 外部 D3D12 Overlay 模式 (用于游戏 Present Hook 或宿主渲染器末段透明叠加，不自建 SwapChain、不调用 Present)
    virtual void set_external_d3d12_target(const ExternalD3D12Target& target) { (void)target; }
    [[nodiscard]] virtual bool external_d3d12_ready() const noexcept { return false; }
    virtual bool present_external_d3d12_frame(const ExternalD3D12DrawParams& params) { (void)params; return false; }

    // 外部 D3D11 Overlay 模式 (纯 GPU cs_5_0 计算着色器 + 预乘 Alpha 叠加，不自建 SwapChain、不调用 Present)
    virtual void set_external_d3d11_target(const ExternalD3D11Target& target) { (void)target; }
    [[nodiscard]] virtual bool external_d3d11_ready() const noexcept { return false; }
    virtual bool present_external_d3d11_frame(const ExternalD3D11DrawParams& params) { (void)params; return false; }

    // 外部 D3D9 Overlay 模式 (不自建 SwapChain、不调用 Present/EndScene，兼容 D3D9/D3D9Ex)
    virtual void set_external_d3d9_target(const ExternalD3D9Target& target) { (void)target; }
    [[nodiscard]] virtual bool external_d3d9_ready() const noexcept { return false; }
    virtual bool present_external_d3d9_frame(const ExternalD3D9DrawParams& params) { (void)params; return false; }

    // 供 D3D9 Reset() 前释放 D3DPOOL_DEFAULT 外部叠加资源（等价于 ImGui_ImplDX9_InvalidateDeviceObjects）
    virtual void invalidate_external_device_objects() {}

    // 自算云母背景 (4x4 屏幕空间模糊壁纸色场，D3D12 / Vulkan / WebGPU / CPU 全后端零额外纹理一致渲染)
    virtual void set_mica_backdrop(bool enabled, const std::array<uint32_t, 16>& grid) {
        (void)enabled; (void)grid;
    }

    // 标记业务场景图元录制结束（Debug 模式下后续推入的调试浮层不计入场景脏瓦片统计；Release 下为空实现以保持 ABI/vtable 稳定）
    virtual void mark_scene_end() {}

    // 业务场景（不含调试浮层）帧统计与脏瓦片列表，供 F12 DevTools 零自激观测使用
    virtual const FrameStats& get_last_scene_stats() const {
        return get_last_frame_stats();
    }

    virtual const std::vector<tile::DirtyTileInfo>& get_last_scene_dirty_tiles() const {
        return get_last_dirty_tiles();
    }

    // 性能指标查询
    virtual const FrameStats& get_last_frame_stats() const = 0;

    // 获取上一帧脏区域外接矩形 (像素坐标)，若无脏区则返回 false
    virtual bool get_last_dirty_bounds(uint32_t& out_x, uint32_t& out_y, uint32_t& out_w, uint32_t& out_h) const {
        (void)out_x; (void)out_y; (void)out_w; (void)out_h;
        return false;
    }

    // 获取上一帧所有脏瓦片列表
    virtual const std::vector<tile::DirtyTileInfo>& get_last_dirty_tiles() const {
        static const std::vector<tile::DirtyTileInfo> kEmpty{};
        return kEmpty;
    }

    // 获取底层设备
    virtual hal::GraphicsDevice* get_device() const = 0;
    virtual bool is_hardware_accelerated() const = 0;

    // A local paint cannot reproduce a backdrop pass or a shadow outside the saved viewport.
    [[nodiscard]] virtual bool supports_local_paint(math::Rect, size_t, size_t) const noexcept {
        return false;
    }
};

} // namespace kernetile
