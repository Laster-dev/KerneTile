#include "kernetile/renderer.hpp"
#include "../src/compute/ui_compute.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <string_view>

using namespace kernetile;
using namespace kernetile::math;

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); std::exit(1); } } while (false)

// Capture compute submissions without a window, GPU, driver scheduling or vsync.
namespace kernetile::compute {
static std::vector<uint32_t> submitted_ids;
static bool submitted_full_frame = false;
static bool scroll_blit_supported = true;
static bool submitted_scroll_blit = false;
static size_t submitted_chart_scrolls = 0;
static uint32_t submissions = 0;
static bool benchmark = false;
static size_t submitted_tiles = 0;
static uint32_t split = UINT32_MAX;
static bool fail_next = false;
static bool async_loss = false;
static std::vector<atlas::RectU32> gray_updates, color_updates;

class CaptureBackend final : public Backend {
public:
    bool ready() const noexcept override { return !async_loss; }
    bool device_lost() const noexcept override { return async_loss; }
    bool supports_scroll_blit() const noexcept override { return scroll_blit_supported; }
    bool submit_external_d3d11(const Frame& frame, const ExternalD3D11DrawParams&) override {
        return submit(frame);
    }
    bool submit(const Frame& frame) override {
        ++submissions;
        if (fail_next) {
            fail_next = false;
            return false;
        }
        submitted_tiles += frame.tiles.size();
        if (!benchmark) {
            submitted_ids.clear();
            split = frame.backdrop_split;
            gray_updates.assign(frame.atlas_updates.begin(), frame.atlas_updates.end());
            color_updates.assign(frame.color_atlas_updates.begin(), frame.color_atlas_updates.end());
            if (frame.full_frame && frame.width && frame.height) CHECK(frame.covers_output());
            submitted_full_frame = frame.full_frame;
            submitted_scroll_blit = frame.scroll_blit.valid;
            submitted_chart_scrolls = frame.chart_scroll_blits.size();
            const tile::TileGrid grid(frame.width, frame.height);
            tile::TileBinner reference(0);
            const auto& bins = reference.bin_primitives(grid, frame.primitives, true, frame.clips);
            CHECK(std::equal(frame.indices.begin(), frame.indices.end(), bins.indices.begin(), bins.indices.end()));
            for (const auto& t : frame.tiles) {
                CHECK(t.x < (frame.width + 15u) / 16u && t.y < (frame.height + 15u) / 16u);
                CHECK(t.offset + t.count <= frame.indices.size());
                const auto id = grid.get_tile_id(t.x, t.y);
                CHECK(t.offset == bins.headers[id].primitive_offset);
                CHECK(t.count == bins.headers[id].primitive_count);
                submitted_ids.push_back(id);
            }
        }
        return true;
    }
};

std::unique_ptr<Backend> create(void*, void*, bool, bool) {
    async_loss = false;
    return std::make_unique<CaptureBackend>();
}
void prewarm(void*, bool) {}
std::unique_ptr<Backend> create_external_d3d12(const ExternalD3D12Target&) { return {}; }
std::unique_ptr<Backend> create_external_d3d11(const ExternalD3D11Target&) {
    return std::make_unique<CaptureBackend>();
}
std::unique_ptr<Backend> create_external_d3d9(const ExternalD3D9Target&) { return {}; }
} // namespace kernetile::compute

