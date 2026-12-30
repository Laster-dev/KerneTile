#include "kernetile/atlas/dynamic_atlas.hpp"
#include "test_common.hpp"
#include "../src/compute/scroll_rows.hpp"
#include "kernetile/kernetile.hpp"
#include "kernetile/text/font_engine.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <cassert>
#define KTUI_CHECK(expr) do { if (!(expr)) { std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << ": " #expr << "\n"; std::exit(1); } } while (0)

#include <string_view>
#include <thread>
#include <vector>
#if defined(_WIN32) && defined(KERNETILE_D3D11)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#define KT_CHECK(cond)                                                                         \
    do {                                                                                       \
        if (!(cond)) {                                                                         \
            std::cerr << "FAIL at " << __FILE__ << ":" << __LINE__ << ": " #cond << std::endl; \
            std::exit(1);                                                                      \
        }                                                                                      \
    } while (false)

using namespace kernetile;
using namespace kernetile::math;

void test_scroll_rows() {
    // Compare the D3D11 copy regions against an ordinary move, including the untouched
    // margins and exposed rows. Use different values in every pixel and every new strip.
    constexpr uint32_t w = 23, h = 19;
    using Pixels = std::array<uint32_t, w * h>;
    for (auto rows : {compute::ScrollRows{0, 0, w, h}, compute::ScrollRows{3, 2, w - 5, h - 1}}) {
        Pixels physical{}, reference{}, scratch{};
        for (uint32_t i = 0; i < w * h; ++i) physical[i] = reference[i] = i + 1;
        uint32_t color = w * h;
        for (int dy : {-4, -4, -4, -3, -5, 1, 5, 5, 4, 5, -1, 1}) {
            const uint32_t shift = static_cast<uint32_t>(std::abs(dy));
            const uint32_t strip = dy > 0 ? rows.top : rows.bottom - shift;
            const Pixels before = reference;
            for (uint32_t y = rows.top; y < rows.bottom; ++y) {
                const int src = static_cast<int>(y) - dy;
                if (src < static_cast<int>(rows.top) || src >= static_cast<int>(rows.bottom)) continue;
                for (uint32_t x = rows.left; x < rows.right; ++x)
                    reference[y * w + x] = before[static_cast<uint32_t>(src) * w + x];
            }
            rows.advance(shift, dy > 0,
                [&](uint32_t y, uint32_t row, uint32_t n) {
                    KT_CHECK(y >= strip && y + n <= strip + shift && row >= rows.top && row + n <= rows.bottom);
                    std::copy_n(physical.begin() + row * w, n * w, scratch.begin() + y * w);
                },
                [&](uint32_t y, uint32_t row, uint32_t n) {
                    KT_CHECK(y >= strip && y + n <= strip + shift && row >= rows.top && row + n <= rows.bottom);
                    for (uint32_t j = 0; j < n; ++j)
                        for (uint32_t x = rows.left; x < rows.right; ++x)
                            physical[(row + j) * w + x] = scratch[(y + j) * w + x];
                });
            // Partially repaint the exposed band, leaving the rest on its previous pixels.
            for (uint32_t y = strip; y < strip + shift; ++y) {
                const uint32_t row = rows.top + (y - rows.top + rows.offset) % (rows.bottom - rows.top);
                physical[row * w + rows.left] = reference[y * w + rows.left] = ++color;
            }
            Pixels result{};
            rows.copy_linear(w, h, [&](uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1, uint32_t dest) {
                KT_CHECK(x0 < x1 && x1 <= w && y0 < y1 && y1 <= h && dest + (y1 - y0) <= h);
                for (uint32_t y = y0; y < y1; ++y)
                    std::copy_n(physical.begin() + y * w + x0, x1 - x0, result.begin() + (dest + y - y0) * w + x0);
            });
            KT_CHECK(result == reference);
        }
    }
}

void test_cpu_worker_lifecycle() {
    using cpu::CpuTileRasterizer;
    std::cout << "[CPU] Single-threaded frames, region rendering and pool restart..." << std::endl;
    CpuTileRasterizer::release_worker_threads();
    RendererConfig config{};
    config.width = config.height = 256; // 256 tiles, above the parallel dispatch threshold
    config.force_cpu_fallback = true;
    config.cpu_thread_count = 1;
    auto renderer = KerneTileRenderer::create(config);
    renderer->begin_frame();
    renderer->draw_rect(Rect{0, 0, 256, 256}, Color(0.4f, 0.6f, 0.8f, 1.0f));
    renderer->end_frame();
    std::vector<uint8_t> reference(256 * 256 * 4);
    renderer->render_to_bgra8(reference.data());
    KT_CHECK(reference[3] == 255);
    KT_CHECK(CpuTileRasterizer::release_worker_threads() == 0);

    auto check_region = [&](uint32_t threads) {
        renderer->set_cpu_thread_count(threads);
        std::vector<uint8_t> pixels(reference.size());
        renderer->render_region_to_bgra8(pixels.data(), 0, 0, config.width, config.height);
        KT_CHECK(pixels == reference);
    };
    check_region(1);
    KT_CHECK(CpuTileRasterizer::release_worker_threads() == 0);
#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
    check_region(2);
    KT_CHECK(CpuTileRasterizer::release_worker_threads() == 1);
    KT_CHECK(CpuTileRasterizer::release_worker_threads() == 0);
    check_region(2);
    check_region(4);
    const auto workers = CpuTileRasterizer::release_worker_threads();
    KT_CHECK(workers >= 1 && workers <= 3);
    std::thread releaser([] {
        for (int i = 0; i < 16; ++i) {
            CpuTileRasterizer::release_worker_threads();
            std::this_thread::yield();
        }
    });
    for (int i = 0; i < 16; ++i) check_region(i % 2 == 0 ? 2u : 4u);
    releaser.join();
    CpuTileRasterizer::release_worker_threads();
    check_region(0);
    KT_CHECK(CpuTileRasterizer::release_worker_threads() > 0);
#endif
}

