#include "test_common.hpp"
#include "kernetile/cpu/cpu_rasterizer.hpp"
#include "kernetile/math/color_space.hpp"
#include "kernetile/tile/tile_binner.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <cassert>
#define KTUI_CHECK(expr) do { if (!(expr)) { std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << ": " #expr << "\n"; std::exit(1); } } while (0)

#include <vector>

#define KT_CHECK(cond)                                                                         \
    do {                                                                                       \
        if (!(cond)) {                                                                         \
            std::cerr << "FAIL at " << __FILE__ << ":" << __LINE__ << ": " #cond << std::endl; \
            std::exit(1);                                                                      \
        }                                                                                      \
    } while (false)

using namespace kernetile::cpu;
using namespace kernetile::core;
using namespace kernetile::tile;

void test_adaptive_concurrency_dispatcher() {
    std::cout << "[Test 1] Testing Adaptive Concurrency Dispatcher Thread Counts..." << std::endl;

    const uint32_t host_cores = 16;

    // 1. 极小局部重绘 (<= 8 瓦片，如光标闪烁): 必须返回 1 线程，避免线程上下文切换开销
    KTUI_CHECK(CpuTileRasterizer::calculate_worker_threads(1, host_cores) == 1);
    KTUI_CHECK(CpuTileRasterizer::calculate_worker_threads(4, host_cores) == 1);
    KTUI_CHECK(CpuTileRasterizer::calculate_worker_threads(8, host_cores) == 1);

    // 2. 中小交互 (<= 64 瓦片，如按钮悬停/下拉菜单): 启动 2-4 线程
    uint32_t t_medium = CpuTileRasterizer::calculate_worker_threads(32, host_cores);
    KTUI_CHECK(t_medium >= 2 && t_medium <= 4);

    // 3. 大面积/全屏重绘 (> 64 瓦片): 启动最大 8 线程
    uint32_t t_large = CpuTileRasterizer::calculate_worker_threads(500, host_cores);
    KTUI_CHECK(t_large >= 4 && t_large <= 8);

    std::cout << "  -> Adaptive concurrency dispatcher PASSED." << std::endl;
}

void test_cpu_tile_rasterization() {
    std::cout << "[Test 2] Testing Pure CPU Tile Rasterization Output..." << std::endl;

    const uint32_t width = 64;
    const uint32_t height = 64;
    std::vector<uint8_t> framebuffer(width * height * 4, 0);

    // 构造一个翡翠绿圆角矩形图元 [16, 16, 48, 48], 圆角 8.0, 纯翡翠绿 RGBA=(0.0, 0.8, 0.4, 1.0)
    UiPrimitive prim{};
    prim.min_x = 16.0f;
    prim.min_y = 16.0f;
    prim.max_x = 48.0f;
    prim.max_y = 48.0f;
    prim.radius_top_left = 8.0f;
    prim.radius_top_right = 8.0f;
    prim.radius_bottom_right = 8.0f;
    prim.radius_bottom_left = 8.0f;
    prim.color_r = 0.0f;
    prim.color_g = 0.8f;
    prim.color_b = 0.4f;
    prim.color_a = 1.0f;

    std::vector<UiPrimitive> primitives = {prim};

    TileGrid grid(width, height);
    TileBinner binner;
    BinningResult bin_res = binner.bin_primitives(grid, primitives);

    // 提取脏瓦片
    std::vector<uint32_t> dirty_tiles;
    for (uint32_t i = 0; i < grid.get_total_tiles(); ++i) {
        if (bin_res.headers[i].primitive_count > 0) {
            dirty_tiles.push_back(i);
        }
    }
    KTUI_CHECK(!dirty_tiles.empty());

    CpuTileRasterizer::RenderParams params{};
    params.width = width;
    params.height = height;
    params.primitives = primitives;
    params.tile_indices = bin_res.indices;
    params.tile_headers = bin_res.headers;
    params.dirty_tiles = dirty_tiles;
    params.thread_count = 1;

    CpuTileRasterizer::render(params, framebuffer.data());

    // 校验中心点像素 (32, 32)：必须为纯翡翠绿 (R=0, G=204, B=102, A=255)
    size_t center_idx = (32 * width + 32) * 4;
    std::cout << "  Center pixel RGBA: ("
              << static_cast<int>(framebuffer[center_idx + 0]) << ", "
              << static_cast<int>(framebuffer[center_idx + 1]) << ", "
              << static_cast<int>(framebuffer[center_idx + 2]) << ", "
              << static_cast<int>(framebuffer[center_idx + 3]) << ")" << std::endl;

    KTUI_CHECK(framebuffer[center_idx + 0] == 0);
    KTUI_CHECK(framebuffer[center_idx + 1] == 204);
    KTUI_CHECK(framebuffer[center_idx + 2] == 102);
    KTUI_CHECK(framebuffer[center_idx + 3] == 255);

    // 校验外部像素 (4, 4)：必须完全透明 (0, 0, 0, 0)
    size_t out_idx = (4 * width + 4) * 4;
    KTUI_CHECK(framebuffer[out_idx + 3] == 0);

    std::cout << "  -> Pure CPU tile rasterization PASSED." << std::endl;
}

static uint16_t pack_unorm16(float v) {
    return static_cast<uint16_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 65535.0f));
}