static void check_resource_recovery() {
    RendererConfig cfg{};
    cfg.width = 47;
    cfg.height = 31;
    cfg.atlas_size = cfg.color_atlas_size = 256;
    auto renderer = KerneTileRenderer::create(cfg);
    renderer->set_external_d3d11_target({});
    auto draw = [&](uint64_t key, bool offscreen = false) {
        renderer->begin_frame();
        renderer->draw_rect({0, 0, 47, 31}, Color::black());
        if (key) {
            const Rect rect = offscreen ? Rect{80, 1, 90, 11} : Rect{1, 1, 11, 11};
            const uint8_t gray[4] = {255, 97, 33, 0};
            const uint8_t color[16] = {255, 0, 0, 255};
            renderer->draw_alpha_mask(key, rect, 2, 2, gray, Color::white());
            renderer->draw_image(key, rect, 2, 2, color);
        }
        renderer->end_frame();
    };
    auto present = [&]() { CHECK(renderer->present_external_d3d11_frame({})); };
    draw(0);
    present();
    draw(1, true);
    present();
    CHECK(compute::submitted_ids.empty());
    draw(1);
    present();
    CHECK(compute::gray_updates.size() == 1 && compute::color_updates.size() == 1);
    draw(2);
    draw(3);
    std::vector<uint8_t> readback(cfg.width * cfg.height * 4);
    renderer->render_to_rgba8(readback.data());
    present();
    CHECK(compute::gray_updates.size() == 2 && compute::color_updates.size() == 2);
    renderer->invalidate_external_device_objects();
    present();
    CHECK(compute::submitted_full_frame && compute::submitted_ids.size() == 6);
    draw(4);
    compute::fail_next = true;
    CHECK(!renderer->present_external_d3d11_frame({}));
    present();
    CHECK(compute::submitted_full_frame && compute::submitted_ids.size() == 6);
    CHECK(!compute::gray_updates.empty() && !compute::color_updates.empty());
    renderer->reset_text_atlases();
    CHECK(!renderer->present_external_d3d11_frame({}));
    draw(1);
    present();
    CHECK(compute::submitted_full_frame && compute::submitted_ids.size() == 6);
    CHECK(compute::gray_updates.size() == 1 && compute::gray_updates.front().w == 256);
    CHECK(compute::color_updates.size() == 1 && compute::color_updates.front().w == 256);
    renderer->resize(31, 47);
    CHECK(!renderer->present_external_d3d11_frame({}));
    draw(0);
    present();
    CHECK(compute::submitted_full_frame && compute::submitted_ids.size() == 6);
    renderer->begin_frame();
    renderer->draw_rect({0, 0, 31, 47}, Color::white());
    renderer->draw_backdrop_blur({0, 0, 12, 13}, Color{0.1f, 0.1f, 0.1f, 0.5f});
    renderer->draw_backdrop_blur({1, 2, 9, 15}, Color{0.2f, 0.2f, 0.2f, 0.5f});
    renderer->end_frame();
    present();
    CHECK(compute::split == 1 && compute::submitted_full_frame && compute::submitted_ids.size() == 6);
    renderer->set_compute_target(reinterpret_cast<void*>(1));
    draw(5);
    compute::fail_next = true;
    CHECK(renderer->present_computed_frame());
    CHECK(compute::split == UINT32_MAX && compute::submitted_full_frame && compute::submitted_ids.size() == 6);
    CHECK(!compute::gray_updates.empty() && !compute::color_updates.empty());
    compute::async_loss = true;
    CHECK(!renderer->compute_ready());
    CHECK(renderer->present_computed_frame());
    CHECK(renderer->compute_ready() && compute::submitted_full_frame && compute::submitted_ids.size() == 6);
}

static void check_pending_frames() {
    RendererConfig cfg{};
    cfg.width = 64;
    cfg.height = 16;
    auto renderer = KerneTileRenderer::create(cfg);
    renderer->set_compute_target(nullptr);
    auto draw = [&](uint32_t changes) {
        renderer->begin_frame();
        for (uint32_t i = 0; i < 4; ++i) {
            const float x = static_cast<float>(i * 16);
            renderer->draw_rect(Rect{x + 2, 2, x + 14, 14}, (changes & (1u << i)) ? Color::white() : Color::black());
        }
        renderer->end_frame();
    };
    auto present = [&](std::vector<uint32_t> expected, bool force = false) {
        const auto before = compute::submissions;
        CHECK(renderer->present_computed_frame(force));
        CHECK(compute::submissions == before + 1);
        CHECK(compute::submitted_ids == expected);
    };
    draw(0);
    present({0, 1, 2, 3});
    draw(8);
    draw(9);
    draw(3); // Changed tiles 1 and 3. Tile 3 also changed in the first pending frame.
    CHECK(renderer->get_last_dirty_tiles().size() == 2);
    CHECK(renderer->get_last_dirty_tiles()[0].tile_id == 1);
    CHECK(renderer->get_last_dirty_tiles()[1].tile_id == 3);
    draw(3); // An identical last frame must not erase earlier changes.
    CHECK(renderer->get_last_dirty_tiles().empty());
    present({0, 1, 3});
    present({}, true);
    draw(3);
    const auto before = compute::submissions;
    CHECK(renderer->present_computed_frame());
    CHECK(compute::submissions == before);
    draw(7);
    present({2});
    draw(8); // All four tiles changed, followed by a partially dirty frame.
    draw(9);
    present({0, 1, 2, 3});
    draw(10);
    draw(5); // The latest full update supersedes previous partial updates.
    present({0, 1, 2, 3});
    draw(10);
    const uint32_t extra[] = {32, 0, 48, 16};
    const KerneTileRenderer::ChartScrollRegionPx scroll{0, 0, 64, 16, 16, extra, 1};
    renderer->set_gpu_chart_scroll_blits(&scroll, 1);
    present({0, 2}); // Only the uncovered strip and explicitly invalidated tile.
    draw(15);
    draw(14);
    renderer->resize(32, 16);
    draw(0);
    present({0, 1});
    draw(2);
    present({1});
}