void test_renderer_api_lifecycle() {
    std::cout << "[Test 1] Testing KerneTileRenderer Lifecycle & Draw APIs..." << std::endl;

    RendererConfig config{};
    config.width = 800;
    config.height = 600;
    config.force_cpu_fallback = true; // 确保在 CI 和无显卡环境下均可 100% 运行

    auto renderer = KerneTileRenderer::create(config);
    KTUI_CHECK(renderer != nullptr);

    // 1. 开始第一帧
    renderer->begin_frame();

    // 绘制背景矩形
    renderer->draw_rect(Rect{0.0f, 0.0f, 800.0f, 600.0f}, Color(0.1f, 0.15f, 0.2f, 1.0f));

    // 绘制带软阴影的圆角卡片
    renderer->draw_shadowed_box(
        Rect{100.0f, 100.0f, 400.0f, 300.0f},
        Color(0.2f, 0.6f, 0.9f, 1.0f),
        16.0f, // 圆角
        8.0f,  // 阴影模糊
        2.0f,  // 阴影外扩
        Vec2{0.0f, 4.0f} // 阴影偏移
    );

    // 绘制文本
    renderer->draw_text("KerneTile 2D Engine", 120.0f, 140.0f, 24.0f, Color::white());

    // 结束第一帧
    renderer->end_frame();

    const auto& stats1 = renderer->get_last_frame_stats();
    std::cout << "  Frame 1: Total Prims=" << stats1.total_primitives 
              << ", Dirty Tiles=" << stats1.dirty_tiles 
              << ", Binning Time=" << stats1.cpu_binning_time_us << " us" << std::endl;

    KTUI_CHECK(stats1.total_primitives >= 3);
    KTUI_CHECK(stats1.dirty_tiles > 0);

    // 2. 离屏渲染输出至内存
    std::vector<uint8_t> buffer(800 * 600 * 4, 0);
    renderer->render_to_rgba8(buffer.data());

    // 校验中心区域像素非空
    size_t center_idx = (200 * 800 + 250) * 4;
    KTUI_CHECK(buffer[center_idx + 3] == 255); // Alpha 完全不透明

    // 3. 测试窗口动态尺寸调整 (Resize)
    renderer->resize(1920, 1080);
    renderer->begin_frame();
    renderer->draw_rect(Rect{0.0f, 0.0f, 1920.0f, 1080.0f}, Color::black());
    renderer->end_frame();

    const auto& stats2 = renderer->get_last_frame_stats();
    KTUI_CHECK(stats2.total_tiles == (1920 / 16) * (1080 / 16 + 1)); // 120 * 68 = 8,160

    std::cout << "  -> KerneTileRenderer Lifecycle PASSED." << std::endl;
}

void test_m1_2_opt_in_features() {
    std::cout << "[Test 2] Testing M1.2 Opt-In Defaults, Toggle Invalidation, R2 Snapping, R1/R3/R5 APIs..." << std::endl;

    RendererConfig default_cfg{};
    KT_CHECK(default_cfg.enable_dithering == true);
    KT_CHECK(default_cfg.enable_pixel_snapping == true);
    default_cfg.width = 256;
    default_cfg.height = 256;
    default_cfg.force_cpu_fallback = true;

    auto renderer = KerneTileRenderer::create(default_cfg);
    KT_CHECK(renderer != nullptr);
    KT_CHECK(renderer->is_dithering_enabled() == true);
    KT_CHECK(renderer->is_pixel_snapping_enabled() == true);

    // Static frame then settle to 0 dirty tiles
    auto draw_static = [&]() {
        renderer->begin_frame();
        renderer->draw_rect(Rect{0.0f, 0.0f, 256.0f, 256.0f}, Color(0.1f, 0.1f, 0.12f, 1.0f));
        renderer->end_frame();
    };
    draw_static();
    draw_static();
    KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == 0);

    // Toggling dithering must invalidate dirty tracker
    renderer->set_dithering_enabled(false);
    KT_CHECK(renderer->is_dithering_enabled() == false);
    draw_static();
    KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == renderer->get_last_frame_stats().total_tiles);
    renderer->set_dithering_enabled(true);
    KT_CHECK(renderer->is_dithering_enabled() == true);

    // Toggling pixel snapping must invalidate dirty tracker
    draw_static();
    draw_static();
    KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == 0);
    renderer->set_pixel_snapping_enabled(false);
    KT_CHECK(renderer->is_pixel_snapping_enabled() == false);
    renderer->set_pixel_snapping_enabled(true);
    KT_CHECK(renderer->is_pixel_snapping_enabled() == true);

    std::vector<uint8_t> fb(256 * 256 * 4, 0);
    renderer->begin_frame();
    // Hairline divider 1.25px tall at y = [50.4, 51.65] -> snaps to [51.0, 52.0] (pixel row y=51)
    renderer->draw_rect(Rect{10.0f, 50.4f, 110.0f, 51.65f}, Color::white(), 0.0f, 0.0f);
    // Bordered box with border_width = 1.25 -> snaps to 1px crisp border on integer bounds
    renderer->draw_rect(Rect{20.3f, 80.3f, 80.3f, 120.3f}, Color::white(), 0.0f, 1.25f);
    // Gradient + PointerReveal + tabular_nums draw_text_scaled
    renderer->draw_linear_gradient(Rect{120.0f, 10.0f, 240.0f, 60.0f},
                                   Color(0.0f, 0.2f, 0.4f, 1.0f),
                                   Color(0.2f, 0.6f, 0.8f, 1.0f),
                                   Vec2{120.0f, 10.0f}, Vec2{240.0f, 10.0f});
    renderer->draw_pointer_reveal(Rect{120.0f, 80.0f, 240.0f, 140.0f},
                                  Vec2{180.0f, 82.0f}, 32.0f,
                                  Color(1.0f, 1.0f, 1.0f, 0.5f), 6.0f, 1.0f, 1.0f);
    renderer->draw_text_scaled("11111", 20.0f, 160.0f, 16.0f, Color::white(), 1.25f, 400, false, "", true);
    renderer->end_frame();
    KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == renderer->get_last_frame_stats().total_tiles);
    renderer->render_to_rgba8(fb.data());

    // Verify snapped hairline at x=50: y=51 is full 255, y=50 and y=52 are 0 (zero fractional alpha bleed)
    KT_CHECK(fb[(51 * 256 + 50) * 4 + 3] == 255);
    KT_CHECK(fb[(50 * 256 + 50) * 4 + 3] == 0);
    KT_CHECK(fb[(52 * 256 + 50) * 4 + 3] == 0);

    // Verify snapped 1px bordered box top edge at x=50, y=80 is crisp 255 with adjacent rows 0
    KT_CHECK(fb[(80 * 256 + 50) * 4 + 3] == 255);
    KT_CHECK(fb[(79 * 256 + 50) * 4 + 3] == 0);
    KT_CHECK(fb[(81 * 256 + 50) * 4 + 3] == 0);

    // Verify gradient and pointer reveal produced non-zero pixels
    KT_CHECK(fb[(30 * 256 + 180) * 4 + 3] == 255);
    KT_CHECK(fb[(80 * 256 + 180) * 4 + 3] > 100);

    std::cout << "  -> M1.2 Opt-In APIs & R2 Snapping PASSED." << std::endl;
}

