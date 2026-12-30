#include <ktui/app/ui_inspector.hpp>

#if KTUI_INSPECTOR_ACTIVE

#include <ktui/ktui.hpp>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace ktui {

struct DevToolsWindowHost {
    std::shared_ptr<Window> win;
    WindowRef target_ref;

    // 响应式属性（直接驱动声明式 KTUI 控件更新）
    Property<std::string> fps_text{"-- FPS"};
    Property<std::string> perf_summary{"等待帧统计..."};
    Property<std::string> dirty_summary{"脏瓦片: 0 / 0 (100.0% 剔除)"};
    Property<std::string> pick_btn_text{"拾取元素 (Pick)"};
    Property<bool> show_dirty_tiles{true};
    Property<std::string> selected_id{""};
    Property<std::string> node_title{"未选中控件（点击树节点或点击“拾取元素”）"};
    Property<std::string> node_geom{"位置: -  |  尺寸: -"};
    Property<std::string> node_constraints{"约束: -"};

    std::unordered_map<std::string, MountedBoxRef<>> id_to_node;
    std::weak_ptr<RenderTreeView> tree_view_ref;
    std::chrono::steady_clock::time_point last_sync{};

    static std::string node_id_str(const RenderBox* box) {
        return std::to_string(box->a11y_id()) + ":" + std::to_string(box->mount_generation());
    }

    static void format_dim(char* buf, size_t buf_size, float v) noexcept {
        if (!std::isfinite(v) || v >= 1e20f) {
            std::snprintf(buf, buf_size, "inf");
        } else {
            std::snprintf(buf, buf_size, "%.0f", static_cast<double>(v));
        }
    }

    TreeViewNode build_tree_node(RenderBox* box, int depth) {
        std::string nid = node_id_str(box);
        id_to_node[nid] = box;

        char sz_buf[32];
        Vec2 sz = box->size();
        std::snprintf(sz_buf, sizeof(sz_buf), "%.0fx%.0f",
                      static_cast<double>(sz.x), static_cast<double>(sz.y));

        std::vector<TreeViewNode> children;
        for (RenderNode* c = box->first_child(); c != nullptr; c = c->next_sibling()) {
            if (auto* cbox = c->as_render_box()) {
                children.push_back(build_tree_node(cbox, depth + 1));
            }
        }
        return TreeViewNode(std::string("<") + UiInspector::infer_node_tag(box) + ">")
            .id(std::move(nid))
            .is_expanded(depth < 3)
            .sub_columns({sz_buf, std::to_string(box->child_count())})
            .children(std::move(children));
    }

    void rebuild_tree() {
        id_to_node.clear();
        std::vector<TreeViewNode> roots;
        if (auto* target = target_ref.get(); target && target->root_render_box()) {
            roots.push_back(build_tree_node(target->root_render_box(), 0));
        }
        if (auto tv = tree_view_ref.lock()) {
            tv->set_nodes(std::move(roots));
            auto* target = target_ref.get();
            auto* selected = target ? target->inspector_state().selected_node.get() : nullptr;
            const std::string sid = selected ? node_id_str(selected) : std::string{};
            selected_id.set(sid);
            tv->set_selected_id_value(sid);
        }
    }

