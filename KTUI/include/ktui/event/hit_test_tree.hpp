#pragma once

#include <ktui/pal/platform_types.hpp>
#include <cstdint>
#include <vector>

namespace ktui {

class RenderBox;

// 对齐 Flutter HitTestBehavior：控制命中测试穿透与阻断语义
enum class HitTestBehavior : uint8_t {
    DeferToChild = 0, // 默认：仅当子节点命中或自身作为交互节点命中时进入路径
    Opaque = 1,       // 即使没有子节点命中，只要在自身包围盒内也拦截命中（阻断后方节点）
    Translucent = 2   // 自身入栈接收事件，但允许背后同区域兄弟节点也参与命中
};

// 单个命中记录
struct HitTestEntry {
    RenderBox* target{nullptr};
    PointF local_position{0.0f, 0.0f};
    Vec2 viewport_offset{0.0f, 0.0f}; // 从事件坐标空间到 target->global_offset() 坐标空间的补偿 (Overlay 为 {0, tb_h})
};

// 命中测试收集路径 (Hit Test Result Path，从最深层叶子目标到根节点排序)
class HitTestResult {
public:
    HitTestResult() = default;

    void add(RenderBox* target, PointF local_pos) {
        m_path.push_back({target, local_pos});
    }

    [[nodiscard]] const std::vector<HitTestEntry>& path() const noexcept {
        return m_path;
    }

    [[nodiscard]] std::vector<HitTestEntry>& path() noexcept {
        return m_path;
    }

    [[nodiscard]] bool is_empty() const noexcept {
        return m_path.empty();
    }

    [[nodiscard]] size_t size() const noexcept {
        return m_path.size();
    }

    void clear() noexcept {
        m_path.clear();
    }

    [[nodiscard]] RenderBox* first_target() const noexcept {
        return m_path.empty() ? nullptr : m_path.front().target;
    }

    [[nodiscard]] RenderBox* last_target() const noexcept {
        return m_path.empty() ? nullptr : m_path.back().target;
    }

private:
    std::vector<HitTestEntry> m_path;
};

} // namespace ktui