void test_pointer_reveal_4k_dirty_tile_isolation() {
    std::cout << "[Test 3] Testing R3 4K Full-Renderer Dirty-Tile Isolation (Enter -> Move -> Exit -> Settle)..." << std::endl;

    RendererConfig cfg{};
    cfg.width = 3840;
    cfg.height = 2160;
    cfg.force_cpu_fallback = true;

    auto renderer = KerneTileRenderer::create(cfg);
    KT_CHECK(renderer != nullptr);

    std::vector<uint8_t> fb(static_cast<size_t>(cfg.width) * cfg.height * 4, 0);
    const Rect card{160.0f, 160.0f, 640.0f, 240.0f}; // 480x80 card
    const Color card_color(0.2f, 0.25f, 0.3f, 1.0f);
    const Color reveal_color(1.0f, 1.0f, 1.0f, 0.5f);

    // Frame 0: Card only
    renderer->begin_frame();
    renderer->draw_rect(card, card_color, 8.0f, 0.0f);
    renderer->end_frame();
    renderer->render_to_rgba8(fb.data());

    // Frame 1: Pointer enter at (240, 200), R = 48 -> X=[192,288] (tx 12..17), Y=[160,240] (ty 10..14) -> 30 tiles
    renderer->begin_frame();
    renderer->draw_rect(card, card_color, 8.0f, 0.0f);
    renderer->draw_pointer_reveal(card, Vec2{240.0f, 200.0f}, 48.0f, reveal_color, 8.0f, 0.0f, 1.0f);
    renderer->end_frame();
    renderer->render_to_rgba8(fb.data());

    const auto& stats1 = renderer->get_last_frame_stats();
    KT_CHECK(stats1.total_tiles == 32400u);
    KT_CHECK(stats1.dirty_tiles == 30u);
    for (const auto& dt : renderer->get_last_dirty_tiles()) {
        KT_CHECK(dt.tx >= 12u && dt.tx <= 17u);
        KT_CHECK(dt.ty >= 10u && dt.ty <= 14u);
    }

    const size_t distant_idx = (static_cast<size_t>(200) * cfg.width + 600u) * 4;
    const std::array<uint8_t, 4> distant_before = {
        fb[distant_idx + 0], fb[distant_idx + 1], fb[distant_idx + 2], fb[distant_idx + 3]
    };

    // Frame 2: Pointer move to (280, 200), R = 48 -> union tx [12..20], ty [10..14] -> <= 45 tiles
    renderer->begin_frame();
    renderer->draw_rect(card, card_color, 8.0f, 0.0f);
    renderer->draw_pointer_reveal(card, Vec2{280.0f, 200.0f}, 48.0f, reveal_color, 8.0f, 0.0f, 1.0f);
    renderer->end_frame();
    renderer->render_to_rgba8(fb.data());

    const FrameStats stats2 = renderer->get_last_frame_stats();
    KT_CHECK(stats2.dirty_tiles > 0u && stats2.dirty_tiles <= 45u);
    KT_CHECK(stats2.culling_ratio >= 99.8);
    for (const auto& dt : renderer->get_last_dirty_tiles()) {
        KT_CHECK(dt.tx >= 12u && dt.tx <= 20u);
        KT_CHECK(dt.ty >= 10u && dt.ty <= 14u);
    }
    uint32_t bx = 0, by = 0, bw = 0, bh = 0;
    KT_CHECK(renderer->get_last_dirty_bounds(bx, by, bw, bh));
    KT_CHECK(bx == 192u && by == 160u && bw == 144u && bh == 80u);

    // Distant card pixel (600, 200) must be untouched
    KT_CHECK(fb[distant_idx + 0] == distant_before[0]);
    KT_CHECK(fb[distant_idx + 1] == distant_before[1]);
    KT_CHECK(fb[distant_idx + 2] == distant_before[2]);
    KT_CHECK(fb[distant_idx + 3] == distant_before[3]);

    // Frame 3: Cursor exit (card only) -> tx [14..20], ty [10..14] -> <= 35 tiles
    renderer->begin_frame();
    renderer->draw_rect(card, card_color, 8.0f, 0.0f);
    renderer->end_frame();
    renderer->render_to_rgba8(fb.data());

    const auto& stats3 = renderer->get_last_frame_stats();
    KT_CHECK(stats3.dirty_tiles > 0u && stats3.dirty_tiles <= 35u);
    for (const auto& dt : renderer->get_last_dirty_tiles()) {
        KT_CHECK(dt.tx >= 14u && dt.tx <= 20u);
        KT_CHECK(dt.ty >= 10u && dt.ty <= 14u);
    }

    // Frame 4: Static settle -> 0 dirty tiles
    renderer->begin_frame();
    renderer->draw_rect(card, card_color, 8.0f, 0.0f);
    renderer->end_frame();
    KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == 0u);

    std::cout << "  -> R3 4K Dirty-Tile Isolation PASSED (move dirty_tiles=" << stats2.dirty_tiles
              << ", culling=" << stats2.culling_ratio << "%)." << std::endl;
}