void test_ign_dithering_and_linear_gradient() {
    std::cout << "[Test 3] Testing R1 IGN Dithering (Gradient, Mica, Gaussian Shadow)..." << std::endl;

    const uint32_t width = 256;
    const uint32_t height = 64;
    TileGrid grid(width, height);
    TileBinner binner;

    std::vector<uint32_t> all_tiles(grid.get_total_tiles());
    for (uint32_t i = 0; i < grid.get_total_tiles(); ++i) all_tiles[i] = i;

    // 1. Shallow linear gradient ramp [0, 0, 256, 32] from 0 to 16/255 (16 px per 1 LSB step)
    UiPrimitive grad{};
    grad.min_x = 0.0f; grad.min_y = 0.0f;
    grad.max_x = 256.0f; grad.max_y = 32.0f;
    grad.color_r = 0.0f; grad.color_g = 0.0f; grad.color_b = 0.0f; grad.color_a = 1.0f;
    const float end_val = 16.0f / 255.0f;
    grad.atlas_u0 = pack_unorm16(end_val);
    grad.atlas_v0 = pack_unorm16(end_val);
    grad.atlas_u1 = pack_unorm16(end_val);
    grad.atlas_v1 = pack_unorm16(1.0f);
    grad.shadow_offset_x = 0.0f; grad.shadow_offset_y = 0.0f;
    grad.shadow_blur = 256.0f;   grad.shadow_spread = 0.0f;
    grad.flags = static_cast<uint16_t>(PrimitiveFlags::HasLinearGradient);

    std::vector<UiPrimitive> prims = {grad};
    auto bin_res = binner.bin_primitives(grid, prims);

    std::vector<uint8_t> fb_off(width * height * 4, 0);
    std::vector<uint8_t> fb_on(width * height * 4, 0);

    CpuTileRasterizer::RenderParams params{};
    params.width = width;
    params.height = height;
    params.primitives = prims;
    params.tile_indices = bin_res.indices;
    params.tile_headers = bin_res.headers;
    params.dirty_tiles = all_tiles;
    params.thread_count = 1;
    params.enable_dithering = false;
    CpuTileRasterizer::render(params, fb_off.data());

    params.enable_dithering = true;
    CpuTileRasterizer::render(params, fb_on.data());

    auto max_flat_run = [&](const std::vector<uint8_t>& fb, uint32_t y) {
        uint32_t best = 1, cur = 1;
        for (uint32_t x = 1; x < width; ++x) {
            uint8_t prev = fb[(y * width + x - 1) * 4];
            uint8_t curr = fb[(y * width + x) * 4];
            if (curr == prev) {
                cur++;
                best = std::max(best, cur);
            } else {
                cur = 1;
            }
        }
        return best;
    };

    const uint32_t run_off = max_flat_run(fb_off, 16);
    const uint32_t run_on = max_flat_run(fb_on, 16);
    KT_CHECK(run_off >= 12);
    KT_CHECK(run_on < run_off);

    int max_err = 0;
    for (uint32_t x = 0; x < width; ++x) {
        const size_t idx = (16 * width + x) * 4;
        KT_CHECK(fb_on[idx + 3] == 255); // Alpha must never be dithered
        const float ideal = ((static_cast<float>(x) + 0.5f) / 256.0f) * 16.0f;
        const int err = static_cast<int>(std::ceil(std::abs(static_cast<float>(fb_on[idx]) - ideal)));
        max_err = std::max(max_err, err);
    }
    KT_CHECK(max_err <= 1);

    // 2. Dark-mode Mica ramp (empty primitives -> fill_mica_to_fb)
    std::vector<UiPrimitive> empty_prims;
    auto bin_empty = binner.bin_primitives(grid, empty_prims);
    std::array<uint32_t, 16> mica_grid{};
    for (uint32_t gy = 0; gy < 4; ++gy) {
        for (uint32_t gx = 0; gx < 4; ++gx) {
            uint32_t c = 10u + gx * 3u;
            mica_grid[gy * 4 + gx] = c | (c << 8) | (c << 16) | (255u << 24);
        }
    }
    params.primitives = empty_prims;
    params.tile_indices = bin_empty.indices;
    params.tile_headers = bin_empty.headers;
    params.mica_enabled = true;
    params.mica_grid = mica_grid;

    params.enable_dithering = false;
    CpuTileRasterizer::render(params, fb_off.data());
    params.enable_dithering = true;
    CpuTileRasterizer::render(params, fb_on.data());

    KT_CHECK(max_flat_run(fb_off, 10) >= 16);
    KT_CHECK(max_flat_run(fb_on, 10) < max_flat_run(fb_off, 10));
    for (uint32_t x = 0; x < width; ++x) {
        KT_CHECK(fb_on[(10 * width + x) * 4 + 3] == 255);
    }

    // 3. Large-radius analytical Gaussian shadow over dark background
    UiPrimitive bg{};
    bg.min_x = 0.0f; bg.min_y = 0.0f; bg.max_x = 256.0f; bg.max_y = 64.0f;
    bg.color_r = 0.15f; bg.color_g = 0.15f; bg.color_b = 0.15f; bg.color_a = 1.0f;

    UiPrimitive shadow_box{};
    shadow_box.min_x = 16.0f; shadow_box.min_y = 16.0f;
    shadow_box.max_x = 80.0f; shadow_box.max_y = 48.0f;
    shadow_box.color_r = 0.0f; shadow_box.color_g = 0.0f; shadow_box.color_b = 0.0f; shadow_box.color_a = 0.4f;
    shadow_box.shadow_blur = 24.0f;

    std::vector<UiPrimitive> shadow_prims = {bg, shadow_box};
    auto bin_shadow = binner.bin_primitives(grid, shadow_prims);
    params.mica_enabled = false;
    params.primitives = shadow_prims;
    params.tile_indices = bin_shadow.indices;
    params.tile_headers = bin_shadow.headers;

    params.enable_dithering = false;
    CpuTileRasterizer::render(params, fb_off.data());
    params.enable_dithering = true;
    CpuTileRasterizer::render(params, fb_on.data());

    uint32_t diff_pixels = 0;
    for (uint32_t x = 80; x < 150; ++x) {
        const size_t idx = (32 * width + x) * 4;
        if (fb_on[idx] != fb_off[idx]) ++diff_pixels;
        KT_CHECK(std::abs(static_cast<int>(fb_on[idx]) - static_cast<int>(fb_off[idx])) <= 1);
    }
    KT_CHECK(diff_pixels > 0);

    std::cout << "  -> IGN dithering (Gradient, Mica, Gaussian Shadow) PASSED." << std::endl;
}