    void update_node_details(MountedBoxRef<> ref) {
        auto* box = ref.get();
        if (!box) {
            node_title.set("未选中控件（点击树节点或点击“拾取元素”）");
            node_geom.set("位置: -  |  尺寸: -");
            node_constraints.set("约束: -");
            return;
        }
        char buf[192];
        std::snprintf(buf, sizeof(buf), "<%s>  ·  子节点: %zu  %s%s%s",
                      UiInspector::infer_node_tag(box),
                      box->child_count(),
                      box->is_relayout_boundary() ? "[Boundary] " : "",
                      box->is_focusable ? "[Focusable] " : "",
                      box->is_active ? "[Active]" : "");
        const std::string title(buf);

        Vec2 gpos = box->global_offset();
        Vec2 loff = box->offset();
        Vec2 bsz = box->size();
        std::snprintf(buf, sizeof(buf),
                      "全局: (%.0f, %.0f)  |  局部: (%.0f, %.0f)  |  尺寸: %.0f x %.0f",
                      static_cast<double>(gpos.x), static_cast<double>(gpos.y),
                      static_cast<double>(loff.x), static_cast<double>(loff.y),
                      static_cast<double>(bsz.x), static_cast<double>(bsz.y));
        const std::string geometry(buf);

        const auto& c = box->constraints();
        char min_w[16], max_w[16], min_h[16], max_h[16];
        format_dim(min_w, sizeof(min_w), c.min_width);
        format_dim(max_w, sizeof(max_w), c.max_width);
        format_dim(min_h, sizeof(min_h), c.min_height);
        format_dim(max_h, sizeof(max_h), c.max_height);
        std::snprintf(buf, sizeof(buf), "BoxConstraints: W[%s .. %s], H[%s .. %s]",
                      min_w, max_w, min_h, max_h);
        node_title.set(title);
        node_geom.set(geometry);
        node_constraints.set(buf);
    }

    void sync_stats(bool force) {
        auto* target = target_ref.get();
        if (!target || !win || win->is_closed()) return;
        const auto now = std::chrono::steady_clock::now();
        if (!force && last_sync.time_since_epoch().count() != 0) {
            if (std::chrono::duration<float>(now - last_sync).count() < 0.08f) return;
        }
        last_sync = now;

        auto& st = target->inspector_state();
        const auto& fs = st.prev_stats;
        char buf[192];

        if (st.fps > 0.1f) {
            std::snprintf(buf, sizeof(buf), "%.1f FPS", static_cast<double>(st.fps));
        } else {
            std::snprintf(buf, sizeof(buf), "0.0 FPS (Idle)");
        }
        fps_text.set(buf);

        const uint32_t total_nodes = UiInspector::count_nodes(target->root_render_box());
        std::snprintf(buf, sizeof(buf),
                      "%s  ·  Frame #%u  ·  图元 %u  ·  节点 %u",
                      st.prev_hw_accel ? "GPU Compute" : "CPU Tile",
                      fs.frame_index, fs.total_primitives, total_nodes);
        perf_summary.set(buf);

        std::snprintf(buf, sizeof(buf),
                      "脏瓦片 %u/%u (%.1f%% 剔除)  ·  热力块 %zu  ·  分箱 %.2fms  ·  渲染 %.2fms",
                      fs.dirty_tiles, fs.total_tiles, fs.culling_ratio,
                      st.tile_heats.size(),
                      fs.cpu_binning_time_us / 1000.0,
                      fs.render_time_us / 1000.0);
        dirty_summary.set(buf);

        pick_btn_text.set(st.pick_mode ? "点击目标画布拾取中..." : "拾取元素 (Pick)");
        if (show_dirty_tiles.get() != st.show_dirty_tiles) {
            show_dirty_tiles.set(st.show_dirty_tiles);
        }

        update_node_details((st.pick_mode && st.hovered_node) ? st.hovered_node : st.selected_node);
        auto* selected = st.selected_node.get();
        const std::string sid = selected ? node_id_str(selected) : std::string{};
        if (selected_id.get() != sid) {
            selected_id.set(sid);
            if (auto tv = tree_view_ref.lock()) tv->set_selected_id_value(sid);
        }
        win->request_redraw();
    }
};