void test_default_disabled_preservation_and_r2_r5() {
    std::cout << "[Test 4] Testing Default-Disabled Preservation (R1, R2, R3, R5) + 1.5x DPI & Skip Rules..." << std::endl;

    // 1. R1 default true + manual disable -> true -> false bit-exact restoration
    {
        const uint32_t w = 256, h = 64;
        RendererConfig cfg{};
        cfg.width = w;
        cfg.height = h;
        cfg.force_cpu_fallback = true;
        auto renderer = KerneTileRenderer::create(cfg);
        KT_CHECK(renderer != nullptr);
        KT_CHECK(renderer->is_dithering_enabled() == true);
        renderer->set_dithering_enabled(false);
        KT_CHECK(renderer->is_dithering_enabled() == false);

        std::array<uint32_t, 16> mica_grid{};
        for (uint32_t gy = 0; gy < 4; ++gy) {
            for (uint32_t gx = 0; gx < 4; ++gx) {
                const uint32_t c = 10u + gx * 3u;
                mica_grid[gy * 4 + gx] = c | (c << 8) | (c << 16) | (255u << 24);
            }
        }
        renderer->set_mica_backdrop(true, mica_grid);

        auto render_r1_scene = [&](std::vector<uint8_t>& out) {
            out.assign(static_cast<size_t>(w) * h * 4, 0);
            renderer->begin_frame();
            renderer->draw_linear_gradient(
                Rect{0.0f, 0.0f, 256.0f, 32.0f},
                Color(0.0f, 0.0f, 0.0f, 1.0f),
                Color(16.0f / 255.0f, 16.0f / 255.0f, 16.0f / 255.0f, 1.0f),
                Vec2{0.0f, 0.0f}, Vec2{256.0f, 0.0f});
            renderer->draw_rect(Rect{0.0f, 32.0f, 128.0f, 64.0f}, Color(0.150f, 0.0f, 1.0f, 1.0f));
            renderer->end_frame();
            renderer->render_to_rgba8(out.data());
        };

        std::vector<uint8_t> fb_default, fb_on, fb_restored;
        render_r1_scene(fb_default);

        // Verify flat quantization on gradient row y=16 and solid fractional R==38 at (64, 48)
        uint32_t best_run = 1, cur_run = 1;
        for (uint32_t x = 1; x < w; ++x) {
            if (fb_default[(16u * w + x) * 4] == fb_default[(16u * w + x - 1u) * 4]) {
                best_run = std::max(best_run, ++cur_run);
            } else {
                cur_run = 1;
            }
        }
        KT_CHECK(best_run >= 12u);
        KT_CHECK(fb_default[(48u * w + 64u) * 4 + 0] == 38u);

        renderer->set_dithering_enabled(true);
        render_r1_scene(fb_on);
        KT_CHECK(fb_on != fb_default);

        renderer->set_dithering_enabled(false);
        render_r1_scene(fb_restored);
        KT_CHECK(fb_restored == fb_default);
    }

    // 2. R2 default true + manual disable fractional bleed + true -> false restoration + 1.5x DPI + skip rules
    {
        const uint32_t w = 256, h = 256;
        RendererConfig cfg{};
        cfg.width = w;
        cfg.height = h;
        cfg.force_cpu_fallback = true;
        auto renderer = KerneTileRenderer::create(cfg);
        KT_CHECK(renderer != nullptr);
        KT_CHECK(renderer->is_pixel_snapping_enabled() == true);
        renderer->set_pixel_snapping_enabled(false);
        KT_CHECK(renderer->is_pixel_snapping_enabled() == false);

        auto render_r2_bleed_scene = [&](std::vector<uint8_t>& out) {
            out.assign(static_cast<size_t>(w) * h * 4, 0);
            renderer->begin_frame();
            renderer->draw_rect(Rect{10.0f, 50.4f, 110.0f, 51.65f}, Color::white(), 0.0f, 0.0f);
            renderer->draw_rect(Rect{20.3f, 80.3f, 80.3f, 120.3f}, Color::white(), 0.0f, 1.25f);
            renderer->end_frame();
            renderer->render_to_rgba8(out.data());
        };

        std::vector<uint8_t> fb_default, fb_snapped, fb_restored;
        render_r2_bleed_scene(fb_default);

        const uint8_t bleed_line_a = fb_default[(50u * w + 50u) * 4 + 3];
        const uint8_t bleed_box_a = fb_default[(81u * w + 50u) * 4 + 3];
        KT_CHECK(bleed_line_a > 0u && bleed_line_a < 255u);
        KT_CHECK(bleed_box_a > 0u && bleed_box_a < 255u);

        renderer->set_pixel_snapping_enabled(true);
        render_r2_bleed_scene(fb_snapped);
        KT_CHECK(fb_snapped[(51u * w + 50u) * 4 + 3] == 255u);
        KT_CHECK(fb_snapped[(50u * w + 50u) * 4 + 3] == 0u);

        renderer->set_pixel_snapping_enabled(false);
        render_r2_bleed_scene(fb_restored);
        KT_CHECK(fb_restored == fb_default);

        // 1.5x DPI snapping: 1.5px hairline, 1.5px border, and 1.5px rounded border
        renderer->set_pixel_snapping_enabled(true);
        std::vector<uint8_t> fb_150(static_cast<size_t>(w) * h * 4, 0);
        renderer->begin_frame();
        renderer->draw_rect(Rect{10.0f, 50.2f, 110.0f, 51.7f}, Color::white(), 0.0f, 0.0f);
        renderer->draw_rect(Rect{20.2f, 80.2f, 80.2f, 120.2f}, Color::white(), 0.0f, 1.5f);
        renderer->draw_rect(Rect{100.2f, 80.2f, 160.2f, 120.2f}, Color::white(), 6.0f, 1.5f);
        renderer->end_frame();
        renderer->render_to_rgba8(fb_150.data());

        // 1.5px hairline snaps to 2px [50, 52]
        KT_CHECK(fb_150[(50u * w + 50u) * 4 + 3] == 255u);
        KT_CHECK(fb_150[(51u * w + 50u) * 4 + 3] == 255u);
        KT_CHECK(fb_150[(49u * w + 50u) * 4 + 3] == 0u);
        KT_CHECK(fb_150[(52u * w + 50u) * 4 + 3] == 0u);
        // 1.5px box border snaps to 2px [80, 82]
        KT_CHECK(fb_150[(80u * w + 50u) * 4 + 3] == 255u);
        KT_CHECK(fb_150[(81u * w + 50u) * 4 + 3] == 255u);
        KT_CHECK(fb_150[(79u * w + 50u) * 4 + 3] == 0u);
        KT_CHECK(fb_150[(82u * w + 50u) * 4 + 3] == 0u);
        // Rounded 1.5px border preserves rounded corner at (100, 80) while straight edge is 2px crisp
        KT_CHECK(fb_150[(80u * w + 100u) * 4 + 3] == 0u);
        KT_CHECK(fb_150[(80u * w + 130u) * 4 + 3] == 255u);
        KT_CHECK(fb_150[(81u * w + 130u) * 4 + 3] == 255u);
        KT_CHECK(fb_150[(79u * w + 130u) * 4 + 3] == 0u);
        KT_CHECK(fb_150[(82u * w + 130u) * 4 + 3] == 0u);

        // Skip rules: IsGlyph, IsIcon, IsPointerReveal, Gaussian shadow, circular dot remain identical
        std::vector<uint8_t> rgba_icon(16u * 16u * 4u, 255u);
        auto render_skip_scene = [&](bool snap, std::vector<uint8_t>& out) {
            RendererConfig scfg{};
            scfg.width = w;
            scfg.height = h;
            scfg.force_cpu_fallback = true;
            scfg.enable_pixel_snapping = snap;
            auto sr = KerneTileRenderer::create(scfg);
            KT_CHECK(sr != nullptr);
            out.assign(static_cast<size_t>(w) * h * 4, 0);
            sr->begin_frame();
            sr->draw_text_scaled("123", 10.3f, 20.3f, 16.0f, Color::white(), 1.0f);
            sr->draw_image(9001u, Rect{10.3f, 50.3f, 26.3f, 66.3f}, 16u, 16u, rgba_icon.data(), 0.0f, Color::white());
            sr->draw_pointer_reveal(Rect{40.3f, 50.3f, 120.3f, 90.3f}, Vec2{80.3f, 70.3f}, 24.0f,
                                    Color(1.0f, 1.0f, 1.0f, 0.5f), 4.0f, 0.0f, 1.0f);
            sr->draw_shadowed_box(Rect{140.3f, 20.3f, 200.3f, 80.3f}, Color(0.2f, 0.3f, 0.4f, 1.0f),
                                  8.0f, 12.0f, 0.0f, Vec2{0.0f, 2.0f});
            sr->draw_rect(Rect{40.3f, 140.3f, 60.3f, 160.3f}, Color::white(), 10.0f, 0.0f);
            sr->end_frame();
            sr->render_to_rgba8(out.data());
        };
        std::vector<uint8_t> fb_skip_off, fb_skip_on;
        render_skip_scene(false, fb_skip_off);
        render_skip_scene(true, fb_skip_on);
        KT_CHECK(fb_skip_off == fb_skip_on);
    }

    // 3. R3 default no-reveal + R=0 / alpha=0 no-op
    {
        const uint32_t w = 256, h = 256;
        RendererConfig cfg{};
        cfg.width = w;
        cfg.height = h;
        cfg.force_cpu_fallback = true;
        auto renderer = KerneTileRenderer::create(cfg);
        KT_CHECK(renderer != nullptr);

        const Rect card{40.0f, 40.0f, 200.0f, 120.0f};
        std::vector<uint8_t> fb_base(static_cast<size_t>(w) * h * 4, 0);
        renderer->begin_frame();
        renderer->draw_rect(card, Color(0.2f, 0.2f, 0.25f, 1.0f), 8.0f, 0.0f);
        renderer->end_frame();
        renderer->render_to_rgba8(fb_base.data());

        // Settle
        renderer->begin_frame();
        renderer->draw_rect(card, Color(0.2f, 0.2f, 0.25f, 1.0f), 8.0f, 0.0f);
        renderer->end_frame();
        KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == 0u);

        // R = 0 no-op
        renderer->begin_frame();
        renderer->draw_rect(card, Color(0.2f, 0.2f, 0.25f, 1.0f), 8.0f, 0.0f);
        renderer->draw_pointer_reveal(card, Vec2{120.0f, 80.0f}, 0.0f, Color(1.0f, 1.0f, 1.0f, 0.5f), 8.0f, 0.0f, 1.0f);
        renderer->end_frame();
        KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == 0u);

        // alpha = 0 no-op
        renderer->begin_frame();
        renderer->draw_rect(card, Color(0.2f, 0.2f, 0.25f, 1.0f), 8.0f, 0.0f);
        renderer->draw_pointer_reveal(card, Vec2{120.0f, 80.0f}, 48.0f, Color(1.0f, 1.0f, 1.0f, 0.0f), 8.0f, 0.0f, 1.0f);
        renderer->end_frame();
        KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == 0u);
    }

    // 4. R5 draw_text_scaled default tabular_nums = false vs omitted vs true