void test_pointer_reveal_cpu() {
    std::cout << "[Test 4] Testing R3 IsPointerReveal (Surface, Edge, Rounded Clip, R=0)..." << std::endl;

    const uint32_t width = 256;
    const uint32_t height = 160;
    TileGrid grid(width, height);
    TileBinner binner;

    std::vector<uint32_t> all_tiles(grid.get_total_tiles());
    for (uint32_t i = 0; i < grid.get_total_tiles(); ++i) all_tiles[i] = i;

    ClipRect widget_clip{};
    widget_clip.min_x = 40.0f; widget_clip.min_y = 40.0f;
    widget_clip.max_x = 240.0f; widget_clip.max_y = 120.0f;
    widget_clip.corner_radius = 8.0f;
    widget_clip.parent_index = INVALID_INDEX_U32;
    widget_clip.flags = kClipFlagRevealBounds;
    std::vector<ClipRect> clips = {widget_clip};

    // 1. Surface reveal centered at (140, 80) with radius 32
    UiPrimitive surf{};
    surf.min_x = 108.0f; surf.min_y = 48.0f;
    surf.max_x = 172.0f; surf.max_y = 112.0f;
    surf.radius_top_left = surf.radius_top_right = surf.radius_bottom_right = surf.radius_bottom_left = 8.0f;
    surf.color_r = 1.0f; surf.color_g = 1.0f; surf.color_b = 1.0f; surf.color_a = 1.0f;
    surf.shadow_offset_x = 140.0f; surf.shadow_offset_y = 80.0f;
    surf.shadow_blur = 32.0f;
    surf.shadow_spread = 1.0f;
    surf.flags = static_cast<uint16_t>(PrimitiveFlags::IsPointerReveal);
    surf.clip_index = 0;

    std::vector<UiPrimitive> surf_prims = {surf};
    auto bin_surf = binner.bin_primitives(grid, surf_prims, true, clips);
    std::vector<uint8_t> fb(width * height * 4, 0);

    CpuTileRasterizer::RenderParams params{};
    params.width = width;
    params.height = height;
    params.primitives = surf_prims;
    params.tile_indices = bin_surf.indices;
    params.tile_headers = bin_surf.headers;
    params.dirty_tiles = all_tiles;
    params.clip_rects = clips;
    params.thread_count = 1;
    CpuTileRasterizer::render(params, fb.data());

    const uint8_t a_center = fb[(80 * width + 140) * 4 + 3];
    const uint8_t a_mid = fb[(80 * width + 156) * 4 + 3];
    const uint8_t a_out = fb[(80 * width + 175) * 4 + 3];
    KT_CHECK(a_center > 240);
    KT_CHECK(a_mid > 20 && a_mid < a_center);
    KT_CHECK(a_out == 0);

    // 2. Edge reveal near top edge (140, 40) with radius 32, border_width = 2.0
    UiPrimitive edge{};
    edge.min_x = 108.0f; edge.min_y = 40.0f;
    edge.max_x = 172.0f; edge.max_y = 72.0f;
    edge.radius_top_left = edge.radius_top_right = edge.radius_bottom_right = edge.radius_bottom_left = 8.0f;
    edge.color_r = 1.0f; edge.color_g = 1.0f; edge.color_b = 1.0f; edge.color_a = 1.0f;
    edge.border_width = 2.0f;
    edge.shadow_offset_x = 140.0f; edge.shadow_offset_y = 40.0f;
    edge.shadow_blur = 32.0f;
    edge.shadow_spread = 1.0f;
    edge.flags = static_cast<uint16_t>(PrimitiveFlags::IsPointerReveal | PrimitiveFlags::HasBorder);
    edge.clip_index = 0;

    std::vector<UiPrimitive> edge_prims = {edge};
    auto bin_edge = binner.bin_primitives(grid, edge_prims, true, clips);
    std::fill(fb.begin(), fb.end(), 0);
    params.primitives = edge_prims;
    params.tile_indices = bin_edge.indices;
    params.tile_headers = bin_edge.headers;
    CpuTileRasterizer::render(params, fb.data());

    // Top edge at y=41 (p.y=41.5) must be lit; interior (140, 55) must be 0;
    // clamped interior vertical edge (108, 55) MUST NOT draw a false border!
    KT_CHECK(fb[(41 * width + 140) * 4 + 3] > 200);
    KT_CHECK(fb[(55 * width + 140) * 4 + 3] == 0);
    KT_CHECK(fb[(55 * width + 108) * 4 + 3] == 0);

    // 3. Rounded clip corner exclusion: cursor near top-left corner (41, 41)
    edge.min_x = 40.0f; edge.min_y = 40.0f; edge.max_x = 73.0f; edge.max_y = 73.0f;
    edge.shadow_offset_x = 41.0f; edge.shadow_offset_y = 41.0f;
    edge_prims[0] = edge;
    bin_edge = binner.bin_primitives(grid, edge_prims, true, clips);
    std::fill(fb.begin(), fb.end(), 0);
    params.primitives = edge_prims;
    params.tile_indices = bin_edge.indices;
    params.tile_headers = bin_edge.headers;
    CpuTileRasterizer::render(params, fb.data());
    // Pixel (40, 40) lies outside corner_radius=8 squircle clip
    KT_CHECK(fb[(40 * width + 40) * 4 + 3] == 0);

    // 4. R == 0 emits zero pixels
    edge.shadow_blur = 0.0f;
    edge_prims[0] = edge;
    bin_edge = binner.bin_primitives(grid, edge_prims, true, clips);
    std::fill(fb.begin(), fb.end(), 0);
    params.primitives = edge_prims;
    params.tile_indices = bin_edge.indices;
    params.tile_headers = bin_edge.headers;
    CpuTileRasterizer::render(params, fb.data());
    for (uint8_t byte : fb) {
        KT_CHECK(byte == 0);
    }

    std::cout << "  -> IsPointerReveal (Surface, Edge, Rounded Clip, R=0) PASSED." << std::endl;
}