void UiInspector::toggle_devtools_window(Window* target) {
    if (!target || target->is_closed()) return;
    auto& st = target->inspector_state();

    // 若在 DevTools 窗口内按 F12，直接关闭 DevTools 窗口本身
    if (st.is_devtools_window) {
        target->close();
        return;
    }

    if (st.enabled && st.devtools_host && st.devtools_host->win && !st.devtools_host->win->is_closed()) {
        close_devtools_window(target);
        return;
    }

    Application* app = Application::current();
    if (!app) {
        st.enabled = !st.enabled;
        if (!st.enabled) st.tile_heats.clear();
        return;
    }

    auto host = std::make_shared<DevToolsWindowHost>();
    host->target_ref = target->ref();
    host->show_dirty_tiles.set(st.show_dirty_tiles);

    WindowDesc desc;
    desc.title = "KTUI DevTools — " + target->title();
    desc.size = Vec2{460.0f, 680.0f};
    desc.resizable = true;
    auto dt_win = app->create_window(desc);
    if (!dt_win) return;

    // 自动停靠定位到目标窗口右侧（若右侧空间不足则偏移显示）
    Vec2 tpos = target->position();
    Vec2 tsz = target->size();
    dt_win->set_position(Vec2{tpos.x + tsz.x + 12.0f, tpos.y});
    dt_win->inspector_state().is_devtools_window = true;
    dt_win->inspector_state().inspected_host = host;
    host->win = dt_win;

    st.enabled = true;
    st.devtools_host = host;

    std::weak_ptr<DevToolsWindowHost> weak_host = host;

    // 构建初始 TreeView 节点快照
    std::vector<TreeViewNode> initial_roots;
    if (target->root_render_box()) {
        initial_roots.push_back(host->build_tree_node(target->root_render_box(), 0));
    }

    // 使用 100% 声明式 KTUI 控件组装独立 DevTools 界面
    WidgetPtr tree_widget = TreeView(std::move(initial_roots))
        .selection_mode(TreeViewSelectionMode::Single)
        .on_change([weak_host](const std::string& id, const std::string&) {
            if (auto h = weak_host.lock()) {
                UiInspector::select_devtools_node(h->target_ref.get(), id);
            }
        })
        .columns({
            TreeListColumn("控件树 (Elements)").width(0.0f),
            TreeListColumn("尺寸").width(92.0f),
            TreeListColumn("子项").width(52.0f)
        })
        .bind_two_way(host->selected_id);

    WidgetPtr content = Box {
        VStack {
            // 1. 顶部操作工具栏
            HStack {
                Button("拾取元素 (Pick)")
                    .variant(ButtonVariant::Accent)
                    .on_click([weak_host]() {
                        if (auto h = weak_host.lock()) {
                            if (auto* owner = h->target_ref.get()) {
                                auto& tst = owner->inspector_state();
                                tst.pick_mode = !tst.pick_mode;
                                h->pick_btn_text.set(tst.pick_mode ? "点击目标画布拾取中..." : "拾取元素 (Pick)");
                                if (tst.pick_mode) owner->focus();
                                owner->request_redraw();
                            }
                        }
                    })
                    .bind(&RenderButton::set_text, host->pick_btn_text),
                Button("刷新树")
                    .on_click([weak_host]() {
                        if (auto h = weak_host.lock()) {
                            h->rebuild_tree();
                        }
                    }),
                Spacer(),
                ToggleSwitch("脏区热力图")
                    .checked(host->show_dirty_tiles.get())
                    .on_change([weak_host](bool on) {
                        if (auto h = weak_host.lock()) {
                            if (auto* owner = h->target_ref.get()) {
                                auto& tst = owner->inspector_state();
                                tst.show_dirty_tiles = on;
                                if (!on) tst.tile_heats.clear();
                                owner->request_redraw();
                            }
                        }
                    })
                    .bind_two_way(host->show_dirty_tiles)
            }
            .align_items(AlignItems::Center)
            .spacing(8.0f),

            // 2. 实时 FPS 与瓦片性能监测卡片
            Box {
                VStack {
                    HStack {
                        Text("-- FPS")
                            .font_size(18.0f)
                            .color(Color{0.18f, 0.80f, 0.48f, 1.0f})
                            .font_weight(FontWeight::SemiBold)
                            .bind(&RenderText::set_text, host->fps_text),
                        Expanded {
                            Text("等待帧统计...")
                                .font_size(12.0f)
                                .bind(&RenderText::set_text, host->perf_summary)
                        }
                    }
                    .align_items(AlignItems::Center)
                    .spacing(10.0f),
                    Text("脏瓦片: 0 / 0")
                        .font_size(11.5f)
                        .bind(&RenderText::set_text, host->dirty_summary),
                    HStack {
                        Text("热力图例:").font_size(11.0f),
                        Box().size(12.0f, 10.0f).background_color(Color{0.10f, 0.86f, 0.48f, 0.90f}).corner_radius(2.0f),
                        Text("单次刷新").font_size(11.0f),
                        Box().size(12.0f, 10.0f).background_color(Color{1.0f, 0.65f, 0.10f, 0.92f}).corner_radius(2.0f),
                        Text("中频").font_size(11.0f),
                        Box().size(12.0f, 10.0f).background_color(Color{0.98f, 0.14f, 0.18f, 0.95f}).corner_radius(2.0f),
                        Text("高频热点").font_size(11.0f)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(8.0f)
                }
                .align_items(AlignItems::Stretch)
                .spacing(5.0f)
            }
            .padding(10.0f)
            .theme_card(true),

            // 3. Elements 多列控件树 (使用原生 KTUI TreeView)
            Expanded {
                Box { tree_widget }
                    .padding(4.0f)
                    .theme_card(true)
            },

            // 4. 选中节点盒模型与约束详情卡片
            Box {
                VStack {
                    Text("未选中控件")
                        .font_size(12.5f)
                        .font_weight(FontWeight::SemiBold)
                        .bind(&RenderText::set_text, host->node_title),
                    Text("位置: -  |  尺寸: -")
                        .font_size(11.5f)
                        .bind(&RenderText::set_text, host->node_geom),
                    Text("约束: -")
                        .font_size(11.5f)
                        .bind(&RenderText::set_text, host->node_constraints)
                }
                .align_items(AlignItems::Stretch)
                .spacing(4.0f)
            }
            .padding(10.0f)
            .theme_card(true)
        }
        .align_items(AlignItems::Stretch)
        .spacing(10.0f)
    }
    .padding(12.0f);

    dt_win->set_content(content);
    if (auto tv_node = std::static_pointer_cast<RenderTreeView>(tree_widget->render_node())) {
        host->tree_view_ref = tv_node;
    }
    dt_win->show();
    host->sync_stats(true);
    target->request_redraw();
}

void UiInspector::select_devtools_node(Window* target, const std::string& id) {
    if (!target) return;
    auto& state = target->inspector_state();
    if (auto host = state.devtools_host) {
        auto it = host->id_to_node.find(id);
        const auto selected = it != host->id_to_node.end() ? it->second : MountedBoxRef<>{};
        state.selected_node = selected.get();
        target->request_redraw();
        host->update_node_details(selected);
        if (!selected) {
            host->selected_id.set({});
            if (auto tv = host->tree_view_ref.lock()) tv->set_selected_id_value({});
        }
    }
}

void UiInspector::sync_devtools_window(Window* target, bool force) {
    if (!target) return;
    auto& st = target->inspector_state();
    if (auto host = st.devtools_host) {
        host->sync_stats(force);
    }
}

void UiInspector::close_devtools_window(Window* target) {
    if (!target) return;
    auto& st = target->inspector_state();
    // Both native close (after veto checks) and F12/programmatic close get here.
    if (auto host = st.inspected_host.lock()) {
        st.inspected_host.reset();
        auto* owner = host->target_ref.get();
        host->target_ref = {};
        if (owner && owner->inspector_state().devtools_host == host) {
            auto& owner_state = owner->inspector_state();
            owner_state.devtools_host.reset();
            close_devtools_window(owner);
        }
    }
    st.enabled = false;
    st.pick_mode = false;
    st.selected_node = nullptr;
    st.hovered_node = nullptr;
    st.tile_heats.clear();
    if (auto host = std::move(st.devtools_host)) {
        host->target_ref = {};
        if (host->win && !host->win->is_closed()) {
            host->win->close();
        }
    }
    target->request_redraw();
}

} // namespace ktui

#endif // KTUI_INSPECTOR_ACTIVE