#ifdef _WIN32
    {
        auto& text_engine = kernetile::text::shared_text_engine();
        static constexpr std::string_view kCandidates[] = {
            "Candara",
            "Times New Roman",
            "Constantia",
            "Corbel",
            "Bahnschrift",
            "Segoe UI Variable Text"
        };
        std::string_view prop_font{};
        for (const auto fam : kCandidates) {
            const auto p1 = text_engine.shape_text("11111", 20.0f, fam, 400, false, false);
            const auto p8 = text_engine.shape_text("88888", 20.0f, fam, 400, false, false);
            const auto t1 = text_engine.shape_text("11111", 20.0f, fam, 400, false, true);
            const auto t8 = text_engine.shape_text("88888", 20.0f, fam, 400, false, true);
            if (p1.glyphs.size() == 5 && p8.glyphs.size() == 5 &&
                p1.total_width + 0.5f < p8.total_width &&
                std::fabs(t1.total_width - t8.total_width) <= 1e-3f) {
                prop_font = fam;
                break;
            }
        }
        KT_CHECK(!prop_font.empty());

        const uint32_t w = 256, h = 64;
        auto render_str = [&](std::string_view str, int mode) {
            RendererConfig cfg{};
            cfg.width = w;
            cfg.height = h;
            cfg.force_cpu_fallback = true;
            auto r = KerneTileRenderer::create(cfg);
            KT_CHECK(r != nullptr);
            std::vector<uint8_t> out(static_cast<size_t>(w) * h * 4, 0);
            r->begin_frame();
            if (mode < 0) {
                r->draw_text_scaled(str, 10.0f, 16.0f, 20.0f, Color::white(), 1.25f, 400, false, prop_font);
            } else {
                r->draw_text_scaled(str, 10.0f, 16.0f, 20.0f, Color::white(), 1.25f, 400, false, prop_font, mode > 0);
            }
            r->end_frame();
            r->render_to_rgba8(out.data());
            return out;
        };

        auto max_x_of = [&](const std::vector<uint8_t>& fb) {
            uint32_t mx = 0;
            for (uint32_t y = 0; y < h; ++y) {
                for (uint32_t x = 0; x < w; ++x) {
                    if (fb[(static_cast<size_t>(y) * w + x) * 4 + 3] > 0u) {
                        mx = std::max(mx, x);
                    }
                }
            }
            KT_CHECK(mx > 0u);
            return mx;
        };

        const auto fb_1_omit  = render_str("11111%", -1);
        const auto fb_1_false = render_str("11111%", 0);
        const auto fb_8_false = render_str("88888%", 0);
        const auto fb_1_true  = render_str("11111%", 1);
        const auto fb_8_true  = render_str("88888%", 1);

        KT_CHECK(fb_1_omit == fb_1_false);
        const uint32_t max_1_false = max_x_of(fb_1_false);
        const uint32_t max_8_false = max_x_of(fb_8_false);
        const uint32_t max_1_true  = max_x_of(fb_1_true);
        const uint32_t max_8_true  = max_x_of(fb_8_true);

        KT_CHECK(max_1_false < max_8_false);
        KT_CHECK(std::abs(static_cast<int>(max_1_true) - static_cast<int>(max_8_true)) <= 1);
    }
