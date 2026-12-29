#pragma once

#include "deferred_unmount.hpp"
#include "render_box.hpp"
#include <algorithm>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace ktui {

// 节点标识 Key (用于列表增量调和优化)
struct WidgetKey {
    std::string value;

    bool operator==(const WidgetKey&) const noexcept = default;
};

// 增量调和器 (Reconciler - O(N) Keyed Diff 与原地零重挂快路径，兼容原始指针与 shared_ptr 所有权)
class Reconciler {
public:
    using ChildSpan = std::span<const std::shared_ptr<RenderBox>>;

    static void sync_child_order(RenderNode& parent, const std::vector<std::shared_ptr<RenderBox>>& boxes) {
        sync_child_order(parent, boxes, {});
    }

    // Keep the old owners alive until nodes outside the new order are detached.
    static void sync_child_order(RenderNode& parent, ChildSpan boxes, ChildSpan previous,
                                 RenderNode* header = nullptr) {
        RenderNode* cursor = parent.first_child();
        if (header) {
            if (header != cursor) parent.move_child_before(header, cursor);
            cursor = header->next_sibling();
        }
        for (const auto& box : boxes) {
            if (!box) continue;
            if (box.get() == cursor) {
                cursor = cursor->next_sibling();
            } else if (box->parent() == &parent) {
                parent.move_child_before(box.get(), cursor);
            } else {
                parent.insert_before(box.get(), cursor);
            }
        }
        while (cursor) {
            RenderNode* removed = cursor;
            cursor = cursor->next_sibling();
            parent.remove_child(removed);
        }
        auto& queue = DeferredUnmountQueue::global();
        if (queue.is_dispatching()) {
            for (const auto& old : previous) {
                if (old && old->parent() != &parent) queue.defer(old);
            }
        }
    }

    static void replace_children(RenderNode& parent, std::vector<std::shared_ptr<RenderBox>>& storage,
                                 std::vector<std::shared_ptr<RenderBox>> next, RenderNode* header = nullptr) {
        sync_child_order(parent, next, storage, header);
        storage = std::move(next);
    }

    struct DefaultRawDeleter {
        void operator()(RenderNode* node) const noexcept {
            DeferredUnmountQueue::global().defer_raw(node);
        }
    };

    // 按位置索引同步子节点列表 (可选自定义 destroy_fn，托管所有权时可传入空操作避免 Double Free)
    template <typename ItemSpec, typename FactoryFn, typename UpdaterFn, typename DestroyFn = DefaultRawDeleter>
    static void sync_children(RenderNode* parent,
                              const std::vector<ItemSpec>& new_specs,
                              FactoryFn&& create_fn,
                              UpdaterFn&& update_fn,
                              DestroyFn&& destroy_fn = DestroyFn{}) {
        if (!parent) return;

        RenderNode* current_child = parent->first_child();
        size_t new_count = new_specs.size();

        for (size_t i = 0; i < new_count; ++i) {
            const auto& spec = new_specs[i];

            if (current_child != nullptr) {
                RenderNode* next = current_child->next_sibling();
                update_fn(current_child, spec);
                current_child = next;
            } else {
                RenderNode* new_node = create_fn(spec);
                if (new_node) {
                    parent->append_child(new_node);
                }
            }
        }

        while (current_child != nullptr) {
            RenderNode* to_remove = current_child;
            current_child = current_child->next_sibling();
            parent->remove_child(to_remove);
            destroy_fn(to_remove);
        }
    }

    // 基于 WidgetKey 的 O(N) 稳定增量调和：
    // - 快路径：若新旧 Key 序列完全一致，则 100% 原地更新，零 remove_child / append_child，绝不误触 on_unmounted / on_mounted
    // - 通用路径：O(N) 哈希索引复用既有节点并保持状态，仅重排变化区间，未复用节点自动安全释放
    template <typename ItemSpec, typename KeyFn, typename FactoryFn, typename UpdaterFn>
    static void sync_owned_children_keyed(RenderNode* parent,
                                          std::vector<std::shared_ptr<RenderBox>>& owned_storage,
                                          std::vector<std::string>& owned_keys,
                                          const std::vector<ItemSpec>& new_specs,
                                          KeyFn&& key_fn,
                                          FactoryFn&& create_fn,
                                          UpdaterFn&& update_fn) {
        if (!parent) return;

        const size_t old_count = std::min(owned_storage.size(), owned_keys.size());
        const size_t new_count = new_specs.size();

        // 1. 先计算新 Key 列表，检查是否命中 O(N) 原地零重挂快路径
        std::vector<std::string> next_keys;
        next_keys.reserve(new_count);
        bool same_order = (old_count == new_count);
        for (size_t i = 0; i < new_count; ++i) {
            next_keys.push_back(key_fn(new_specs[i]));
            if (same_order && (next_keys[i] != owned_keys[i] || !owned_storage[i])) {
                same_order = false;
            }
        }

        if (same_order) {
            for (size_t i = 0; i < new_count; ++i) {
                update_fn(owned_storage[i].get(), new_specs[i]);
            }
            return;
        }

        // 2. O(N) 哈希表索引旧节点
        std::unordered_map<std::string, std::shared_ptr<RenderBox>> old_index;
        old_index.reserve(old_count);
        for (size_t i = 0; i < old_count; ++i) {
            if (owned_storage[i]) {
                old_index.emplace(std::move(owned_keys[i]), owned_storage[i]);
            }
        }

        std::vector<std::shared_ptr<RenderBox>> next_storage;
        next_storage.reserve(new_count);
        size_t kept = 0;

        for (size_t i = 0; i < new_count; ++i) {
            std::shared_ptr<RenderBox> node;
            if (auto it = old_index.find(next_keys[i]); it != old_index.end()) {
                node = std::move(it->second);
                old_index.erase(it);
                update_fn(node.get(), new_specs[i]);
            } else {
                node = create_fn(new_specs[i]);
            }
            if (node) {
                if (kept != i) next_keys[kept] = std::move(next_keys[i]);
                ++kept;
                next_storage.push_back(std::move(node));
            }
        }

        next_keys.resize(kept);
        replace_children(*parent, owned_storage, std::move(next_storage));
        owned_keys = std::move(next_keys);
    }
};

} // namespace ktui
