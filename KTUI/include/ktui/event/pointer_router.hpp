#pragma once

#include <ktui/core/fn.hpp>
#include <ktui/event/event_types.hpp>
#include <algorithm>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace ktui {

// ==============================================================================
// Flutter 对齐的 PointerRouter
// 按 pointer_id 为各个 GestureRecognizer 维护直达路由，避免 PointerMove/Up 重跑全树遍历，
// 并安全处理回调执行期间的动态增删与多指并发隔离。
// ==============================================================================
class PointerRouter {
public:
    using RouteId = uint64_t;
    using RouteCallback = Fn<void(const PointerEvent&)>;

    RouteId add_route(uint32_t pointer_id, RouteCallback cb,
                      std::optional<PointF> local_origin = std::nullopt) {
        if (!cb) return 0;
        const RouteId id = m_next_id++;
        m_routes[pointer_id].push_back({
            id,
            std::move(cb),
            local_origin.value_or(PointF{0.0f, 0.0f}),
            local_origin.has_value()
        });
        return id;
    }

    void remove_route(uint32_t pointer_id, RouteId id) {
        if (id == 0) return;
        auto it = m_routes.find(pointer_id);
        if (it == m_routes.end()) return;
        auto& list = it->second;
        for (auto lit = list.begin(); lit != list.end(); ++lit) {
            if (lit->id == id) {
                list.erase(lit);
                break;
            }
        }
        if (list.empty()) {
            m_routes.erase(it);
        }
    }

    RouteId add_global_route(RouteCallback cb) {
        if (!cb) return 0;
        const RouteId id = m_next_id++;
        m_global_routes.push_back({id, std::move(cb)});
        return id;
    }

    void remove_global_route(RouteId id) {
        if (id == 0) return;
        for (auto it = m_global_routes.begin(); it != m_global_routes.end(); ++it) {
            if (it->id == id) {
                m_global_routes.erase(it);
                return;
            }
        }
    }

    void route(const PointerEvent& event) {
        if (auto it = m_routes.find(event.pointer); it != m_routes.end() && !it->second.empty()) {
            // 拷贝当前路由快照，防止回调内部 accept/reject 触发 remove_route 导致迭代器失效
            std::vector<Entry> snapshot = it->second;
            for (const auto& entry : snapshot) {
                if (is_route_still_active(event.pointer, entry.id) && entry.callback) {
                    if (entry.has_origin) {
                        const PointerEvent local_ev = event.transformed(event.position - entry.local_origin);
                        entry.callback(local_ev);
                    } else {
                        entry.callback(event);
                    }
                }
            }
        }
        if (!m_global_routes.empty()) {
            std::vector<Entry> global_snapshot = m_global_routes;
            for (const auto& entry : global_snapshot) {
                if (is_global_still_active(entry.id) && entry.callback) {
                    entry.callback(event);
                }
            }
        }
    }

    void clear_pointer(uint32_t pointer_id) {
        m_routes.erase(pointer_id);
    }

    void clear() {
        m_routes.clear();
        m_global_routes.clear();
    }

private:
    struct Entry {
        RouteId id{0};
        RouteCallback callback;
        PointF local_origin{0.0f, 0.0f};
        bool has_origin{false};
    };

    [[nodiscard]] bool is_route_still_active(uint32_t pointer_id, RouteId id) const noexcept {
        auto it = m_routes.find(pointer_id);
        if (it == m_routes.end()) return false;
        for (const auto& e : it->second) {
            if (e.id == id) return true;
        }
        return false;
    }

    [[nodiscard]] bool is_global_still_active(RouteId id) const noexcept {
        for (const auto& e : m_global_routes) {
            if (e.id == id) return true;
        }
        return false;
    }

    RouteId m_next_id{1};
    std::unordered_map<uint32_t, std::vector<Entry>> m_routes;
    std::vector<Entry> m_global_routes;
};

} // namespace ktui