#endif

    std::cout << "  -> Default-Disabled Preservation (R1, R2, R3, R5) + 1.5x DPI & Skip Rules PASSED." << std::endl;
}

#if defined(_WIN32) && defined(KERNETILE_D3D11)
void test_d3d11_window_backend_runtime_smoke() {
    std::cout << "[Test 5] Testing Windows Native D3D11 Compute Backend..." << std::endl;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"KerneTileD3D11TestWnd";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"D3D11 Smoke", WS_POPUP,
        0, 0, 320, 240, nullptr, nullptr, wc.hInstance, nullptr);
    KT_CHECK(hwnd != nullptr);

    RendererConfig cfg{};
    cfg.width = 320;
    cfg.height = 240;
    cfg.force_cpu_fallback = false;
    auto renderer = KerneTileRenderer::create(cfg);
    KT_CHECK(renderer != nullptr);
    renderer->set_compute_target(hwnd, nullptr);

    renderer->begin_frame();
    renderer->draw_rect(Rect{0.0f, 0.0f, 320.0f, 240.0f}, Color(0.12f, 0.14f, 0.18f, 1.0f));
    renderer->draw_shadowed_box(Rect{40.0f, 40.0f, 220.0f, 160.0f}, Color(0.25f, 0.55f, 0.95f, 1.0f), 12.0f, 8.0f, 0.0f, Vec2{0.0f, 3.0f});
    renderer->draw_text("D3D11 OK", 60.0f, 70.0f, 18.0f, Color::white());
    renderer->end_frame();
    KT_CHECK(renderer->present_computed_frame());
    KT_CHECK(renderer->is_hardware_accelerated());

    // Frame 2: 3-Pass BackdropFilter 模糊通道
    renderer->begin_frame();
    renderer->draw_rect(Rect{0.0f, 0.0f, 320.0f, 240.0f}, Color(0.12f, 0.14f, 0.18f, 1.0f));
    renderer->draw_rect(Rect{20.0f, 20.0f, 280.0f, 200.0f}, Color(0.9f, 0.3f, 0.2f, 1.0f), 16.0f);
    core::UiPrimitive backdrop{};
    backdrop.min_x = 60.0f; backdrop.min_y = 60.0f; backdrop.max_x = 260.0f; backdrop.max_y = 180.0f;
    backdrop.radius_top_left = backdrop.radius_top_right = backdrop.radius_bottom_right = backdrop.radius_bottom_left = 12.0f;
    backdrop.color_r = 0.2f * 0.6f; backdrop.color_g = 0.2f * 0.6f; backdrop.color_b = 0.25f * 0.6f; backdrop.color_a = 0.6f;
    backdrop.shadow_blur = 32.0f;
    backdrop.flags = static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter);
    renderer->push_primitive(backdrop);
    renderer->end_frame();
    KT_CHECK(renderer->present_computed_frame());

    // Frame 3: Resize 后重绘
    renderer->resize(480, 320);
    renderer->begin_frame();
    renderer->draw_rect(Rect{0.0f, 0.0f, 480.0f, 320.0f}, Color(0.08f, 0.10f, 0.12f, 1.0f));
    renderer->end_frame();
    KT_CHECK(renderer->present_computed_frame());

    // Exercise wrapping in both directions, dirty tiles across the seam, a scroll without
    // dirty tiles, a regular partial update and a resize while the rows are still rotated.
    for (int dy : {-73, -73, -73, -73, -37, 48, 69, 0, 11}) {
        renderer->begin_frame();
        renderer->draw_rect({0, 0, 480, 320}, Color::black());
        renderer->draw_rect({19, 24, 76, 98}, dy > 0 ? Color::white() : Color::black());
        renderer->end_frame();
        if (dy) {
            const float extra[]{15, 23, 70, 90};
            renderer->set_gpu_scroll_blit(3, 5, 478, 317, dy, extra, dy == -37 ? 0u : 1u);
        }
        KT_CHECK(renderer->present_computed_frame(true));
        KT_CHECK(renderer->is_hardware_accelerated());
    }

    // Alternate large scrolls, small chart regions and partial draws across texture resizes.
    for (uint32_t size : {512u, 253u, 501u}) {
        renderer->resize(size, size);
        const float edge = static_cast<float>(size);
        for (int i = 0; i < 6; ++i) {
            renderer->begin_frame();
            renderer->draw_rect({0, 0, edge, edge}, Color::black());
            const float y = 48.0f + ((i & 1) ? 5.0f : 0.0f);
            renderer->draw_rect({20, y, 80, y + 12}, Color::white());
            renderer->end_frame();
            if (i == 1 || i == 2) {
                renderer->set_gpu_scroll_blit(3, 2, size - 4, size - 3, i == 1 ? 5 : -5);
            } else if (i == 3 || i == 4) {
                const KerneTileRenderer::ChartScrollRegionPx charts[] = {
                    {0, 0, size, size, i == 3 ? 7 : -7}, {8, 8, 100, 100, -3}
                };
                renderer->set_gpu_chart_scroll_blits(charts, 2);
            }
            KT_CHECK(renderer->present_computed_frame());
            KT_CHECK(renderer->is_hardware_accelerated());
        }
    }

    renderer.reset();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    std::cout << "  -> Windows Native D3D11 Compute Backend PASSED (HW Accelerated)." << std::endl;
}
#endif

