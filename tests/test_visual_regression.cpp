#include "kernetile/renderer.hpp"
#include "kernetile/fx/vector_path.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#define KT_VR_CHECK(cond) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "VISUAL REGRESSION CHECK FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

namespace {

void write_ppm(const std::string& path, const uint8_t* rgba, uint32_t w, uint32_t h) {
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) return;
    ofs << "P6\n" << w << " " << h << "\n255\n";
    for (size_t i = 0; i < size_t(w) * h; ++i) {
        ofs.put(static_cast<char>(rgba[i * 4 + 0]));
        ofs.put(static_cast<char>(rgba[i * 4 + 1]));
        ofs.put(static_cast<char>(rgba[i * 4 + 2]));
    }
}

struct RegionStats {
    size_t non_bg_pixels{0};
    size_t aa_transition_pixels{0};
    double avg_luma_diff{0.0};
};

RegionStats inspect_region(const uint8_t* rgba, uint32_t w, uint32_t h,
                           uint32_t rx, uint32_t ry, uint32_t rw, uint32_t rh,
                           uint8_t bg_r, uint8_t bg_g, uint8_t bg_b) {
    RegionStats s{};
    double sum_diff = 0.0;
    const double bg_luma = 0.2126 * bg_r + 0.7152 * bg_g + 0.0722 * bg_b;
    const uint32_t x1 = std::min(w, rx + rw);
    const uint32_t y1 = std::min(h, ry + rh);
    for (uint32_t y = ry; y < y1; ++y) {
        for (uint32_t x = rx; x < x1; ++x) {
            const uint8_t* p = rgba + (size_t(y) * w + x) * 4u;
            const double luma = 0.2126 * p[0] + 0.7152 * p[1] + 0.0722 * p[2];
            const double diff = std::fabs(luma - bg_luma);
            if (diff > 8.0) {
                ++s.non_bg_pixels;
                sum_diff += diff;
                if (diff < 180.0) {
                    ++s.aa_transition_pixels;
                }
            }
        }
    }
    if (s.non_bg_pixels > 0) {
        s.avg_luma_diff = sum_diff / static_cast<double>(s.non_bg_pixels);
    }
    return s;
}

} // namespace

