#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace kernetile::fx {

enum class FillRule : uint8_t {
    NonZero = 0,
    EvenOdd = 1
};

enum class LineCap : uint8_t {
    Butt = 0,
    Round = 1,
    Square = 2
};

enum class LineJoin : uint8_t {
    Miter = 0,
    Round = 1,
    Bevel = 2
};

struct PathRasterMask {
    int32_t offset_x{0};
    int32_t offset_y{0};
    uint32_t width{0};
    uint32_t height{0};
    std::vector<uint8_t> r8_alpha;
};

// 通用 2D 矢量路径构建与 4x4 超采样解析扫描线光栅化器 (零外部依赖，跨平台 CPU/GPU 通用)
class VectorPath {
public:
    struct Pt {
        float x{0.0f};
        float y{0.0f};
    };

    void clear() noexcept {
        m_subpaths.clear();
        m_hash = 0xcbf29ce484222325ULL;
    }

    [[nodiscard]] bool empty() const noexcept { return m_subpaths.empty(); }
    [[nodiscard]] uint64_t content_hash() const noexcept { return m_hash; }

    void move_to(float x, float y) {
        m_subpaths.push_back(SubPath{{Pt{x, y}}, false});
        mix_f(1.0f); mix_f(x); mix_f(y);
    }

    void line_to(float x, float y) {
        if (m_subpaths.empty()) {
            move_to(x, y);
            return;
        }
        m_subpaths.back().pts.push_back(Pt{x, y});
        mix_f(2.0f); mix_f(x); mix_f(y);
    }

    // 二次贝塞尔曲线自适应细分扁平化
    void quad_to(float cx, float cy, float x, float y, float tol = 0.25f) {
        if (m_subpaths.empty()) {
            move_to(x, y);
            return;
        }
        const Pt p0 = m_subpaths.back().pts.back();
        flatten_quad(p0, Pt{cx, cy}, Pt{x, y}, tol, 0);
        mix_f(3.0f); mix_f(cx); mix_f(cy); mix_f(x); mix_f(y);
    }

    // 三次贝塞尔曲线自适应细分扁平化
    void cubic_to(float c1x, float c1y, float c2x, float c2y, float x, float y, float tol = 0.25f) {
        if (m_subpaths.empty()) {
            move_to(x, y);
            return;
        }
        const Pt p0 = m_subpaths.back().pts.back();
        flatten_cubic(p0, Pt{c1x, c1y}, Pt{c2x, c2y}, Pt{x, y}, tol, 0);
        mix_f(4.0f); mix_f(c1x); mix_f(c1y); mix_f(c2x); mix_f(c2y); mix_f(x); mix_f(y);
    }

    void close() {
        if (!m_subpaths.empty()) {
            m_subpaths.back().closed = true;
            mix_f(5.0f);
        }
    }