void test_waveform_dirty_tracking() {
    std::cout << "[Test 5] Testing Waveform Data Dirty-Tile Tracking..." << std::endl;

    RendererConfig cfg{};
    cfg.width = 256;
    cfg.height = 128;
    cfg.force_cpu_fallback = true;
    auto renderer = KerneTileRenderer::create(cfg);
    KT_CHECK(renderer != nullptr);

    std::vector<uint8_t> fb(static_cast<size_t>(cfg.width) * cfg.height * 4, 0);
    const Rect wf1_box{16.0f, 16.0f, 96.0f, 64.0f};   // tx 1..5, ty 1..3 (15 tiles)
    const Rect wf2_box{144.0f, 16.0f, 224.0f, 64.0f}; // tx 9..13, ty 1..3 (15 tiles)
    const Color stroke(0.2f, 0.6f, 1.0f, 1.0f);
    const std::array<float, 4> h_flat{0.0f, 0.0f, 0.0f, 0.0f};
    const std::array<float, 4> h_spike{0.1f, 0.6f, 0.9f, 0.4f};

    // Frame 0: initial draw
    renderer->begin_frame();
    renderer->draw_waveform(wf1_box, 16.0f, 26.0f, 63.5f, -46.0f, h_flat, stroke, 1.5f, 0.2f);
    renderer->end_frame();
    renderer->render_to_rgba8(fb.data());

    // Frame 1: identical waveform data -> 0 dirty tiles
    renderer->begin_frame();
    renderer->draw_waveform(wf1_box, 16.0f, 26.0f, 63.5f, -46.0f, h_flat, stroke, 1.5f, 0.2f);
    renderer->end_frame();
    KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == 0u);

    // Frame 2: identical primitive geometry, only waveform height samples changed -> must mark wf1 tiles dirty
    renderer->begin_frame();
    renderer->draw_waveform(wf1_box, 16.0f, 26.0f, 63.5f, -46.0f, h_spike, stroke, 1.5f, 0.2f);
    renderer->end_frame();
    renderer->render_to_rgba8(fb.data());
    KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == 15u);

    // Frame 3: settle -> 0 dirty tiles
    renderer->begin_frame();
    renderer->draw_waveform(wf1_box, 16.0f, 26.0f, 63.5f, -46.0f, h_spike, stroke, 1.5f, 0.2f);
    renderer->end_frame();
    KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == 0u);

    // Frame 4: insert wf2 BEFORE wf1 (shifts wf1's buffer base offset) -> only wf2's 15 tiles dirty, wf1 stays clean
    renderer->begin_frame();
    renderer->draw_waveform(wf2_box, 144.0f, 26.0f, 63.5f, -46.0f, h_flat, stroke, 1.5f, 0.2f);
    renderer->draw_waveform(wf1_box, 16.0f, 26.0f, 63.5f, -46.0f, h_spike, stroke, 1.5f, 0.2f);
    renderer->end_frame();
    KT_CHECK(renderer->get_last_frame_stats().dirty_tiles == 15u);
    for (const auto& dt : renderer->get_last_dirty_tiles()) {
        KT_CHECK(dt.tx >= 9u && dt.tx <= 13u);
    }

    // Steep dashed waveform: dx=10, dy=-100 (arc length ~100.5px), dash_period=10, dash_duty=0.5
    // Arc-length dashing must produce ~10 dash/gap transitions along Y, not 1 stretched horizontal dash!
    {
        std::vector<uint8_t> dash_fb(static_cast<size_t>(cfg.width) * cfg.height * 4, 0);
        const std::array<float, 2> steep_h{0.0f, 1.0f};
        renderer->begin_frame();
        renderer->draw_waveform(
            Rect{10.0f, 10.0f, 40.0f, 120.0f},
            20.0f, 10.0f, 114.0f, -100.0f,
            steep_h, Color(1.0f, 1.0f, 1.0f, 1.0f), 2.0f, 0.0f, 10.0f, 0.5f);
        renderer->end_frame();
        renderer->render_to_rgba8(dash_fb.data());

        int transitions = 0;
        bool prev_on = false;
        for (int y = 16; y <= 112; ++y) {
            const float t = static_cast<float>(114 - y) / 100.0f;
            const int x = static_cast<int>(std::lround(20.0f + t * 10.0f));
            const uint8_t a = dash_fb[(static_cast<size_t>(y) * cfg.width + static_cast<size_t>(x)) * 4 + 3];
            const bool on = (a >= 128);
            if (y > 16 && on != prev_on) ++transitions;
            prev_on = on;
        }
        KT_CHECK(transitions >= 14);
    }

    std::cout << "  -> Waveform Data Dirty-Tile & Arc-Length Dash PASSED." << std::endl;
}