static void check_pending_tile_words() {
    RendererConfig cfg{};
    cfg.width = 33 * 16;
    cfg.height = 5 * 16; // 165 tiles, including a partial final word.
    auto renderer = KerneTileRenderer::create(cfg);
    renderer->set_compute_target(nullptr);
    auto draw = [&](std::initializer_list<uint32_t> ids) {
        renderer->begin_frame();
        const uint32_t columns = cfg.width / 16;
        for (uint32_t id : ids) {
            renderer->invalidate_dirty_region(id % columns * 16, id / columns * 16, 1, 1);
        }
        renderer->end_frame();
    };
    auto present = [&](const std::vector<uint32_t>& ids) {
        const auto before = compute::submissions;
        CHECK(renderer->present_computed_frame());
        CHECK(compute::submissions == before + 1);
        CHECK(compute::submitted_ids == ids);
    };
    std::vector<uint32_t> all;
    for (uint32_t i = 0; i < 165; ++i) all.push_back(i);
    draw({});
    present(all);
    draw({164, 64, 0});
    draw({128, 63, 64});
    draw({});
    draw({127, 0});
    CHECK(renderer->get_last_dirty_tiles().size() == 2);
    draw({});
    CHECK(renderer->get_last_dirty_tiles().empty());
    present({0, 63, 64, 127, 128, 164});
    draw({130});
    draw({2});
    present({2, 130}); // No stale bits from the previous batch.
    renderer->invalidate_dirty_region(0, 0, cfg.width, cfg.height);
    draw({});
    draw({128});
    present(all); // The last word has only 37 valid bits.
    draw({0, 33, 66});
    draw({99, 132});
    const float extra[] = {0, 48, 16, 64};
    renderer->set_gpu_scroll_blit(0, 0, 528, 80, 16, extra, 1);
    present({0, 99}); // Merged tiles must still respect the blit and extra repaint.
    draw({1});
    draw({64});
    renderer->set_compute_target(nullptr);
    draw({});
    present(all);
    cfg.width = 32 * 16;
    cfg.height = 2 * 16;
    renderer->resize(cfg.width, cfg.height);
    all.resize(64);
    draw({});
    present(all);
    renderer->invalidate_dirty_region(0, 0, cfg.width, cfg.height);
    draw({});
    draw({});
    present(all); // A complete 64-bit word must retain its highest bit.
}

// A full list is reusable only while both the grid and all bin headers match.
static void check_compute_tile_reuse() {
    RendererConfig cfg{};
    cfg.width = 64;
    cfg.height = 32;
    auto renderer = KerneTileRenderer::create(cfg);
    renderer->set_compute_target(nullptr);
    auto draw = [&](bool white, float x) {
        renderer->begin_frame();
        renderer->draw_rect({0, 0, 64, 64}, white ? Color::white() : Color::black());
        renderer->draw_rect({x, 0, x + 16, 16}, Color(0.2f, 0.4f, 0.1f, 0.5f));
        renderer->end_frame();
    };
    auto check_full = [&](bool forced) {
        const auto before = compute::submissions;
        CHECK(renderer->present_computed_frame());
        CHECK(compute::submissions == before + 1);
        CHECK(compute::submitted_full_frame == forced);
        CHECK(compute::submitted_ids == std::vector<uint32_t>({0, 1, 2, 3, 4, 5, 6, 7}));
    };
    draw(false, 0);
    check_full(true);
    draw(true, 0);
    check_full(false);
    draw(false, 32); // Rebin between submissions, then reuse those new bins.
    draw(false, 32);
    CHECK(renderer->get_last_dirty_tiles().empty());
    check_full(false);
    draw(false, 16);
    CHECK(renderer->present_computed_frame());
    CHECK(compute::submitted_ids == std::vector<uint32_t>({1, 2}));
    draw(true, 16); // Partial submission overwrote the start of the full list.
    check_full(false);
    renderer->resize(32, 64); // Same number of tiles with a different stride.
    draw(false, 0);
    check_full(true);
    CHECK(renderer->present_computed_frame(true));
    CHECK(compute::submitted_ids.empty());

    // The external backend is called even without new UI. An empty viewport
    // must not consume the full refresh just because the buffer has capacity.
    renderer->set_external_d3d11_target({});
    draw(false, 0);
    CHECK(renderer->present_external_d3d11_frame({}));
    CHECK(compute::submitted_full_frame && compute::submitted_ids.size() == 8);
    CHECK(renderer->present_external_d3d11_frame({}));
    CHECK(!compute::submitted_full_frame && compute::submitted_ids.empty());
    renderer->resize(0, 0);
    draw(false, 0);
    for (int i = 0; i < 2; ++i) {
        CHECK(renderer->present_external_d3d11_frame({}));
        CHECK(compute::submitted_full_frame && compute::submitted_ids.empty());
    }
}