    // 将路径按指定缩放倍数光栅化为 4x4 超采样 R8 Alpha 蒙版 (支持 NonZero / EvenOdd 填充)
    [[nodiscard]] PathRasterMask rasterize_fill(float scale = 1.0f, FillRule rule = FillRule::NonZero) const {
        PathRasterMask out{};
        if (m_subpaths.empty() || !(scale > 0.0f)) return out;

        struct Edge {
            float x0, y0, x1, y1;
            int dir;
        };
        std::vector<Edge> edges;
        float min_x = 1e30f, min_y = 1e30f, max_x = -1e30f, max_y = -1e30f;

        auto push_edge = [&](Pt a, Pt b) {
            a.x *= scale; a.y *= scale;
            b.x *= scale; b.y *= scale;
            min_x = std::min({min_x, a.x, b.x});
            min_y = std::min({min_y, a.y, b.y});
            max_x = std::max({max_x, a.x, b.x});
            max_y = std::max({max_y, a.y, b.y});
            if (std::fabs(b.y - a.y) < 1e-6f) return;
            if (a.y < b.y) {
                edges.push_back(Edge{a.x, a.y, b.x, b.y, 1});
            } else {
                edges.push_back(Edge{b.x, b.y, a.x, a.y, -1});
            }
        };

        for (const auto& sp : m_subpaths) {
            if (sp.pts.size() < 2) continue;
            for (size_t i = 1; i < sp.pts.size(); ++i) {
                push_edge(sp.pts[i - 1], sp.pts[i]);
            }
            if (sp.pts.size() >= 3) {
                push_edge(sp.pts.back(), sp.pts.front());
            }
        }
        if (edges.empty()) return out;

        const int32_t ix0 = static_cast<int32_t>(std::floor(min_x)) - 1;
        const int32_t iy0 = static_cast<int32_t>(std::floor(min_y)) - 1;
        const int32_t ix1 = static_cast<int32_t>(std::ceil(max_x)) + 1;
        const int32_t iy1 = static_cast<int32_t>(std::ceil(max_y)) + 1;
        const int32_t w = ix1 - ix0;
        const int32_t h = iy1 - iy0;
        if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return out;

        out.offset_x = ix0;
        out.offset_y = iy0;
        out.width = static_cast<uint32_t>(w);
        out.height = static_cast<uint32_t>(h);
        out.r8_alpha.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

        // 4x 垂直子扫描线 + 4x 水平子像素覆盖率统计 (16 级平滑抗锯齿，零锯齿毛边)
        constexpr int kSub = 4;
        std::vector<std::pair<float, int>> xings;
        xings.reserve(32);
        std::vector<uint8_t> row_acc(static_cast<size_t>(w), 0);

        for (int32_t py = 0; py < h; ++py) {
            uint8_t* row_dst = out.r8_alpha.data() + static_cast<size_t>(py) * static_cast<size_t>(w);
            std::fill(row_acc.begin(), row_acc.end(), static_cast<uint8_t>(0));
            for (int sy = 0; sy < kSub; ++sy) {
                const float scan_y = static_cast<float>(iy0 + py) + (static_cast<float>(sy) + 0.5f) / static_cast<float>(kSub);
                xings.clear();
                for (const auto& e : edges) {
                    if (scan_y >= e.y0 && scan_y < e.y1) {
                        const float t = (scan_y - e.y0) / (e.y1 - e.y0);
                        xings.emplace_back(e.x0 + t * (e.x1 - e.x0), e.dir);
                    }
                }
                if (xings.empty()) continue;
                std::sort(xings.begin(), xings.end(),
                          [](const auto& a, const auto& b) { return a.first < b.first; });

                int winding = 0;
                for (size_t i = 0; i + 1 < xings.size(); ++i) {
                    winding += xings[i].second;
                    const bool inside = (rule == FillRule::EvenOdd) ? ((winding & 1) != 0) : (winding != 0);
                    if (!inside) continue;
                    const float x_start = xings[i].first - static_cast<float>(ix0);
                    const float x_end = xings[i + 1].first - static_cast<float>(ix0);
                    if (x_end <= 0.0f || x_start >= static_cast<float>(w)) continue;
                    const int32_t c0 = std::max<int32_t>(0, static_cast<int32_t>(std::floor(x_start)));
                    const int32_t c1 = std::min<int32_t>(w - 1, static_cast<int32_t>(std::floor(x_end)));
                    for (int32_t px = c0; px <= c1; ++px) {
                        const float ov = std::clamp(std::min(x_end, static_cast<float>(px + 1)) -
                                                    std::max(x_start, static_cast<float>(px)), 0.0f, 1.0f);
                        row_acc[static_cast<size_t>(px)] = static_cast<uint8_t>(
                            std::min<int>(255, static_cast<int>(row_acc[static_cast<size_t>(px)]) +
                                               static_cast<int>(std::lround(ov * (255.0f / static_cast<float>(kSub))))));
                    }
                }
            }
            std::copy(row_acc.begin(), row_acc.end(), row_dst);
        }
        return out;
    }

