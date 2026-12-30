#include <kernetile/renderer.hpp>
#include <emscripten.h>

using namespace kernetile;

namespace {
std::unique_ptr<KerneTileRenderer> renderer;
}

extern "C" {
EMSCRIPTEN_KEEPALIVE void start_test(int prewarm) {
    RendererConfig config{};
    config.width = 103;
    config.height = 67;
    config.atlas_size = config.color_atlas_size = 256;
    config.enable_dithering = false;
    auto* window = reinterpret_cast<void*>(1);
    if (prewarm) KerneTileRenderer::prewarm_gpu_async(window);
    renderer = KerneTileRenderer::create(config);
    renderer->set_compute_target(window);
}

EMSCRIPTEN_KEEPALIVE int gpu_ready() {
    return renderer->compute_ready();
}

EMSCRIPTEN_KEEPALIVE int draw_test(int blur, int change, int resize) {
    if (resize) renderer->resize(99, 65);
    renderer->begin_frame();
    renderer->draw_rect({0, 0, 103, 67}, {1, 0, 0, 1});
    renderer->draw_rect({51, 0, 103, 67}, {0, 0, 1, 1});
    if (blur) renderer->draw_backdrop_blur({12, 0, 92, 67}, {0.5f, 0.5f, 0.5f, 0.12f}, 0);
    renderer->draw_rect({20, 10, 31, 20}, {0, 1, 0, 1});
    const uint8_t mask[] = {255, 255, 255, 255};
    const uint8_t image[] = {255, 255, 0, 255, 255, 255, 0, 255,
                             255, 255, 0, 255, 255, 255, 0, 255};
    renderer->draw_alpha_mask(1, {14, 42, 29, 57}, 2, 2, mask, {0, 1, 1, 1});
    renderer->draw_image(2, {63, 42, 78, 57}, 2, 2, image);
    if (change) renderer->draw_rect({1, 1, 9, 9}, {0, 1, 0, 1});
    renderer->end_frame();
    if (!renderer->present_computed_frame(true)) return -1;
    return static_cast<int>(renderer->get_last_frame_stats().dirty_tiles);
}

EMSCRIPTEN_KEEPALIVE int present_again() {
    return renderer->present_computed_frame(true);
}

EMSCRIPTEN_KEEPALIVE void stop_test() {
    renderer.reset();
}
}