void test_dynamic_atlas_bounds_safety() {
    std::cout << "[Test 6] Testing DynamicAtlas Overflow & Null-Pointer Guards..." << std::endl;
    kernetile::atlas::DynamicAtlas atlas(64, 64, kernetile::atlas::AtlasFormat::RGBA8_UNORM);
    std::array<uint8_t, 64> px{};
    px.fill(0xAB);

    KT_CHECK(!atlas.allocate_and_upload(0xFFFFFFFEu, 1u, px.data()).has_value());
    KT_CHECK(!atlas.allocate_and_upload(0xFFFFFFFFu, 1u, px.data()).has_value());
    KT_CHECK(!atlas.allocate_and_upload(1u, 0xFFFFFFFEu, px.data()).has_value());
    KT_CHECK(!atlas.allocate_and_upload(63u, 1u, px.data()).has_value());
    KT_CHECK(!atlas.allocate_and_upload(1u, 63u, px.data()).has_value());
    KT_CHECK(!atlas.allocate_and_upload(4u, 4u, nullptr).has_value());
    KT_CHECK(atlas.allocate_and_upload(4u, 4u, px.data()).has_value());

    std::cout << "  -> DynamicAtlas Overflow & Null-Pointer Guards PASSED." << std::endl;
}

int main() {
    configure_test_environment();
    std::cout << "=== Phase 10 Renderer Lifecycle Tests ===" << std::endl;

    test_scroll_rows();
    test_cpu_worker_lifecycle();
    test_renderer_api_lifecycle();
    test_m1_2_opt_in_features();
    test_pointer_reveal_4k_dirty_tile_isolation();
    test_default_disabled_preservation_and_r2_r5();
    test_waveform_dirty_tracking();
    test_dynamic_atlas_bounds_safety();
#if defined(_WIN32) && defined(KERNETILE_D3D11)
    test_d3d11_window_backend_runtime_smoke();
#endif

    std::cout << "=== All Renderer Lifecycle Tests PASSED (100%) ===" << std::endl;
    return 0;
}