static void check_scroll_masks() {
    RendererConfig cfg{};
    cfg.width = 1063;
    cfg.height = 37; // 67 columns, 3 rows. The last tile is 7 x 5 pixels.
    auto renderer = KerneTileRenderer::create(cfg);
    renderer->set_compute_target(nullptr);
    auto draw = [&](bool white, float reveal_x = 0) {
        renderer->begin_frame();
        renderer->draw_rect({0, 0, 1063, 48}, white ? Color::white() : Color::black());
        if (reveal_x > 0) {
            renderer->draw_pointer_reveal({0, 0, 64, 48}, {reveal_x, 24}, 4, Color::white());
        }
        renderer->end_frame();
    };
    auto present = [&](const std::vector<uint32_t>& ids, bool force = false) {
        const auto before = compute::submissions;
        CHECK(renderer->present_computed_frame(force));
        CHECK(compute::submissions == before + 1);
        CHECK(!compute::submitted_full_frame);
        CHECK(compute::submitted_ids == ids);
    };
    draw(false);
    CHECK(renderer->present_computed_frame());
    draw(true);
    // The two extras overlap across bit 63/64. Tiles also in the uncovered strip
    // must appear only in the final deduplicated list of extra repaints.
    const float extra[] = {1008, 8, 1040, 17, 1023.5f, 16, 1040.5f, 32};
    renderer->set_gpu_scroll_blit(0, 0, cfg.width, cfg.height, 16, extra, 2);
    std::vector<uint32_t> expected;
    for (uint32_t i = 0; i < 63; ++i) expected.push_back(i);
    expected.insert(expected.end(), {65, 66, 63, 64, 130, 131, 132});
    present(expected);

    // An extra outside the viewport can still share the partial edge tile's ID.
    const uint32_t outside[] = {1063, 0, 1072, 16, 32, 37, 48, 43};
    const KerneTileRenderer::ChartScrollRegionPx chart{0, 0, 1063, 37, 7, outside, 2};
    draw(false);
    draw(false); // The merged mask covers the entire grid, including its partial word.
    renderer->set_gpu_chart_scroll_blits(&chart, 1);
    present({0, 67, 134});

    // Two different blits can both cover a tile. An explicit extra still wins.
    const float repaint[] = {15, 15, 17, 17};
    renderer->set_gpu_chart_scroll_blits(&chart, 1);
    renderer->set_gpu_scroll_blit(0, 0, cfg.width, cfg.height, -5, repaint, 1);
    present({0, 1, 67, 68}, true); // No pending frame.
    draw(true);
    renderer->set_gpu_chart_scroll_blits(&chart, 1);
    renderer->set_gpu_scroll_blit(0, 0, cfg.width, cfg.height, -5, repaint, 1);
    present({134, 0, 1, 67, 68});

    renderer->resize(64, 48);
    draw(false, 24);
    CHECK(renderer->present_computed_frame());
    draw(true, 44.25f);
    renderer->set_gpu_scroll_blit(0, 0, 64, 48, 16);
    present({0, 1, 2, 3, 5, 6, 7}); // Old and new reveal, including fractional overlap.
    draw(false);
    renderer->set_gpu_scroll_blit(0, 0, 64, 48, -16);
    present({6, 7, 8, 9, 10, 11});
    draw(true);
    renderer->set_gpu_scroll_blit(0, 0, 64, 48, -48, repaint, 1);
    present({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}); // Shift too large.
}