void test_directional_rim_and_oklab_gradient_cpu() {
    std::cout << "[Test 5] Testing Directional Fresnel Rim Highlight & OkLab Gradient..." << std::endl;

    const uint32_t width = 128;
    const uint32_t height = 128;
    TileGrid grid(width, height);
    TileBinner binner;
    std::vector<uint32_t> all_tiles(grid.get_total_tiles());
    for (uint32_t i = 0; i < grid.get_total_tiles(); ++i) all_tiles[i] = i;

    // 1. Directional Rim Highlight on [20, 20, 108, 108], top light (0, -1)
    UiPrimitive rim{};
    rim.min_x = 20.0f; rim.min_y = 20.0f;
    rim.max_x = 108.0f; rim.max_y = 108.0f;
    rim.radius_top_left = rim.radius_top_right = rim.radius_bottom_right = rim.radius_bottom_left = 10.0f;
    rim.color_r = 1.0f; rim.color_g = 1.0f; rim.color_b = 1.0f; rim.color_a = 1.0f; // bright top highlight
    rim.atlas_u0 = 0u; rim.atlas_v0 = 0u; rim.atlas_u1 = 0u; rim.atlas_v1 = 65535u; // dark bottom shadow
    rim.border_width = 1.5f;
    rim.shadow_offset_x = 0.0f;
    rim.shadow_offset_y = -1.0f;
    rim.shadow_spread = 0.4f;
    rim.flags = static_cast<uint16_t>(PrimitiveFlags::HasDirectionalRim | PrimitiveFlags::HasBorder);

    std::vector<UiPrimitive> prims = {rim};
    auto bin_res = binner.bin_primitives(grid, prims);
    std::vector<uint8_t> fb(width * height * 4, 0);
    CpuTileRasterizer::RenderParams params{};
    params.width = width; params.height = height;
    params.primitives = prims;
    params.tile_indices = bin_res.indices;
    params.tile_headers = bin_res.headers;
    params.dirty_tiles = all_tiles;
    params.thread_count = 1;
    CpuTileRasterizer::render(params, fb.data());

    // Top inner edge pixel (x=64, y=20) must be bright white-ish; bottom inner edge (x=64, y=107) must be dark shadow;
    // far interior (64, 64) and outside (10, 10) must be zero!
    const size_t top_i = (20u * width + 64u) * 4u;
    const size_t bot_i = (107u * width + 64u) * 4u;
    const size_t mid_i = (64u * width + 64u) * 4u;
    const size_t out_i = (10u * width + 10u) * 4u;
    KT_CHECK(fb[top_i + 0] > 180 && fb[top_i + 3] > 180);
    KT_CHECK(fb[bot_i + 3] > 150 && fb[bot_i + 0] < 30);
    KT_CHECK(fb[mid_i + 3] == 0);
    KT_CHECK(fb[out_i + 3] == 0);

    // 2. OkLab Gradient vs Linear RGB Gradient (Red #FF0000 -> Green #00FF00)
    UiPrimitive g_lin{};
    g_lin.min_x = 0.0f; g_lin.min_y = 0.0f; g_lin.max_x = 128.0f; g_lin.max_y = 64.0f;
    g_lin.color_r = 1.0f; g_lin.color_g = 0.0f; g_lin.color_b = 0.0f; g_lin.color_a = 1.0f;
    g_lin.atlas_u0 = pack_unorm16(0.0f); g_lin.atlas_v0 = pack_unorm16(1.0f);
    g_lin.atlas_u1 = pack_unorm16(0.0f); g_lin.atlas_v1 = pack_unorm16(1.0f);
    g_lin.shadow_offset_x = 0.0f; g_lin.shadow_offset_y = 0.0f;
    g_lin.shadow_blur = 128.0f; g_lin.shadow_spread = 0.0f;
    g_lin.flags = static_cast<uint16_t>(PrimitiveFlags::HasLinearGradient);

    UiPrimitive g_ok = g_lin;
    g_ok.flags |= static_cast<uint16_t>(PrimitiveFlags::OkLabGradient);

    auto bin_l = binner.bin_primitives(grid, std::span(&g_lin, 1));
    std::vector<uint8_t> fb_lin(width * height * 4, 0);
    params.primitives = std::span(&g_lin, 1);
    params.tile_indices = bin_l.indices; params.tile_headers = bin_l.headers;
    CpuTileRasterizer::render(params, fb_lin.data());

    auto bin_o = binner.bin_primitives(grid, std::span(&g_ok, 1));
    std::vector<uint8_t> fb_ok(width * height * 4, 0);
    params.primitives = std::span(&g_ok, 1);
    params.tile_indices = bin_o.indices; params.tile_headers = bin_o.headers;
    CpuTileRasterizer::render(params, fb_ok.data());

    const size_t c_idx = (32u * width + 64u) * 4u;
    const kernetile::math::Color c_lin{
        fb_lin[c_idx + 0] / 255.0f, fb_lin[c_idx + 1] / 255.0f, fb_lin[c_idx + 2] / 255.0f, 1.0f};
    const kernetile::math::Color c_ok{
        fb_ok[c_idx + 0] / 255.0f, fb_ok[c_idx + 1] / 255.0f, fb_ok[c_idx + 2] / 255.0f, 1.0f};
    const auto lab_lin = kernetile::math::srgb_to_oklab(c_lin);
    const auto lab_ok  = kernetile::math::srgb_to_oklab(c_ok);
    KT_CHECK(lab_ok.L > lab_lin.L + 0.10f); // OkLab avoids muddy dark olive dip in midpoint lightness

    std::cout << "  -> Directional Fresnel Rim & OkLab Gradient CPU PASSED." << std::endl;
}

void test_acrylic_grain_and_inset_shadow_cpu() {
    std::cout << "[Test 6] Testing Zero-Texture Acrylic Grain and Analytic Inset Shadow CPU..." << std::endl;
    const uint32_t width = 128;
    const uint32_t height = 64;
    TileGrid grid(width, height);
    TileBinner binner;
    std::vector<uint32_t> dirty_all(grid.get_total_tiles());
    for (uint32_t ti = 0; ti < dirty_all.size(); ++ti) dirty_all[ti] = ti;

    auto render_one = [&](const UiPrimitive& prim) {
        auto bin_res = binner.bin_primitives(grid, std::span(&prim, 1));
        std::vector<uint8_t> fb(width * height * 4, 0);
        CpuTileRasterizer::RenderParams p{};
        p.width = width; p.height = height;
        p.primitives = std::span(&prim, 1);
        p.tile_indices = bin_res.indices;
        p.tile_headers = bin_res.headers;
        p.dirty_tiles = dirty_all;
        CpuTileRasterizer::render(p, fb.data());
        return fb;
    };

    // 1. Acrylic micro-grain produces subtle per-pixel luminance variation at zero texture cost
    {
        UiPrimitive ac{};
        ac.min_x = 8.0f; ac.min_y = 8.0f; ac.max_x = 120.0f; ac.max_y = 56.0f;
        ac.radius_top_left = ac.radius_top_right = ac.radius_bottom_right = ac.radius_bottom_left = 8.0f;
        ac.color_r = 0.45f; ac.color_g = 0.45f; ac.color_b = 0.45f; ac.color_a = 0.90f;
        ac.shadow_blur = 1.0f;
        ac.shadow_spread = 0.05f;
        ac.flags = static_cast<uint16_t>(PrimitiveFlags::HasAcrylicGrain);
        auto fb1 = render_one(ac);
        auto fb2 = render_one(ac);
        KT_CHECK(fb1 == fb2); // deterministic across frames
        uint8_t min_v = 255, max_v = 0;
        for (uint32_t x = 20; x < 100; ++x) {
            const uint8_t v = fb1[(32u * width + x) * 4];
            min_v = std::min(min_v, v);
            max_v = std::max(max_v, v);
        }
        KT_CHECK(max_v > min_v + 4); // visible physical micro-grain modulation
        KT_CHECK(fb1[(4u * width + 4u) * 4 + 3] == 0);
    }

    // 2. Analytic SDF inset shadow darkens top inner edge strongly while never bleeding outside
    {
        UiPrimitive ins{};
        ins.min_x = 16.0f; ins.min_y = 12.0f; ins.max_x = 112.0f; ins.max_y = 52.0f;
        ins.radius_top_left = ins.radius_top_right = ins.radius_bottom_right = ins.radius_bottom_left = 10.0f;
        ins.color_r = 0.0f; ins.color_g = 0.0f; ins.color_b = 0.0f; ins.color_a = 0.85f;
        ins.shadow_blur = 5.0f;
        ins.shadow_spread = 0.0f;
        ins.shadow_offset_x = 0.0f;
        ins.shadow_offset_y = 3.0f;
        ins.flags = static_cast<uint16_t>(PrimitiveFlags::HasInsetShadow);
        auto fb = render_one(ins);
        const uint8_t a_top_inner = fb[(14u * width + 64u) * 4 + 3];
        const uint8_t a_center    = fb[(32u * width + 64u) * 4 + 3];
        const uint8_t a_bot_inner = fb[(50u * width + 64u) * 4 + 3];
        const uint8_t a_outside   = fb[(8u * width + 64u) * 4 + 3];
        KT_CHECK(a_outside == 0);
        KT_CHECK(a_top_inner > a_center);
        KT_CHECK(a_top_inner > a_bot_inner);
    }

    std::cout << "  -> Acrylic Grain and Inset Shadow CPU PASSED." << std::endl;
}