    // 路径描边光栅化 (基于解析胶囊距离场 SDF，支持任意折线/贝塞尔曲线与圆角端点/连接，零尖刺伪影)
    [[nodiscard]] PathRasterMask rasterize_stroke(float stroke_width, float scale = 1.0f,
                                                  LineCap cap = LineCap::Round,
                                                  LineJoin join = LineJoin::Round) const {
        (void)cap; (void)join;
        PathRasterMask out{};
        if (m_subpaths.empty() || !(stroke_width > 0.0f) || !(scale > 0.0f)) return out;

        struct Seg { float x0, y0, x1, y1, dx, dy, inv_len2; };
        std::vector<Seg> segs;
        float min_x = 1e30f, min_y = 1e30f, max_x = -1e30f, max_y = -1e30f;

        auto push_seg = [&](Pt a, Pt b) {
            a.x *= scale; a.y *= scale;
            b.x *= scale; b.y *= scale;
            min_x = std::min({min_x, a.x, b.x});
            min_y = std::min({min_y, a.y, b.y});
            max_x = std::max({max_x, a.x, b.x});
            max_y = std::max({max_y, a.y, b.y});
            const float dx = b.x - a.x;
            const float dy = b.y - a.y;
            const float len2 = dx * dx + dy * dy;
            segs.push_back(Seg{a.x, a.y, b.x, b.y, dx, dy, len2 > 1e-8f ? (1.0f / len2) : 0.0f});
        };

        for (const auto& sp : m_subpaths) {
            if (sp.pts.size() < 2) continue;
            for (size_t i = 1; i < sp.pts.size(); ++i) {
                push_seg(sp.pts[i - 1], sp.pts[i]);
            }
            if (sp.closed && sp.pts.size() >= 3) {
                push_seg(sp.pts.back(), sp.pts.front());
            }
        }
        if (segs.empty()) return out;

        const float half_w = std::max(0.5f, stroke_width * scale * 0.5f);
        const int32_t pad = static_cast<int32_t>(std::ceil(half_w)) + 2;
        const int32_t ix0 = static_cast<int32_t>(std::floor(min_x)) - pad;
        const int32_t iy0 = static_cast<int32_t>(std::floor(min_y)) - pad;
        const int32_t ix1 = static_cast<int32_t>(std::ceil(max_x)) + pad;
        const int32_t iy1 = static_cast<int32_t>(std::ceil(max_y)) + pad;
        const int32_t w = ix1 - ix0;
        const int32_t h = iy1 - iy0;
        if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return out;

        out.offset_x = ix0;
        out.offset_y = iy0;
        out.width = static_cast<uint32_t>(w);
        out.height = static_cast<uint32_t>(h);
        out.r8_alpha.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

        const float max_dist = half_w + 1.0f;
        const float max_dist_sq = max_dist * max_dist;
        for (const auto& s : segs) {
            const int32_t sx0 = std::max<int32_t>(0, static_cast<int32_t>(std::floor(std::min(s.x0, s.x1) - max_dist)) - ix0);
            const int32_t sx1 = std::min<int32_t>(w - 1, static_cast<int32_t>(std::ceil(std::max(s.x0, s.x1) + max_dist)) - ix0);
            const int32_t sy0 = std::max<int32_t>(0, static_cast<int32_t>(std::floor(std::min(s.y0, s.y1) - max_dist)) - iy0);
            const int32_t sy1 = std::min<int32_t>(h - 1, static_cast<int32_t>(std::ceil(std::max(s.y0, s.y1) + max_dist)) - iy0);
            for (int32_t py = sy0; py <= sy1; ++py) {
                const float cy = static_cast<float>(iy0 + py) + 0.5f;
                uint8_t* row = out.r8_alpha.data() + static_cast<size_t>(py) * static_cast<size_t>(w);
                for (int32_t px = sx0; px <= sx1; ++px) {
                    const float cx = static_cast<float>(ix0 + px) + 0.5f;
                    const float rx = cx - s.x0;
                    const float ry = cy - s.y0;
                    const float t = (s.inv_len2 > 0.0f) ? std::clamp((rx * s.dx + ry * s.dy) * s.inv_len2, 0.0f, 1.0f) : 0.0f;
                    const float ex = rx - s.dx * t;
                    const float ey = ry - s.dy * t;
                    const float d2 = ex * ex + ey * ey;
                    if (d2 < max_dist_sq) {
                        const float dist = std::sqrt(d2) - half_w;
                        const float cov = std::clamp(0.5f - dist, 0.0f, 1.0f);
                        const uint8_t a = static_cast<uint8_t>(std::lround(cov * 255.0f));
                        if (a > row[px]) row[px] = a;
                    }
                }
            }
        }
        return out;
    }

private:
    struct SubPath {
        std::vector<Pt> pts;
        bool closed{false};
    };