static void check_scroll_blit_backend_gate() {
    RendererConfig cfg{};
    cfg.width = 64;
    cfg.height = 48; // 4x3 = 12 tiles
    auto renderer = KerneTileRenderer::create(cfg);
    renderer->set_compute_target(nullptr);

    auto draw_solid = [&](bool white) {
        renderer->begin_frame();
        renderer->draw_rect({0, 0, 64, 48}, white ? Color::white() : Color::black());
        renderer->end_frame();
    };

    draw_solid(false);
    CHECK(renderer->present_computed_frame());

    compute::scroll_blit_supported = false;

    const float extra[] = {16, 16, 32, 32};
    const uint32_t chart_extra[] = {32, 16, 48, 32};
    const KerneTileRenderer::ChartScrollRegionPx chart{0, 0, 64, 48, 16, chart_extra, 1};

    draw_solid(true);
    renderer->set_gpu_scroll_blit(0, 0, 64, 48, -16, extra, 1);
    renderer->set_gpu_chart_scroll_blits(&chart, 1);
    CHECK(renderer->present_computed_frame());
    CHECK(compute::submitted_ids == std::vector<uint32_t>({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}));
    CHECK(!compute::submitted_scroll_blit);
    CHECK(compute::submitted_chart_scrolls == 0);

    // Partial multi-frame merged update with scroll blit set must keep all dirty tiles.
    renderer->begin_frame();
    renderer->draw_rect({0, 0, 64, 48}, Color::white());
    renderer->draw_rect({16, 16, 32, 32}, Color::black()); // tile 5
    renderer->end_frame();
    renderer->begin_frame();
    renderer->draw_rect({0, 0, 64, 48}, Color::white());
    renderer->draw_rect({16, 16, 32, 32}, Color::black()); // tile 5
    renderer->draw_rect({32, 32, 48, 48}, Color::black()); // tile 10
    renderer->end_frame();
    renderer->set_gpu_scroll_blit(0, 0, 64, 48, 16);
    CHECK(renderer->present_computed_frame());
    CHECK(compute::submitted_ids == std::vector<uint32_t>({5, 10}));
    CHECK(!compute::submitted_scroll_blit);
    CHECK(compute::submitted_chart_scrolls == 0);

    compute::scroll_blit_supported = true;
}

// Compare each update with a fresh binner, including cases where the outer tile range stays fixed.
static void check_binning_reuse() {
    tile::TileBinner cached(0);
    tile::TileGrid grid(128, 96);
    std::vector<core::UiPrimitive> prims(2);
    for (auto& p : prims) p.max_x = p.max_y = 96;
    core::ClipRect clip{};
    clip.max_x = clip.max_y = 96;
    auto check = [&](bool occlusion = true) {
        tile::TileBinner fresh(0);
        const auto& expected = fresh.bin_primitives(grid, prims, occlusion, {&clip, 1});
        const auto& actual = cached.bin_primitives(grid, prims, occlusion, {&clip, 1});
        CHECK(actual.indices == expected.indices);
        CHECK(actual.total_indices_count == expected.total_indices_count);
        CHECK(actual.max_primitives_per_tile == expected.max_primitives_per_tile);
        CHECK(actual.headers.size() == expected.headers.size());
        for (size_t i = 0; i < actual.headers.size(); ++i) {
            CHECK(actual.headers[i].primitive_offset == expected.headers[i].primitive_offset);
            CHECK(actual.headers[i].primitive_count == expected.headers[i].primitive_count);
            CHECK(actual.headers[i].flags == expected.headers[i].flags);
        }
    };
    check();
    prims[1].color_r = 0.6f;
    check();
    check(false);
    check();
    prims[1].radius_top_left = 8;
    check();
    prims[1].color_a = 0.8f;
    check();
    prims[1].border_width = 1;
    check();
    prims[1].border_width = 12;
    check();
    prims[1] = prims[0];
    prims[1].clip_index = 0;
    check();
    clip.flags = core::kClipFlagFeatherTop;
    check();
    clip.max_x = 32;
    check();
    prims[1].color_a = 0;
    check();
    check(false);
    grid = tile::TileGrid(96, 128); // Same total and coverage, different row stride.
    check(false);
    prims.pop_back();
    check();
    prims.clear();
    check();
    check();
    grid = tile::TileGrid(96, 144);
    check();
    prims.resize(1);
    prims[0].min_x = prims[0].min_y = -8;
    prims[0].max_x = prims[0].max_y = 8;
    check();
    for (const auto empty : {tile::TileGrid(0, 32), tile::TileGrid(32, 0), tile::TileGrid(0, 0)}) {
        const auto& bins = cached.bin_primitives(empty, prims);
        CHECK(bins.headers.empty() && bins.indices.empty());
        CHECK(bins.total_indices_count == 0 && bins.max_primitives_per_tile == 0);
        check(); // Restore the previous nonempty grid with unchanged primitives.
    }
}