void test_feathered_clip_cpu() {
    std::cout << "[Test 7] Testing Scroll Edge Alpha Feathering CPU..." << std::endl;
    const uint32_t width = 64, height = 96;
    TileGrid grid(width, height);
    TileBinner binner;

    UiPrimitive rect{};
    rect.min_x = 8.0f; rect.min_y = 0.0f; rect.max_x = 56.0f; rect.max_y = 96.0f;
    rect.color_r = 1.0f; rect.color_g = 1.0f; rect.color_b = 1.0f; rect.color_a = 1.0f;
    rect.clip_index = 0u;

    ClipRect clip{};
    clip.min_x = 0.0f; clip.min_y = 12.0f; clip.max_x = 64.0f; clip.max_y = 84.0f;
    clip.corner_radius = 0.0f;
    clip.flags = kClipFlagFeatherTop | kClipFlagFeatherBottom;
    // Pack 24.0 px top/bottom feather (24 * 16 = 384)
    clip.reserved = (384u) | (384u << 16u);

    auto bin_res = binner.bin_primitives(grid, std::span(&rect, 1));
    std::vector<uint32_t> dirty_all(grid.get_total_tiles());
    for (uint32_t ti = 0; ti < dirty_all.size(); ++ti) dirty_all[ti] = ti;
    std::vector<uint8_t> fb(width * height * 4, 0);
    CpuTileRasterizer::RenderParams p{};
    p.width = width; p.height = height;
    p.primitives = std::span(&rect, 1);
    p.tile_indices = bin_res.indices;
    p.tile_headers = bin_res.headers;
    p.dirty_tiles = dirty_all;
    p.clip_rects = std::span(&clip, 1);
    CpuTileRasterizer::render(p, fb.data());

    const uint8_t a_out = fb[(8u * width + 32u) * 4 + 3];
    const uint8_t a_top_mid = fb[(24u * width + 32u) * 4 + 3];   // y=24, halfway in [12, 36]
    const uint8_t a_center = fb[(48u * width + 32u) * 4 + 3];
    const uint8_t a_bot_mid = fb[(72u * width + 32u) * 4 + 3];   // y=72, halfway in [60, 84]
    KT_CHECK(a_out == 0);
    KT_CHECK(a_top_mid > 90 && a_top_mid < 165);
    KT_CHECK(a_center == 255);
    KT_CHECK(a_bot_mid > 90 && a_bot_mid < 165);

    std::cout << "  -> Scroll Edge Alpha Feathering CPU PASSED." << std::endl;
}

void test_many_primitives_per_tile_with_rounded_clip() {
    std::cout << "[Test 8] Testing >64 Primitives Per Tile with Rounded Clip (Theme Ripple Regression)..." << std::endl;
    const uint32_t width = 64, height = 64;
    TileGrid grid(width, height);
    TileBinner binner;

    // 模拟主题波纹：圆角裁剪禁用早期遮挡剔除，单瓦片叠加 80 个图元，第 80 个图元应完整绘制不被 64 上限截断
    ClipRect circle_clip{};
    circle_clip.min_x = 0.0f; circle_clip.min_y = 0.0f;
    circle_clip.max_x = 64.0f; circle_clip.max_y = 64.0f;
    circle_clip.corner_radius = 32.0f;

    std::vector<UiPrimitive> prims;
    prims.reserve(80);
    for (int i = 0; i < 79; ++i) {
        UiPrimitive bg{};
        bg.min_x = 0.0f; bg.min_y = 0.0f; bg.max_x = 64.0f; bg.max_y = 64.0f;
        bg.color_r = 0.1f; bg.color_g = 0.1f; bg.color_b = 0.1f; bg.color_a = 1.0f;
        bg.clip_index = 0u;
        prims.push_back(bg);
    }
    UiPrimitive fg{};
    fg.min_x = 16.0f; fg.min_y = 16.0f; fg.max_x = 48.0f; fg.max_y = 48.0f;
    fg.color_r = 0.2f; fg.color_g = 0.8f; fg.color_b = 0.4f; fg.color_a = 1.0f;
    fg.clip_index = 0u;
    prims.push_back(fg);

    auto bin_res = binner.bin_primitives(grid, prims, true, std::span(&circle_clip, 1));
    std::vector<uint32_t> dirty_all(grid.get_total_tiles());
    for (uint32_t ti = 0; ti < dirty_all.size(); ++ti) dirty_all[ti] = ti;
    std::vector<uint8_t> fb(width * height * 4, 0);

    CpuTileRasterizer::RenderParams p{};
    p.width = width; p.height = height;
    p.primitives = prims;
    p.tile_indices = bin_res.indices;
    p.tile_headers = bin_res.headers;
    p.dirty_tiles = dirty_all;
    p.clip_rects = std::span(&circle_clip, 1);
    CpuTileRasterizer::render(p, fb.data());

    const size_t center = (32u * width + 32u) * 4u;
    KT_CHECK(fb[center + 0] < 65);
    KT_CHECK(fb[center + 1] > 190);
    KT_CHECK(fb[center + 2] > 90 && fb[center + 2] < 120);
    KT_CHECK(fb[center + 3] == 255);

    std::cout << "  -> >64 Primitives Per Tile with Rounded Clip PASSED." << std::endl;
}