    void mix_f(float v) noexcept {
        uint32_t bits = 0;
        static_assert(sizeof(bits) == sizeof(v));
        std::memcpy(&bits, &v, sizeof(bits));
        m_hash ^= bits;
        m_hash *= 0x100000001b3ULL;
    }

    void flatten_quad(Pt p0, Pt p1, Pt p2, float tol, int depth) {
        const float mx = (p0.x + 2.0f * p1.x + p2.x) * 0.25f;
        const float my = (p0.y + 2.0f * p1.y + p2.y) * 0.25f;
        const float lx = (p0.x + p2.x) * 0.5f;
        const float ly = (p0.y + p2.y) * 0.5f;
        const float dx = mx - lx;
        const float dy = my - ly;
        if (depth >= 8 || (dx * dx + dy * dy) <= tol * tol) {
            m_subpaths.back().pts.push_back(p2);
            return;
        }
        const Pt p01{(p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f};
        const Pt p12{(p1.x + p2.x) * 0.5f, (p1.y + p2.y) * 0.5f};
        const Pt p012{(p01.x + p12.x) * 0.5f, (p01.y + p12.y) * 0.5f};
        flatten_quad(p0, p01, p012, tol, depth + 1);
        flatten_quad(p012, p12, p2, tol, depth + 1);
    }

    void flatten_cubic(Pt p0, Pt p1, Pt p2, Pt p3, float tol, int depth) {
        const float dx = p3.x - p0.x;
        const float dy = p3.y - p0.y;
        const float d2 = std::fabs((p1.x - p3.x) * dy - (p1.y - p3.y) * dx);
        const float d3 = std::fabs((p2.x - p3.x) * dy - (p2.y - p3.y) * dx);
        if (depth >= 8 || ((d2 + d3) * (d2 + d3) <= tol * tol * (dx * dx + dy * dy + 1e-6f))) {
            m_subpaths.back().pts.push_back(p3);
            return;
        }
        const Pt p01{(p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f};
        const Pt p12{(p1.x + p2.x) * 0.5f, (p1.y + p2.y) * 0.5f};
        const Pt p23{(p2.x + p3.x) * 0.5f, (p2.y + p3.y) * 0.5f};
        const Pt p012{(p01.x + p12.x) * 0.5f, (p01.y + p12.y) * 0.5f};
        const Pt p123{(p12.x + p23.x) * 0.5f, (p12.y + p23.y) * 0.5f};
        const Pt p0123{(p012.x + p123.x) * 0.5f, (p012.y + p123.y) * 0.5f};
        flatten_cubic(p0, p01, p012, p0123, tol, depth + 1);
        flatten_cubic(p0123, p123, p23, p3, tol, depth + 1);
    }

    std::vector<SubPath> m_subpaths;
    uint64_t m_hash{0xcbf29ce484222325ULL};
};

} // namespace kernetile::fx