static void check_binning_count_limit() {
    tile::TileBinner binner(2);
    const tile::TileGrid grid(32, 16);
    std::vector<core::UiPrimitive> prims;
    for (uint32_t count : {65534u, 65535u, 65536u, 4u}) {
        prims.assign(count + 1, {});
        for (auto& p : prims) p.max_x = p.max_y = 16;
        prims.back().min_x = 16;
        prims.back().max_x = 32;
        const auto& bins = binner.bin_primitives(grid, prims, false);
        const uint32_t kept = std::min(count, 65535u);
        CHECK(bins.max_primitives_per_tile == kept);
        CHECK(bins.headers[0].primitive_count == kept);
        CHECK(bins.headers[1].primitive_offset == kept);
        CHECK(bins.headers[1].primitive_count == 1);
        CHECK(bins.indices.size() == kept + 1);
        for (uint32_t i = 0; i < kept; ++i) CHECK(bins.indices[i] == i);
        CHECK(bins.indices.back() == count);
    }
}

static void check_dirty_tracker() {
    tile::DirtyTracker tracker(0);
    tile::TileGrid grid(48, 32);
    std::vector<core::TileHeader> headers(6);
    std::vector<uint32_t> indices;
    std::vector<core::UiPrimitive> prims;
    std::vector<core::ClipRect> clips;
    std::vector<float> samples;
    auto check = [&](std::initializer_list<uint32_t> ids) {
        const auto& result = tracker.update(grid, headers, indices, prims, clips, samples);
        CHECK(result.dirty_count == ids.size());
        CHECK(result.dirty_coords.size() == ids.size());
        CHECK(result.dirty_tiles.size() == ids.size());
        CHECK(result.dispatch_group_count_x == ids.size());
        CHECK(result.dispatch_group_count_y == 1 && result.dispatch_group_count_z == 1);
        const auto total = grid.get_total_tiles();
        CHECK(result.culling_ratio == (total ? 1.0 - static_cast<double>(ids.size()) / total : 1.0));
        size_t i = 0;
        for (auto id : ids) {
            const auto coord = grid.get_tile_coord(id);
            const auto& info = result.dirty_tiles[i];
            CHECK(info.tile_id == id && info.tx == coord.x && info.ty == coord.y && info.pad == 0);
            CHECK(result.dirty_coords[i].x == coord.x && result.dirty_coords[i].y == coord.y);
            ++i;
        }
    };

    check({});
    tracker.reset();
    check({0, 1, 2, 3, 4, 5});
    tracker.reset();
    grid = tile::TileGrid(32, 48); // Same tile IDs, different row stride.
    check({0, 1, 2, 3, 4, 5});
    for (int i = 0; i < 2; ++i) {
        tracker.invalidate_region(2, 0, 0, 0, 2);
        tracker.invalidate_region(2, 0, 0, 0, 2);
        check({0, 2, 4});
    }
    tracker.invalidate_region(2, 1, 0, 1, 2);
    check({1, 3, 5});
    tracker.invalidate_region(2, 0, 0, 1, 1);
    check({0, 1, 2, 3});
    check({});

    // The same clip chain and samples may move when unrelated primitives are inserted.
    prims.resize(2);
    clips.resize(2);
    clips[1].parent_index = 0;
    prims[0].clip_index = 1;
    prims[1].flags = core::kWaveformFlagBits;
    prims[1].atlas_u1 = 3;
    samples = {1, 2, 3};
    indices = {0, 1, 0, 1};
    headers[0] = {0, 1, 0};
    headers[2] = {1, 1, 0};
    headers[5] = {2, 2, 0};
    check({0, 2, 5});
    clips.insert(clips.begin(), core::ClipRect{});
    clips[2].parent_index = 1;
    prims[0].clip_index = 2;
    samples.insert(samples.begin(), 9.0f);
    prims[1].atlas_u0 = 1;
    check({});
    clips[1].corner_radius = 2;
    check({0, 5});
    clips[2].flags = core::kClipFlagFeatherTop;
    clips[2].reserved = 32;
    check({0, 5});
    samples.back() = 4;
    check({2, 5});
    samples.pop_back(); // Truncated external data.
    check({2, 5});
    std::swap(indices[2], indices[3]);
    check({5});
    headers.assign(6, {});
    check({0, 2, 5}); // Clear formerly occupied tiles.
    check({});
    grid = tile::TileGrid(0, 48);
    tracker.reset();
    check({});
}