void test_multi_backdrop_blur_stacking_and_perf() {
    std::cout << "[Test 9] Testing Multi-Backdrop Blur (Stacked Toasts) Correctness & Perf..." << std::endl;
    const uint32_t width = 1280, height = 800;
    TileGrid grid(width, height);
    TileBinner binner;

    auto build_scene = [&](int toast_count, float slide_dx, float progress_w) {
        std::vector<UiPrimitive> prims;
        // 复杂背景：底板 + 棋盘格高亮色块
        UiPrimitive bg{};
        bg.min_x = 0.0f; bg.min_y = 0.0f; bg.max_x = static_cast<float>(width); bg.max_y = static_cast<float>(height);
        bg.color_r = 0.12f; bg.color_g = 0.14f; bg.color_b = 0.18f; bg.color_a = 1.0f;
        prims.push_back(bg);

        for (int i = 0; i < 6; ++i) {
            UiPrimitive stripe{};
            stripe.min_x = 850.0f + static_cast<float>(i) * 60.0f;
            stripe.min_y = 300.0f;
            stripe.max_x = stripe.min_x + 28.0f;
            stripe.max_y = 790.0f;
            stripe.color_r = (i % 2 == 0) ? 0.90f : 0.15f;
            stripe.color_g = (i % 2 == 0) ? 0.30f : 0.75f;
            stripe.color_b = (i % 2 == 0) ? 0.25f : 0.95f;
            stripe.color_a = 1.0f;
            prims.push_back(stripe);
        }

        // 右下角堆叠 N 条 340x80 Toast (间距 10px，双层 32dp 阴影 + 44px 毛玻璃 + 底部进度条)
        for (int t = 0; t < toast_count; ++t) {
            const float x0 = 1280.0f - 16.0f - 340.0f + (t == toast_count - 1 ? slide_dx : 0.0f);
            const float y0 = 800.0f - 16.0f - 80.0f - static_cast<float>(t) * 90.0f;
            const float x1 = x0 + 340.0f;
            const float y1 = y0 + 80.0f;

            UiPrimitive sh{};
            sh.min_x = x0 + 1.5f; sh.min_y = y0 + 1.5f; sh.max_x = x1 - 1.5f; sh.max_y = y1 - 1.5f;
            sh.radius_top_left = sh.radius_top_right = sh.radius_bottom_right = sh.radius_bottom_left = 6.5f;
            sh.color_a = 0.44f;
            sh.shadow_blur = 8.96f;
            sh.shadow_offset_y = 5.76f;
            prims.push_back(sh);

            UiPrimitive bd{};
            bd.min_x = x0; bd.min_y = y0; bd.max_x = x1; bd.max_y = y1;
            bd.radius_top_left = bd.radius_top_right = bd.radius_bottom_right = bd.radius_bottom_left = 8.0f;
            bd.color_r = (36.0f / 255.0f) * 0.78f;
            bd.color_g = (38.0f / 255.0f) * 0.78f;
            bd.color_b = (44.0f / 255.0f) * 0.78f;
            bd.color_a = 0.78f;
            bd.shadow_blur = 44.0f;
            bd.flags = static_cast<uint16_t>(PrimitiveFlags::IsBackdropFilter);
            prims.push_back(bd);

            UiPrimitive bar{};
            bar.min_x = x0 + 8.0f; bar.min_y = y1 - 3.0f;
            bar.max_x = x0 + 8.0f + progress_w; bar.max_y = y1 - 1.0f;
            bar.color_r = 0.38f; bar.color_g = 0.80f; bar.color_b = 1.0f; bar.color_a = 1.0f;
            prims.push_back(bar);
        }
        return prims;
    };

    std::vector<uint32_t> dirty_all(grid.get_total_tiles());
    for (uint32_t ti = 0; ti < dirty_all.size(); ++ti) dirty_all[ti] = ti;
    std::vector<uint8_t> fb(width * height * 4, 0);

    // 1. 正确性校验：3 条堆叠 Toast 渲染完整且前景进度条清晰可见
    {
        auto prims = build_scene(3, 0.0f, 200.0f);
        auto bin_res = binner.bin_primitives(grid, prims);
        CpuTileRasterizer::RenderParams p{};
        p.width = width; p.height = height;
        p.primitives = prims;
        p.tile_indices = bin_res.indices;
        p.tile_headers = bin_res.headers;
        p.dirty_tiles = dirty_all;
        p.enable_acrylic_grain = false;
        CpuTileRasterizer::render(p, fb.data());

        // 校验最底条 Toast 底部进度条像素 (x=960, y=782) 为亮蓝色
        const size_t bar_px = (782u * width + 960u) * 4u;
        KT_CHECK(fb[bar_px + 2] > 200 && fb[bar_px + 3] == 255);
        // 校验第 3 条 Toast 内部毛玻璃区域非零且有平滑色调
        const size_t t3_px = (560u * width + 1050u) * 4u;
        KT_CHECK(fb[t3_px + 3] == 255);
        KT_CHECK(fb[t3_px + 0] > 20 && fb[t3_px + 0] < 160);
    }

    // 2. 性能基准：模拟 3 条堆叠 Toast 仅重绘右下角脏区（10 帧滑入 cache-miss + 20 帧倒计时 cache-hit）
    std::vector<uint32_t> toast_dirty;
    const uint32_t tiles_x = grid.get_num_tiles_x();
    for (uint32_t ty = 460u / 16u; ty < height / 16u; ++ty) {
        for (uint32_t tx = 860u / 16u; tx < tiles_x; ++tx) {
            toast_dirty.push_back(ty * tiles_x + tx);
        }
    }

    auto t_miss_start = std::chrono::high_resolution_clock::now();
    for (int f = 0; f < 10; ++f) {
        auto prims = build_scene(3, static_cast<float>(20 - f * 2), 200.0f - static_cast<float>(f));
        auto bin_res = binner.bin_primitives(grid, prims);
        CpuTileRasterizer::RenderParams p{};
        p.width = width; p.height = height;
        p.primitives = prims;
        p.tile_indices = bin_res.indices;
        p.tile_headers = bin_res.headers;
        p.dirty_tiles = toast_dirty;
        p.enable_acrylic_grain = false;
        CpuTileRasterizer::render(p, fb.data());
    }
    auto t_miss_end = std::chrono::high_resolution_clock::now();
    const double miss_ms = std::chrono::duration<double, std::milli>(t_miss_end - t_miss_start).count() / 10.0;

    auto t_hit_start = std::chrono::high_resolution_clock::now();
    for (int f = 0; f < 20; ++f) {
        auto prims = build_scene(3, 0.0f, 180.0f - static_cast<float>(f) * 2.0f);
        auto bin_res = binner.bin_primitives(grid, prims);
        CpuTileRasterizer::RenderParams p{};
        p.width = width; p.height = height;
        p.primitives = prims;
        p.tile_indices = bin_res.indices;
        p.tile_headers = bin_res.headers;
        p.dirty_tiles = toast_dirty;
        p.enable_acrylic_grain = false;
        CpuTileRasterizer::render(p, fb.data());
    }
    auto t_hit_end = std::chrono::high_resolution_clock::now();
    const double hit_ms = std::chrono::duration<double, std::milli>(t_hit_end - t_hit_start).count() / 20.0;

    std::cout << "  -> 3 Stacked Toasts (1280x800): slide/miss = " << miss_ms
              << " ms/frame, steady/hit = " << hit_ms << " ms/frame" << std::endl;
    std::cout << "  -> Multi-Backdrop Blur Stacking & Perf PASSED." << std::endl;
}

