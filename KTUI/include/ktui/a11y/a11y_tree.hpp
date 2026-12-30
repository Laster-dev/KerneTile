#pragma once

#include "semantics.hpp"
#include <ktui/tree/render_box.hpp>
#include <ktui/tree/overlay.hpp>
#include <unordered_map>
#include <vector>

namespace ktui {

// 窗口级无障碍语义树 (仅在平台辅助技术激活时构建，平时零构建开销)
class A11yTree {
public:
    static constexpr uint32_t kRootId = 1u;

    void clear() {
        m_nodes.clear();
        m_id_to_index.clear();
        m_id_to_box.clear();
        m_box_to_id.clear();
        m_focused_id = 0u;
    }

    void forget_node(RenderBox* box) noexcept {
        if (!box) return;
        auto reverse = m_box_to_id.find(box);
        if (reverse == m_box_to_id.end()) return;
        const uint32_t id = reverse->second;
        m_box_to_id.erase(reverse);
        m_id_to_box.erase(id);
        if (m_focused_id == id) m_focused_id = 0u;

        // Keep snapshot indices stable until rebuild, but unlink this node now.
        auto index = m_id_to_index.find(id);
        if (index == m_id_to_index.end()) return;
        auto& node = m_nodes[index->second];
        if (auto* prev = lookup(node.prev_sibling_id)) prev->next_sibling_id = node.next_sibling_id;
        else if (auto* parent = lookup(node.parent_id)) parent->first_child_id = node.next_sibling_id;
        if (auto* next = lookup(node.next_sibling_id)) next->prev_sibling_id = node.prev_sibling_id;
        node.info.state |= A11yState_Hidden;
        m_id_to_index.erase(index);
        ++m_revision;
    }

    void rebuild(RenderBox* root_box,
                 const OverlayManager& overlays,
                 RenderBox* focused_box,
                 float titlebar_h,
                 Vec2 window_size,
                 const std::string& window_title) {
        clear();

        // 根节点 (Window)
        SemanticNode root_node{};
        root_node.id = kRootId;
        root_node.bounds_window = Rect::from_xywh(0.0f, 0.0f, window_size.x, window_size.y);
        root_node.info.role = A11yRole::Window;
        root_node.info.name = window_title;
        root_node.info.state = A11yState_Focusable;
        m_id_to_index[kRootId] = 0u;
        m_nodes.push_back(std::move(root_node));

        // 模态弹窗存在时仅暴露最顶层模态弹窗 (避免读屏器读到背景遮罩后的控件)
        if (RenderBox* modal = overlays.top_modal_content()) {
            collect_subtree(modal, kRootId, Vec2{0.0f, 0.0f}, focused_box);
        } else {
            if (root_box) {
                collect_subtree(root_box, kRootId, Vec2{0.0f, titlebar_h}, focused_box);
            }
            for (const auto& entry : overlays.entries()) {
                if (entry.content) {
                    collect_subtree(entry.content.get(), kRootId, Vec2{0.0f, 0.0f}, focused_box);
                }
            }
        }
        ++m_revision;
    }

    [[nodiscard]] const std::vector<SemanticNode>& nodes() const noexcept { return m_nodes; }
    [[nodiscard]] uint64_t revision() const noexcept { return m_revision; }
    [[nodiscard]] uint32_t focused_id() const noexcept { return m_focused_id; }

    [[nodiscard]] const SemanticNode* find_node(uint32_t id) const noexcept {
        auto it = m_id_to_index.find(id);
        if (it == m_id_to_index.end() || it->second >= m_nodes.size()) return nullptr;
        return &m_nodes[it->second];
    }

    [[nodiscard]] RenderBox* find_box(uint32_t id) const noexcept {
        auto it = m_id_to_box.find(id);
        return (it != m_id_to_box.end()) ? it->second.get() : nullptr;
    }