// The renderer pairs the binner and tracker. Retained bins must still pick up changes
// to parent clips, external samples, explicit invalidation and the debug overlay.
static void check_reused_bin_updates() {
    RendererConfig cfg{};
    cfg.width = 96;
    cfg.height = 64;
    auto renderer = KerneTileRenderer::create(cfg);
    renderer->set_compute_target(nullptr);

    float radius = 1;
    float samples[] = {1, 2, 3};
    float overlay = 0.1f;
    bool visible = true;
    auto draw = [&](const std::vector<uint32_t>& expected) {
        renderer->begin_frame();
        if (visible) {
            renderer->push_clip({16, 0, 32, 16}, radius);
            renderer->push_clip({16, 0, 32, 16}, 0);
            renderer->draw_rect({16, 0, 32, 16}, Color::white());
            renderer->pop_clip();
            renderer->pop_clip();
            renderer->draw_waveform({66, 34, 78, 46}, 66, 6, 40, 1, samples,
                                    Color::white(), 1, 0, 0, 0.5f);
        }
#if !defined(NDEBUG)
        renderer->mark_scene_end();
#endif
        renderer->draw_rect({82, 50, 94, 62}, Color(overlay, 0, 0, 1));
        renderer->end_frame();
        const auto& dirty = renderer->get_last_dirty_tiles();
        CHECK(dirty.size() == expected.size());
        for (size_t i = 0; i < expected.size(); ++i) {
            CHECK(dirty[i].tile_id == expected[i]);
            CHECK(dirty[i].tx == expected[i] % 6 && dirty[i].ty == expected[i] / 6);
        }
        auto before = compute::submissions;
        CHECK(renderer->present_computed_frame());
        CHECK(compute::submissions == before + (expected.empty() ? 0 : 1));
        if (!expected.empty()) CHECK(compute::submitted_ids == expected);
    };

    std::vector<uint32_t> all;
    for (uint32_t id = 0; id < 24; ++id) all.push_back(id);
    draw(all);
    draw({});
    radius = 3;
    draw({1});
    samples[1] += 1;
    draw({16});
    overlay = 0.8f;
    draw({23});
#if !defined(NDEBUG)
    CHECK(renderer->get_last_scene_dirty_tiles().empty());
#endif
    samples[2] -= 1;
    radius = 2;
    draw({1, 16});
#if !defined(NDEBUG)
    CHECK(renderer->get_last_scene_dirty_tiles().size() == 2);
#endif
    renderer->invalidate_dirty_region(0, 48, 1, 1);
    renderer->invalidate_dirty_region(0, 48, 1, 1);
    samples[0] += 1;
    draw({16, 18});
    draw({});
    renderer->set_dithering_enabled(!renderer->is_dithering_enabled());
    draw(all);
    visible = false;
    draw({1, 16});
    draw({});
    visible = true;
    draw({1, 16});
}

// Optional microbenchmark. Only end_frame and (for compute) the submission preparation are timed.
static void benchmark_frames(uint32_t width, uint32_t height, bool gpu, int mode) {
    RendererConfig cfg{};
    cfg.width = width;
    cfg.height = height;
    cfg.force_cpu_fallback = !gpu;
    auto renderer = KerneTileRenderer::create(cfg);
    if (gpu) renderer->set_compute_target(nullptr);
    const Rect screen{0, 0, static_cast<float>(width), static_cast<float>(height)};
    std::vector<double> samples;
    const auto tiles_before = compute::submitted_tiles;
    for (int i = 0; i < 232; ++i) {
        const float value = (i % 2 == 0) ? 0.2f : 0.8f;
        renderer->begin_frame();
        renderer->draw_rect(screen, Color::black());
        renderer->draw_rect(screen, Color(0.1f, mode == 2 ? value : 0.2f, 0.3f, 0.5f));
        renderer->draw_rect(Rect{100, 100, 140, 140}, Color(mode == 1 ? value : 0.2f, 0.1f, 0.3f, 1));
        const auto start = std::chrono::steady_clock::now();
        renderer->end_frame();
        if (gpu) CHECK(renderer->present_computed_frame());
        const auto stop = std::chrono::steady_clock::now();
        if (i >= 31) samples.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
    }
    std::sort(samples.begin(), samples.end());
    std::printf("%u %s %s median_us=%.1f p95_us=%.1f dirty=%u submitted=%zu\n",
        width, gpu ? "compute" : "cpu", mode == 0 ? "static" : mode == 1 ? "local" : "full",
        samples[100], samples[190], renderer->get_last_frame_stats().dirty_tiles, compute::submitted_tiles - tiles_before);
}