void test_dark_theme_mixed_ui_perf() {
    std::cout << "[Test 10] Benchmarking Dark Theme Mixed UI (1280x800 Cards + Shadows + Dense Glyphs)..." << std::endl;
    const uint32_t width = 1280, height = 800;
    TileGrid grid(width, height);
    TileBinner binner;

    // 构造 64x64 模拟字形 R8 蒙版图集（渐变抗锯齿边缘，强制命中文字 Gamma + 线性混合热路径）
    const uint32_t aw = 64, ah = 64;
    std::vector<uint8_t> atlas(aw * ah, 0);
    for (uint32_t y = 0; y < ah; ++y) {
        for (uint32_t x = 0; x < aw; ++x) {
            const uint32_t dist = std::min(std::min(x, aw - 1u - x), std::min(y, ah - 1u - y));
            atlas[y * aw + x] = static_cast<uint8_t>(std::min<uint32_t>(255u, dist * 48u + 32u));
        }
    }

    std::vector<UiPrimitive> prims;
    prims.reserve(420);
    UiPrimitive bg{};
    bg.min_x = 0.0f; bg.min_y = 0.0f; bg.max_x = static_cast<float>(width); bg.max_y = static_cast<float>(height);
    bg.color_r = 0.11f; bg.color_g = 0.12f; bg.color_b = 0.14f; bg.color_a = 1.0f;
    prims.push_back(bg);

    // 16 张带阴影圆角卡片
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            UiPrimitive card{};
            card.min_x = 24.0f + col * 310.0f;
            card.min_y = 24.0f + row * 190.0f;
            card.max_x = card.min_x + 286.0f;
            card.max_y = card.min_y + 166.0f;
            card.radius_top_left = card.radius_top_right = card.radius_bottom_right = card.radius_bottom_left = 10.0f;
            card.color_r = 0.16f; card.color_g = 0.17f; card.color_b = 0.20f; card.color_a = 1.0f;
            card.shadow_blur = 10.0f;
            card.shadow_offset_y = 4.0f;
            prims.push_back(card);

            // 每张卡片内 20 个抗锯齿浅色文字字形
            for (int g = 0; g < 20; ++g) {
                UiPrimitive glyph{};
                glyph.min_x = card.min_x + 14.0f + (g % 10) * 24.0f;
                glyph.min_y = card.min_y + 24.0f + (g / 10) * 32.0f;
                glyph.max_x = glyph.min_x + 14.0f;
                glyph.max_y = glyph.min_y + 16.0f;
                glyph.color_r = 0.94f; glyph.color_g = 0.95f; glyph.color_b = 0.97f; glyph.color_a = 1.0f;
                glyph.border_width = 14.0f; // font_px
                glyph.atlas_u0 = 0u; glyph.atlas_v0 = 0u;
                glyph.atlas_u1 = static_cast<uint16_t>((14u * 65535u) / aw);
                glyph.atlas_v1 = static_cast<uint16_t>((16u * 65535u) / ah);
                glyph.flags = static_cast<uint16_t>(PrimitiveFlags::IsGlyph) | static_cast<uint16_t>(PrimitiveFlags::StemDarkening);
                prims.push_back(glyph);
            }
        }
    }

    auto bin_res = binner.bin_primitives(grid, prims);
    std::vector<uint32_t> dirty_all(grid.get_total_tiles());
    for (uint32_t ti = 0; ti < dirty_all.size(); ++ti) dirty_all[ti] = ti;
    std::vector<uint8_t> fb(width * height * 4, 0);

    CpuTileRasterizer::RenderParams p{};
    p.width = width; p.height = height;
    p.primitives = prims;
    p.tile_indices = bin_res.indices;
    p.tile_headers = bin_res.headers;
    p.dirty_tiles = dirty_all;
    p.atlas_pixels = atlas.data();
    p.atlas_width = aw;
    p.atlas_height = ah;
    p.enable_dithering = true;
    p.enable_font_gamma = true;

    // 预热 2 帧后测 20 帧均值
    CpuTileRasterizer::render(p, fb.data());
    CpuTileRasterizer::render(p, fb.data());
    auto t0 = std::chrono::high_resolution_clock::now();
    for (int f = 0; f < 20; ++f) {
        CpuTileRasterizer::render(p, fb.data());
    }
    auto t1 = std::chrono::high_resolution_clock::now();
    const double avg_ms = std::chrono::duration<double, std::milli>(t1 - t0).count() / 20.0;

    // 校验文字像素与卡片内部像素均正确渲染
    const size_t glyph_px = (56u * width + 44u) * 4u;
    KT_CHECK(fb[glyph_px + 0] > 120 && fb[glyph_px + 3] == 255);
    std::cout << "  -> Dark Theme Mixed UI (1280x800 full-screen): " << avg_ms << " ms/frame" << std::endl;
    std::cout << "  -> Dark Theme Mixed UI Perf PASSED." << std::endl;
}