int main(int argc, char** argv) {
    using namespace kernetile;
    using namespace kernetile::math;

    constexpr uint32_t W = 512;
    constexpr uint32_t H = 256;

    RendererConfig cfg{};
    cfg.width = W;
    cfg.height = H;
    cfg.force_cpu_fallback = true;
    cfg.enable_font_gamma = true;
    cfg.enable_dithering = false;

    auto renderer = KerneTileRenderer::create(cfg);
    KT_VR_CHECK(renderer != nullptr);

    std::vector<uint8_t> fb(size_t(W) * H * 4u, 0);

    renderer->begin_frame();
    // 1. 左半深色主题背景 (#1B1E24) + 右半浅色主题背景 (#F6F8FA)
    renderer->draw_rect(Rect{0, 0, 256, 256}, Color{27.0f / 255.0f, 30.0f / 255.0f, 36.0f / 255.0f, 1.0f}, 0.0f, 0.0f);
    renderer->draw_rect(Rect{256, 0, 512, 256}, Color{246.0f / 255.0f, 248.0f / 255.0f, 250.0f / 255.0f, 1.0f}, 0.0f, 0.0f);

    // 2. 深色底白字 (锁死物理线性光混合，防止退化成发灰细字)
    renderer->draw_text_scaled("KerneTile Font AA", 16.0f, 20.0f, 16.0f, Color{1.0f, 1.0f, 1.0f, 1.0f}, 1.0f);
    renderer->draw_text_scaled("\xE5\x85\xB3\xE4\xBA\x8E KerneTile \xE6\xB8\x85\xE6\x99\xB0\xE5\xBA\xA6", 16.0f, 52.0f, 14.0f, Color{0.94f, 0.96f, 1.0f, 1.0f}, 1.0f);

    // 3. 浅色底深字
    renderer->draw_text_scaled("KerneTile Light AA", 272.0f, 20.0f, 16.0f, Color{0.10f, 0.12f, 0.16f, 1.0f}, 1.0f);
    renderer->draw_text_scaled("\xE6\xB5\x85\xE8\x89\xB2\xE6\xA8\xA1\xE5\xBC\x8F\xE6\x96\x87\xE5\xAD\x97\xE6\xB8\xB2\xE6\x9F\x93", 272.0f, 52.0f, 14.0f, Color{0.12f, 0.14f, 0.18f, 1.0f}, 1.0f);

    // 4. 通用 2D 贝塞尔矢量路径填充 + 描边
    fx::VectorPath curve;
    curve.move_to(24.0f, 180.0f);
    curve.cubic_to(80.0f, 100.0f, 160.0f, 240.0f, 230.0f, 140.0f);
    auto stroke_mask = curve.rasterize_stroke(3.0f, 1.0f);
    KT_VR_CHECK(stroke_mask.width > 100 && stroke_mask.height > 20);
    renderer->draw_alpha_mask(
        0x11223344ULL,
        Rect{static_cast<float>(stroke_mask.offset_x), static_cast<float>(stroke_mask.offset_y),
             static_cast<float>(stroke_mask.offset_x + static_cast<int32_t>(stroke_mask.width)),
             static_cast<float>(stroke_mask.offset_y + static_cast<int32_t>(stroke_mask.height))},
        stroke_mask.width, stroke_mask.height, stroke_mask.r8_alpha.data(),
        Color{0.35f, 0.78f, 1.0f, 1.0f});

    fx::VectorPath tri;
    tri.move_to(320.0f, 120.0f);
    tri.line_to(440.0f, 140.0f);
    tri.quad_to(380.0f, 230.0f, 300.0f, 210.0f);
    tri.close();
    auto fill_mask = tri.rasterize_fill(1.0f);
    KT_VR_CHECK(fill_mask.width > 80 && fill_mask.height > 60);
    renderer->draw_alpha_mask(
        0x55667788ULL,
        Rect{static_cast<float>(fill_mask.offset_x), static_cast<float>(fill_mask.offset_y),
             static_cast<float>(fill_mask.offset_x + static_cast<int32_t>(fill_mask.width)),
             static_cast<float>(fill_mask.offset_y + static_cast<int32_t>(fill_mask.height))},
        fill_mask.width, fill_mask.height, fill_mask.r8_alpha.data(),
        Color{0.18f, 0.45f, 0.92f, 1.0f});

    renderer->end_frame();
    renderer->render_to_rgba8(fb.data());

    // 可选导出 PPM 快照用于人工目检
    if (argc >= 3 && std::strcmp(argv[1], "--dump") == 0) {
        write_ppm(argv[2], fb.data(), W, H);
    }

    // 黄金不变量校验
    const auto dark_text = inspect_region(fb.data(), W, H, 10, 10, 236, 80, 27, 30, 36);
    const auto light_text = inspect_region(fb.data(), W, H, 266, 10, 236, 80, 246, 248, 250);
    const auto curve_stats = inspect_region(fb.data(), W, H, 16, 100, 224, 140, 27, 30, 36);
    const auto fill_stats = inspect_region(fb.data(), W, H, 290, 110, 170, 130, 246, 248, 250);

    std::cout << "[VisualRegression] dark_text: px=" << dark_text.non_bg_pixels
              << " aa=" << dark_text.aa_transition_pixels
              << " avg_diff=" << dark_text.avg_luma_diff << "\n";
    std::cout << "[VisualRegression] light_text: px=" << light_text.non_bg_pixels
              << " aa=" << light_text.aa_transition_pixels
              << " avg_diff=" << light_text.avg_luma_diff << "\n";
    std::cout << "[VisualRegression] vector_stroke: px=" << curve_stats.non_bg_pixels
              << " aa=" << curve_stats.aa_transition_pixels << "\n";
    std::cout << "[VisualRegression] vector_fill: px=" << fill_stats.non_bg_pixels
              << " aa=" << fill_stats.aa_transition_pixels << "\n";

    // 深色底白字在线性光混合下平均亮度差应饱满清晰 (> 90)，且存在丰富抗锯齿过渡像素
    KT_VR_CHECK(dark_text.non_bg_pixels > 200);
    KT_VR_CHECK(dark_text.aa_transition_pixels > 50);
    KT_VR_CHECK(dark_text.avg_luma_diff > 90.0);

    // 浅色底深字同样对比度充足且平滑抗锯齿
    KT_VR_CHECK(light_text.non_bg_pixels > 200);
    KT_VR_CHECK(light_text.aa_transition_pixels > 50);
    KT_VR_CHECK(light_text.avg_luma_diff > 85.0);

    // 贝塞尔矢量描边与填充像素及抗锯齿边缘验证
    KT_VR_CHECK(curve_stats.non_bg_pixels > 250 && curve_stats.aa_transition_pixels > 80);
    KT_VR_CHECK(fill_stats.non_bg_pixels > 2000 && fill_stats.aa_transition_pixels > 80);

    std::cout << "[TEST] test_visual_regression PASSED!" << std::endl;
    return 0;
}