// Time presentation preparation separately from recording and dirty tracking.
// Alternate colors so every tile changes, even while a translucent strip moves.
static void benchmark_compute_submission(bool moving, bool scroll) {
    RendererConfig cfg{};
    cfg.width = 3840;
    cfg.height = 2160;
    auto renderer = KerneTileRenderer::create(cfg);
    renderer->set_compute_target(nullptr);
    const float extra[] = {32, 160, 192, 192, 160, 160, 320, 192};
    std::vector<double> samples;
    size_t submitted = 0;
    for (uint32_t i = 0; i < 232; ++i) {
        const float x = moving ? static_cast<float>((i % 40) * 16) : 0;
        renderer->begin_frame();
        renderer->draw_rect({0, 0, 3840, 2160}, i % 2 ? Color::white() : Color::black());
        renderer->draw_rect({x, 0, x + 128, 2160}, Color(0.2f, 0.1f, 0.4f, 0.5f));
        renderer->end_frame();
        CHECK(renderer->get_last_dirty_tiles().size() == 32400);
        if (scroll) renderer->set_gpu_scroll_blit(0, 0, 3840, 2160, -4, extra, 2);
        const auto before = compute::submitted_tiles;
        const auto start = std::chrono::steady_clock::now();
        CHECK(renderer->present_computed_frame());
        const auto stop = std::chrono::steady_clock::now();
        submitted = compute::submitted_tiles - before;
        CHECK(submitted == (scroll && i != 0 ? 240 + 36 : 32400));
        if (i >= 31) samples.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
    }
    std::sort(samples.begin(), samples.end());
    std::printf("3840 submit %s %s median_us=%.1f p95_us=%.1f submitted=%zu\n",
        moving ? "moving" : "fixed", scroll ? "scroll-extra" : "full",
        samples[100], samples[190], submitted);
}

// Alternate two overlapping translucent areas. Each step changes exactly one area.
static void record_pending_frame(KerneTileRenderer& renderer, bool dense, uint32_t phase) {
    const float w = dense ? 1920.0f : 64.0f;
    const float h = dense ? 2160.0f : 64.0f;
    const bool left = phase % 4 == 1 || phase % 4 == 2;
    const bool right = phase % 4 >= 2;
    renderer.begin_frame();
    renderer.draw_rect(Rect{0, 0, 3840, 2160}, Color::black());
    renderer.draw_rect(Rect{0, 0, w, h}, Color(left ? 0.8f : 0.2f, 0.1f, 0.3f, 0.5f));
    renderer.draw_rect(Rect{w / 2, 0, w * 1.5f, h}, Color(0.1f, right ? 0.8f : 0.2f, 0.3f, 0.5f));
}

static void benchmark_pending_frames(bool dense, uint32_t frames) {
    RendererConfig cfg{};
    cfg.width = 3840;
    cfg.height = 2160;
    auto renderer = KerneTileRenderer::create(cfg);
    renderer->set_compute_target(nullptr);
    record_pending_frame(*renderer, dense, 0);
    renderer->end_frame();
    CHECK(renderer->present_computed_frame());
    using Clock = std::chrono::steady_clock;
    std::vector<double> samples;
    for (uint32_t i = 0; i < 232; ++i) {
        const auto before = compute::submitted_tiles;
        Clock::duration elapsed{};
        for (uint32_t j = 0; j < frames; ++j) {
            record_pending_frame(*renderer, dense, i * frames + j + 1);
            const auto start = Clock::now();
            renderer->end_frame();
            elapsed += Clock::now() - start;
            CHECK(renderer->get_last_dirty_tiles().size() == (dense ? 16200u : 16u));
        }
        const auto start = Clock::now();
        CHECK(renderer->present_computed_frame());
        elapsed += Clock::now() - start;
        CHECK(compute::submitted_tiles - before == (dense ? 24300u : 24u));
        if (i >= 31) samples.push_back(std::chrono::duration<double, std::micro>(elapsed).count());
    }
    std::sort(samples.begin(), samples.end());
    std::printf("3840 compute %s frames_per_submit=%u median_us=%.1f p95_us=%.1f\n",
        dense ? "dense" : "sparse", frames, samples[100], samples[190]);
}

int main(int argc, char** argv) {
    check_resource_recovery();
    check_pending_frames();
    check_pending_tile_words();
    check_compute_tile_reuse();
    check_scroll_masks();
    check_scroll_blit_backend_gate();
    check_binning_reuse();
    check_binning_count_limit();
    check_dirty_tracker();
    check_reused_bin_updates();
    if (argc > 1 && std::string_view(argv[1]) == "--bench") {
        compute::benchmark = true;
        for (uint32_t width : {1920u, 3840u})
            for (bool gpu : {false, true})
                for (int mode = 0; mode < 3; ++mode)
                    benchmark_frames(width, width * 9 / 16, gpu, mode);
        for (bool moving : {false, true})
            for (bool scroll : {false, true})
                benchmark_compute_submission(moving, scroll);
        for (bool dense : {false, true})
            for (uint32_t frames : {2u, 4u, 8u})
                benchmark_pending_frames(dense, frames);
    }
}