// 原生波形/面积带图元逐像素验证：1 图元覆盖面积填充 + 折线描边 + 虚线
void test_waveform_primitive_cpu() {
    std::cout << "[Test] Testing Native Waveform Primitive..." << std::endl;
    const uint32_t width = 64, height = 64;
    std::vector<uint8_t> fb(width * height * 4, 0);

    // 5 个采样点，归一化高度形成一条先升后降的曲线
    const std::vector<float> heights = {0.2f, 0.6f, 0.9f, 0.5f, 0.2f};
    const uint32_t base = 0, count = 5;
    const float x0 = 8.0f, dx = 12.0f;      // 采样点 x = 8,20,32,44,56
    const float y_base = 56.0f, y_scale = -48.0f; // 高度 0 -> y=56, 高度 1 -> y=8
    const float stroke_half = 0.75f, fill_alpha = 0.5f;
    const float dash_period = 0.0f, dash_duty = 0.5f;

    UiPrimitive prim{};
    prim.min_x = x0 - 2.0f; prim.min_y = 4.0f;
    prim.max_x = x0 + dx * (count - 1) + 2.0f; prim.max_y = y_base + 1.0f;
    prim.radius_top_left = x0; prim.radius_top_right = dx;
    prim.radius_bottom_right = y_base; prim.radius_bottom_left = y_scale;
    prim.color_r = 1.0f; prim.color_g = 0.2f; prim.color_b = 0.2f; prim.color_a = 1.0f;
    prim.border_width = stroke_half;
    prim.shadow_blur = fill_alpha;
    prim.shadow_spread = dash_period;
    prim.shadow_offset_x = dash_duty;
    prim.atlas_u0 = static_cast<uint16_t>(base & 0xFFFFu);
    prim.atlas_v0 = static_cast<uint16_t>((base >> 16u) & 0xFFFFu);
    prim.atlas_u1 = static_cast<uint16_t>(count & 0xFFFFu);
    prim.atlas_v1 = static_cast<uint16_t>((count >> 16u) & 0xFFFFu);
    prim.flags = kWaveformFlagBits;

    std::vector<UiPrimitive> primitives = {prim};
    TileGrid grid(width, height);
    TileBinner binner;
    BinningResult bin_res = binner.bin_primitives(grid, primitives);
    std::vector<uint32_t> dirty_tiles;
    for (uint32_t i = 0; i < grid.get_total_tiles(); ++i) {
        if (bin_res.headers[i].primitive_count > 0) dirty_tiles.push_back(i);
    }
    KT_CHECK(!dirty_tiles.empty());

    CpuTileRasterizer::RenderParams params{};
    params.width = width; params.height = height;
    params.primitives = primitives;
    params.tile_indices = bin_res.indices;
    params.tile_headers = bin_res.headers;
    params.dirty_tiles = dirty_tiles;
    params.waveform_data = heights;
    params.thread_count = 1;
    CpuTileRasterizer::render(params, fb.data());

    // 顶点 x=32 (i=2, h=0.9) -> y_top = 56 - 0.9*48 = 12.8
    // 曲线正下方 (32, 40) 应为半透明面积填充：fill_alpha=0.5 -> 预乘 R≈128, A≈128
    const size_t fill_idx = (40u * width + 32u) * 4u;
    std::cout << "  Fill pixel RGBA: (" << int(fb[fill_idx]) << "," << int(fb[fill_idx + 1])
              << "," << int(fb[fill_idx + 2]) << "," << int(fb[fill_idx + 3]) << ")" << std::endl;
    KT_CHECK(fb[fill_idx + 0] > 110 && fb[fill_idx + 0] < 150 &&
             fb[fill_idx + 3] > 110 && fb[fill_idx + 3] < 150);

    // 曲线正上方 (32, 6) 应完全透明（高于 y_top=12.8）
    const size_t above_idx = (6u * width + 32u) * 4u;
    KT_CHECK(fb[above_idx + 3] == 0);

    // 描边点 (32, 13) 应接近实心红 (stroke_cov≈1 覆盖 fill)
    const size_t stroke_idx = (13u * width + 32u) * 4u;
    std::cout << "  Stroke pixel RGBA: (" << int(fb[stroke_idx]) << "," << int(fb[stroke_idx + 1])
              << "," << int(fb[stroke_idx + 2]) << "," << int(fb[stroke_idx + 3]) << ")" << std::endl;
    KT_CHECK(fb[stroke_idx + 0] > 230 && fb[stroke_idx + 3] > 230);

    // 陡坡描边连续性：斜率为 -9.6 的线段，像素与同 x 曲线点纵向差 5.3px，
    // 但到折线段的法向距离仅 0.55px，应被描边点亮（修复前按纵向距离会断成离散点）
    {
        std::vector<uint8_t> fb2(width * height * 4, 0);
        const std::vector<float> steep = {0.1f, 0.9f};
        UiPrimitive p2 = prim;
        p2.min_x = 6.0f; p2.min_y = 8.0f;
        p2.max_x = 14.0f; p2.max_y = 56.0f;
        p2.radius_top_right = 4.0f; // 采样点 x = 8, 12，形成斜率 -9.6 的陡坡
        p2.atlas_u0 = 0u; p2.atlas_v0 = 0u;
        p2.atlas_u1 = 2u; p2.atlas_v1 = 0u;
        p2.shadow_blur = 0.0f; // 仅验证描边，关闭面积填充
        std::vector<UiPrimitive> prims2 = {p2};
        BinningResult bin2 = binner.bin_primitives(grid, prims2);
        std::vector<uint32_t> dirty2;
        for (uint32_t i = 0; i < grid.get_total_tiles(); ++i) {
            if (bin2.headers[i].primitive_count > 0) dirty2.push_back(i);
        }
        CpuTileRasterizer::RenderParams params2{};
        params2.width = width; params2.height = height;
        params2.primitives = prims2;
        params2.tile_indices = bin2.indices;
        params2.tile_headers = bin2.headers;
        params2.dirty_tiles = dirty2;
        params2.waveform_data = steep;
        params2.thread_count = 1;
        CpuTileRasterizer::render(params2, fb2.data());

        // 像素中心 (10.5, 32.5)：到线段的法向距离 ≈ 0.55px -> stroke_cov ≈ 0.70
        const size_t steep_idx = (32u * width + 10u) * 4u;
        std::cout << "  Steep stroke pixel RGBA: (" << int(fb2[steep_idx]) << "," << int(fb2[steep_idx + 1])
                  << "," << int(fb2[steep_idx + 2]) << "," << int(fb2[steep_idx + 3]) << ")" << std::endl;
        KT_CHECK(fb2[steep_idx + 3] > 150);
        // 线段正上方/正下方足够远的像素应为透明
        KT_CHECK(fb2[(4u * width + 10u) * 4u + 3] == 0);
        KT_CHECK(fb2[(60u * width + 10u) * 4u + 3] == 0);
    }

    // 图元数断言：1 序列 = 1 图元
    KT_CHECK(primitives.size() == 1);
    std::cout << "  -> Native Waveform Primitive PASSED." << std::endl;
}

int main() {
    configure_test_environment();
    std::cout << "=== Phase 9 CPU Rasterizer Unit Tests ===" << std::endl;

    test_adaptive_concurrency_dispatcher();
    test_cpu_tile_rasterization();
    test_ign_dithering_and_linear_gradient();
    test_pointer_reveal_cpu();
    test_directional_rim_and_oklab_gradient_cpu();
    test_acrylic_grain_and_inset_shadow_cpu();
    test_feathered_clip_cpu();
    test_many_primitives_per_tile_with_rounded_clip();
    test_multi_backdrop_blur_stacking_and_perf();
    test_dark_theme_mixed_ui_perf();
    test_waveform_primitive_cpu();

    std::cout << "=== All CPU Rasterizer Tests PASSED (100%) ===" << std::endl;
    return 0;
}