    [[nodiscard]] uint32_t hit_test(PointF win_pt) const noexcept {
        // 逆序遍历（后绘制的在最顶层），返回最深包含该点的语义节点
        for (size_t i = m_nodes.size(); i > 1; --i) {
            const auto& n = m_nodes[i - 1];
            if ((n.info.state & A11yState_Hidden) == 0 && n.bounds_window.contains(win_pt)) {
                return n.id;
            }
        }
        return m_nodes.empty() ? 0u : kRootId;
    }

private:
    SemanticNode* lookup(uint32_t id) noexcept {
        auto it = m_id_to_index.find(id);
        return it == m_id_to_index.end() ? nullptr : &m_nodes[it->second];
    }

    void link_child(uint32_t parent_id, uint32_t child_id) {
        auto pit = m_id_to_index.find(parent_id);
        auto cit = m_id_to_index.find(child_id);
        if (pit == m_id_to_index.end() || cit == m_id_to_index.end()) return;
        SemanticNode& parent = m_nodes[pit->second];
        SemanticNode& child = m_nodes[cit->second];
        child.parent_id = parent_id;
        if (parent.first_child_id == 0u) {
            parent.first_child_id = child_id;
        } else {
            uint32_t cur = parent.first_child_id;
            while (true) {
                auto it = m_id_to_index.find(cur);
                if (it == m_id_to_index.end()) break;
                if (m_nodes[it->second].next_sibling_id == 0u) {
                    m_nodes[it->second].next_sibling_id = child_id;
                    child.prev_sibling_id = cur;
                    break;
                }
                cur = m_nodes[it->second].next_sibling_id;
            }
        }
    }

    void collect_subtree(RenderNode* node, uint32_t parent_semantic_id, Vec2 origin_offset, RenderBox* focused_box) {
        if (!node) return;
        RenderBox* box = node->as_render_box();
        uint32_t next_parent_id = parent_semantic_id;

        if (box) {
            if (const auto* ov = box->a11y_overrides_if_any(); ov && ov->hidden) {
                return;
            }
            const Vec2 sz = box->size();
            if (sz.x <= 0.0f || sz.y <= 0.0f) {
                return;
            }

            SemanticInfo info{};
            box->describe_semantics(info);
            if (const auto* ov = box->a11y_overrides_if_any()) {
                if (ov->has_role) info.role = ov->role;
                if (!ov->name.empty()) info.name = ov->name;
                if (!ov->description.empty()) info.description = ov->description;
            }
            if (box->is_focusable && !box->is_focus_disabled()) {
                info.state |= A11yState_Focusable;
            }
            if (box == focused_box) {
                info.state |= A11yState_Focused;
            }

            const bool emit = (info.role != A11yRole::None) || box->is_focusable || !info.name.empty();
            if (emit) {
                if (info.role == A11yRole::None) {
                    info.role = box->as_text_input_client() ? A11yRole::TextField : A11yRole::Group;
                }
                const uint32_t id = box->a11y_id();
                const Vec2 g = box->global_offset();
                SemanticNode sn{};
                sn.id = id;
                sn.bounds_window = Rect::from_xywh(g.x + origin_offset.x, g.y + origin_offset.y, sz.x, sz.y);
                sn.info = std::move(info);

                const size_t idx = m_nodes.size();
                m_nodes.push_back(std::move(sn));
                m_id_to_index[id] = idx;
                m_id_to_box[id] = box;
                m_box_to_id[box] = id;
                link_child(parent_semantic_id, id);

                if (box == focused_box) {
                    m_focused_id = id;
                }
                next_parent_id = id;
            }
        }

        for (RenderNode* child = node->first_child(); child != nullptr; child = child->next_sibling()) {
            collect_subtree(child, next_parent_id, origin_offset, focused_box);
        }
    }

    std::vector<SemanticNode> m_nodes;
    std::unordered_map<uint32_t, size_t> m_id_to_index;
    std::unordered_map<uint32_t, MountedBoxRef<>> m_id_to_box;
    std::unordered_map<RenderBox*, uint32_t> m_box_to_id;
    uint32_t m_focused_id{0u};
    uint64_t m_revision{0u};
};

} // namespace ktui
