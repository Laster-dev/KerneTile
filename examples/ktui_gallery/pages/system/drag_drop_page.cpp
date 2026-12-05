#include "../gallery_pages.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        app.make_page_title(title, 22.0f),
        TextBlock(subtitle)
            .font_size(12.5f)
            .overflow(TextOverflow::Wrap)
            .is_text_selection_enabled(true)
            .bind(&RenderTextBlock::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

// ==================== 窗口内拖拽演示专用看板节点 ====================
struct KanbanTask {
    std::string id;
    std::string title;
    std::string tag;
    Color accent;
    int column{0}; // 0: 待处理, 1: 进行中, 2: 已完成
};

struct KanbanBoardState {
    std::vector<KanbanTask> tasks;
    std::vector<std::string> logs;
    std::string dragging_id;
    bool needs_rebuild{false};
    Fn<void()> on_changed;

    void reset() {
        tasks = {
            {"task_atlas",  "RGBA8 彩色图集",   "Renderer", Color{0.00f, 0.56f, 0.92f, 1.0f}, 0},
            {"task_dialog", "原生文件对话框",   "PAL",      Color{0.52f, 0.36f, 0.90f, 1.0f}, 0},
            {"task_dnd",    "OS 文件拖放协议",  "Event",    Color{0.08f, 0.68f, 0.58f, 1.0f}, 1},
            {"task_gdi",    "Pure-GDI 光栅器",  "CPU",      Color{0.88f, 0.56f, 0.14f, 1.0f}, 2}
        };
        dragging_id.clear();
        logs.clear();
        push_log("看板已初始化：按住任意卡片拖动超过 5px 后松手投入目标列");
    }

    void push_log(const std::string& entry) {
        logs.push_back(entry);
        if (logs.size() > 5u) {
            logs.erase(logs.begin());
        }
    }

    std::string format_logs() const {
        std::string out;
        for (size_t i = 0; i < logs.size(); ++i) {
            if (i > 0) out += "\n";
            out += "- " + logs[i];
        }
        return out;
    }

    bool move_task(const std::string& id, int target_col) {
        for (auto& t : tasks) {
            if (t.id == id) {
                if (t.column == target_col) return false;
                t.column = target_col;
                return true;
            }
        }
        return false;
    }
};

class RenderDraggableTaskCard : public RenderBox {
public:
    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer:    return route_pointer_input(msg);
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput:  return route_text_input(msg);
            case InputMessageKind::Focus:      return route_focus_input(msg);
            case InputMessageKind::Semantics:  return route_semantics_input(msg);
            case InputMessageKind::SystemBack: return route_system_back_input(msg);
            case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
        }
        return InputMessageResult::Ignored;
    }

    RenderDraggableTaskCard(std::shared_ptr<KanbanBoardState> state, KanbanTask task,
                            GalleryApp* app)
        : m_state(std::move(state)), m_task(std::move(task)), m_app(app) {
        is_draggable = true;
        cursor_shape = CursorShape::PointingHand;

        on_pointer_enter = [this](PointerEvent&) {
            m_hovered = true;
            mark_needs_paint();
        };
        on_pointer_exit = [this](PointerEvent&) {
            m_hovered = false;
            mark_needs_paint();
        };
        drag_handlers().on_drag_start = [this](DragEvent& ev) {
            m_dragging = true;
            ev.accepted = true;
            ev.payload.mime_type = "application/x-ktui-kanban-task";
            ev.payload.data = m_task.id;
            ev.payload.source = this;
            if (m_state) {
                m_state->dragging_id = m_task.id;
                m_state->push_log("[DragStart] 卡片「" + m_task.title + "」 mime=" + ev.payload.mime_type);
                if (m_app) m_app->drag_event_log.set(m_state->format_logs());
            }
            mark_needs_paint();
        };
        drag_handlers().on_drag_end = [this](DragEvent& ev) {
            m_dragging = false;
            auto state = m_state;
            auto* app_ptr = m_app;
            std::string title = m_task.title;
            mark_needs_paint();
            if (state) {
                state->dragging_id.clear();
                state->push_log(std::string("[DragEnd] 卡片「") + title + "」 " +
                                (ev.accepted ? "投放成功" : "已取消/未命中目标"));
                if (app_ptr) app_ptr->drag_event_log.set(state->format_logs());
                if (state->needs_rebuild) {
                    state->needs_rebuild = false;
                    if (state->on_changed) state->on_changed();
                }
            }
        };
    }

    void perform_layout() override {
        float w = m_constraints.has_bounded_width() ? m_constraints.max_width : 200.0f;
        m_size = m_constraints.constrain(Vec2{std::max(60.0f, w), 54.0f});
    }

    void paint(PaintContext& ctx) override {
        const Theme& theme = ThemeContext::current();
        const Rect r = bounds();

        Color bg = theme.is_dark
            ? Color{1.0f, 1.0f, 1.0f, m_dragging ? 0.03f : (m_hovered ? 0.10f : 0.06f)}
            : Color{1.0f, 1.0f, 1.0f, m_dragging ? 0.45f : (m_hovered ? 0.96f : 0.82f)};
        Color border = m_dragging
            ? Color{m_task.accent.r, m_task.accent.g, m_task.accent.b, 0.85f}
            : (m_hovered ? Color{theme.colors.primary.r, theme.colors.primary.g, theme.colors.primary.b, 0.65f}
                         : (theme.is_dark ? Color{1, 1, 1, 0.10f} : Color{0, 0, 0, 0.10f}));

        ctx.draw_rect(r, bg, 6.0f, 0.0f);
        ctx.draw_rect(r, border, 6.0f, m_dragging ? 1.6f : 1.0f);

        ctx.push_clip(r, 6.0f);
        Rect stripe = Rect::from_xywh(r.min_x + 6.0f, r.min_y + 10.0f, 4.0f, r.height() - 20.0f);
        Color stripe_c = m_task.accent;
        if (m_dragging) stripe_c.a *= 0.45f;
        ctx.draw_rect(stripe, stripe_c, 2.0f, 0.0f);

        Color title_c = theme.colors.text_primary;
        Color sub_c = theme.colors.text_secondary;
        if (m_dragging) {
            title_c.a *= 0.45f;
            sub_c.a *= 0.45f;
        }
        ctx.draw_text(m_task.title, PointF{r.min_x + 16.0f, r.min_y + 10.0f}, 13.0f, title_c, FontWeight::Medium);
        std::string subtitle = m_dragging ? "正在拖拽中..." : ("模块: " + m_task.tag + " | 按住拖拽");
        ctx.draw_text(subtitle, PointF{r.min_x + 16.0f, r.min_y + 30.0f}, 11.0f, sub_c, FontWeight::Regular);
        ctx.pop_clip();
    }

private:
    std::shared_ptr<KanbanBoardState> m_state;
    KanbanTask m_task;
    GalleryApp* m_app{nullptr};
    bool m_hovered{false};
    bool m_dragging{false};
};

class RenderTaskDropColumn : public RenderBox {
public:
    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer:    return route_pointer_input(msg);
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput:  return route_text_input(msg);
            case InputMessageKind::Focus:      return route_focus_input(msg);
            case InputMessageKind::Semantics:  return route_semantics_input(msg);
            case InputMessageKind::SystemBack: return route_system_back_input(msg);
            case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
        }
        return InputMessageResult::Ignored;
    }

    RenderTaskDropColumn(int col_idx, std::string title, Color header_accent,
                         std::shared_ptr<KanbanBoardState> state, GalleryApp* app)
        : m_col_idx(col_idx), m_title(std::move(title)), m_accent(header_accent),
          m_state(std::move(state)), m_app(app) {
        is_drop_target = true;
        rebuild_children();

        drag_handlers().on_drag_enter = [this](DragEvent& ev) {
            if (ev.payload.mime_type == "application/x-ktui-kanban-task") {
                m_drag_over = true;
                ev.accepted = true;
                if (m_state) {
                    m_state->push_log("[DragEnter] 进入列「" + m_title + "」");
                    if (m_app) m_app->drag_event_log.set(m_state->format_logs());
                }
                mark_needs_paint();
            }
        };
        drag_handlers().on_drag_over = [this](DragEvent& ev) {
            if (ev.payload.mime_type == "application/x-ktui-kanban-task") {
                m_drag_over = true;
                ev.accepted = true;
            }
        };
        drag_handlers().on_drag_leave = [this](DragEvent&) {
            if (m_drag_over) {
                m_drag_over = false;
                if (m_state) {
                    m_state->push_log("[DragLeave] 离开列「" + m_title + "」");
                    if (m_app) m_app->drag_event_log.set(m_state->format_logs());
                }
                mark_needs_paint();
            }
        };
        drag_handlers().on_drop = [this](DragEvent& ev) {
            m_drag_over = false;
            if (ev.payload.mime_type == "application/x-ktui-kanban-task" && m_state) {
                ev.accepted = true;
                bool moved = m_state->move_task(ev.payload.data, m_col_idx);
                m_state->push_log("[Drop] 投放到「" + m_title + "」 data=" + ev.payload.data +
                                  " @(" + std::to_string(static_cast<int>(ev.local_position.x)) + "," +
                                  std::to_string(static_cast<int>(ev.local_position.y)) + ")" +
                                  (moved ? " [已移动]" : " [同列]"));
                if (m_app) m_app->drag_event_log.set(m_state->format_logs());
                if (moved) m_state->needs_rebuild = true;
            }
            mark_needs_paint();
        };
    }

    void rebuild_children() {
        for (auto& ch : m_cards) {
            if (ch && ch->parent() == this) {
                remove_child(ch.get());
            }
        }
        m_cards.clear();
        if (!m_state) return;
        for (const auto& t : m_state->tasks) {
            if (t.column == m_col_idx) {
                auto card = make_render_node<RenderDraggableTaskCard>(m_state, t, m_app);
                append_child(card.get());
                m_cards.push_back(std::move(card));
            }
        }
        mark_needs_layout();
        mark_needs_paint();
    }

    ~RenderTaskDropColumn() override {
        for (auto& ch : m_cards) {
            if (ch && ch->parent() == this) {
                remove_child(ch.get());
            }
        }
        m_cards.clear();
    }

    void perform_layout() override {
        float w = m_constraints.has_bounded_width() ? m_constraints.max_width : 220.0f;
        float pad = 10.0f;
        float header_h = 34.0f;
        float y = header_h + 6.0f;
        float child_w = std::max(60.0f, w - pad * 2.0f);

        for (auto& ch : m_cards) {
            ch->layout(BoxConstraints{child_w, child_w, 0.0f, 120.0f});
            ch->set_offset(Vec2{pad, y});
            y += ch->size().y + 8.0f;
        }
        float min_h = 186.0f;
        float total_h = std::max(min_h, y + pad);
        m_size = m_constraints.constrain(Vec2{w, total_h});
    }

    void paint(PaintContext& ctx) override {
        const Theme& theme = ThemeContext::current();
        const Rect r = bounds();

        Color bg = m_drag_over
            ? Color{theme.colors.primary.r, theme.colors.primary.g, theme.colors.primary.b, theme.is_dark ? 0.16f : 0.10f}
            : (theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.18f} : Color{0.0f, 0.0f, 0.0f, 0.035f});
        Color border = m_drag_over
            ? theme.colors.primary
            : (theme.is_dark ? Color{1, 1, 1, 0.09f} : Color{0, 0, 0, 0.09f});

        ctx.draw_rect(r, bg, 8.0f, 0.0f);
        ctx.draw_rect(r, border, 8.0f, m_drag_over ? 2.0f : 1.0f);

        ctx.push_clip(r, 8.0f);
        ctx.draw_rect(Rect::from_xywh(r.min_x + 12.0f, r.min_y + 13.0f, 8.0f, 8.0f), m_accent, 4.0f, 0.0f);
        std::string header = m_title + " (" + std::to_string(m_cards.size()) + ")";
        ctx.draw_text(header, PointF{r.min_x + 26.0f, r.min_y + 9.0f}, 13.0f,
                      theme.colors.text_primary, FontWeight::SemiBold);

        if (m_drag_over) {
            ctx.draw_text("松手投放", PointF{std::max(r.min_x + 90.0f, r.max_x - 62.0f), r.min_y + 10.0f}, 11.0f,
                          theme.colors.primary, FontWeight::Medium);
        }

        RenderBox::paint(ctx);

        if (m_cards.empty()) {
            const auto lines = TextMeasure::wrap_lines("暂无卡片，可拖拽至此处", 12.0f, std::max(40.0f, r.width() - 28.0f));
            float ey = r.min_y + 78.0f;
            for (const auto& line : lines) {
                ctx.draw_text(line, PointF{r.min_x + 14.0f, ey}, 12.0f,
                              theme.colors.text_secondary, FontWeight::Regular);
                ey += 18.0f;
            }
        }
        ctx.pop_clip();
    }

private:
    int m_col_idx{0};
    std::string m_title;
    Color m_accent;
    std::shared_ptr<KanbanBoardState> m_state;
    GalleryApp* m_app{nullptr};
    bool m_drag_over{false};
    std::vector<std::shared_ptr<RenderDraggableTaskCard>> m_cards;
};

class TaskDropColumnWidget : public Widget {
public:
    TaskDropColumnWidget(int col_idx, std::string title, Color accent,
                         std::shared_ptr<KanbanBoardState> state,
                         std::shared_ptr<std::vector<std::weak_ptr<RenderTaskDropColumn>>> registry,
                         GalleryApp* app)
        : m_col_idx(col_idx), m_title(std::move(title)), m_accent(accent),
          m_state(std::move(state)), m_registry(std::move(registry)), m_app(app) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderTaskDropColumn>(m_col_idx, m_title, m_accent, m_state, m_app);
        if (m_registry) m_registry->push_back(node);
        return node;
    }
    void update_render_node(std::shared_ptr<RenderBox>) override {}

private:
    int m_col_idx{0};
    std::string m_title;
    Color m_accent;
    std::shared_ptr<KanbanBoardState> m_state;
    std::shared_ptr<std::vector<std::weak_ptr<RenderTaskDropColumn>>> m_registry;
    GalleryApp* m_app{nullptr};
};

// OS 文件专属投放区 (展示 RenderBox::on_drop 接收 payload.files，窄窗口自动折行不溢出)
class RenderOsFileDropZone : public RenderBox {
public:
    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer:    return route_pointer_input(msg);
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput:  return route_text_input(msg);
            case InputMessageKind::Focus:      return route_focus_input(msg);
            case InputMessageKind::Semantics:  return route_semantics_input(msg);
            case InputMessageKind::SystemBack: return route_system_back_input(msg);
            case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
        }
        return InputMessageResult::Ignored;
    }

    explicit RenderOsFileDropZone(GalleryApp* app) : m_app(app) {
        is_drop_target = true;
        drag_handlers().on_drag_enter = [this](DragEvent& ev) {
            if (!ev.payload.files.empty() || ev.payload.mime_type == "text/uri-list") {
                m_highlighted = true;
                ev.accepted = true;
                mark_needs_paint();
            }
        };
        drag_handlers().on_drag_over = [this](DragEvent& ev) {
            if (!ev.payload.files.empty() || ev.payload.mime_type == "text/uri-list") {
                m_highlighted = true;
                ev.accepted = true;
            }
        };
        drag_handlers().on_drag_leave = [this](DragEvent&) {
            m_highlighted = false;
            mark_needs_paint();
        };
        drag_handlers().on_drop = [this](DragEvent& ev) {
            m_highlighted = false;
            if (!ev.payload.files.empty()) {
                ev.accepted = true;
                m_last_count = ev.payload.files.size();
                if (m_app) {
                    m_app->os_drop_status.set(
                        "输出：专属投放区命中 on_drop! 收到 " + std::to_string(ev.payload.files.size()) +
                        " 个文件 @局部坐标 (" + std::to_string(static_cast<int>(ev.local_position.x)) + ", " +
                        std::to_string(static_cast<int>(ev.local_position.y)) + ")");
                }
                mark_needs_layout();
                mark_needs_paint();
            }
        };
    }

    void perform_layout() override {
        const float w = m_constraints.has_bounded_width() ? m_constraints.max_width : 480.0f;
        const float cw = std::max(80.0f, w - 40.0f);
        const std::string title = "将操作系统中的文件（支持多选）拖放到此区域";
        const std::string hint = m_last_count > 0
            ? ("上次命中此投放区: " + std::to_string(m_last_count) + " 个文件（可继续拖入新文件，或拖入图片到 Image 页直接预览）")
            : "Win32 通过 WM_DROPFILES / Web 通过 HTML5 drop 自动派发到命中的 RenderBox::on_drop";
        const std::string sub = "支持同时监听窗口级 Window::on_files_dropped 与控件级 RenderBox::on_drop";

        const auto t_lines = TextMeasure::wrap_lines(title, 14.5f, cw);
        const auto h_lines = TextMeasure::wrap_lines(hint, 12.0f, cw);
        const auto s_lines = TextMeasure::wrap_lines(sub, 11.5f, cw);

        const float total_h = 36.0f +
            static_cast<float>(t_lines.size()) * 21.0f + 4.0f +
            static_cast<float>(h_lines.size()) * 18.0f + 4.0f +
            static_cast<float>(s_lines.size()) * 17.0f;
        m_size = m_constraints.constrain(Vec2{w, std::max(104.0f, std::ceil(total_h))});
    }

    void paint(PaintContext& ctx) override {
        const Theme& theme = ThemeContext::current();
        const Rect r = bounds();

        Color bg = m_highlighted
            ? Color{theme.colors.primary.r, theme.colors.primary.g, theme.colors.primary.b, theme.is_dark ? 0.20f : 0.12f}
            : (theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.03f} : Color{0.0f, 0.0f, 0.0f, 0.025f});
        Color border = m_highlighted
            ? theme.colors.primary
            : Color{theme.colors.primary.r, theme.colors.primary.g, theme.colors.primary.b, 0.45f};

        ctx.draw_rect(r, bg, 8.0f, 0.0f);
        ctx.draw_rect(r, border, 8.0f, m_highlighted ? 2.0f : 1.2f);

        ctx.push_clip(r, 8.0f);
        const float cw = std::max(80.0f, r.width() - 40.0f);
        const float x = r.min_x + 20.0f;
        float y = r.min_y + 18.0f;

        const std::string title = "将操作系统中的文件（支持多选）拖放到此区域";
        const std::string hint = m_last_count > 0
            ? ("上次命中此投放区: " + std::to_string(m_last_count) + " 个文件（可继续拖入新文件，或拖入图片到 Image 页直接预览）")
            : "Win32 通过 WM_DROPFILES / Web 通过 HTML5 drop 自动派发到命中的 RenderBox::on_drop";
        const std::string sub = "支持同时监听窗口级 Window::on_files_dropped 与控件级 RenderBox::on_drop";

        for (const auto& line : TextMeasure::wrap_lines(title, 14.5f, cw)) {
            ctx.draw_text(line, PointF{x, y}, 14.5f, theme.colors.text_primary, FontWeight::SemiBold);
            y += 21.0f;
        }
        y += 4.0f;
        for (const auto& line : TextMeasure::wrap_lines(hint, 12.0f, cw)) {
            ctx.draw_text(line, PointF{x, y}, 12.0f, theme.colors.text_secondary, FontWeight::Regular);
            y += 18.0f;
        }
        y += 4.0f;
        for (const auto& line : TextMeasure::wrap_lines(sub, 11.5f, cw)) {
            ctx.draw_text(line, PointF{x, y}, 11.5f, theme.colors.primary, FontWeight::Medium);
            y += 17.0f;
        }
        ctx.pop_clip();
    }

private:
    GalleryApp* m_app{nullptr};
    bool m_highlighted{false};
    size_t m_last_count{0};
};

class OsFileDropZoneWidget : public Widget {
public:
    explicit OsFileDropZoneWidget(GalleryApp* app) : m_app(app) {}
    std::shared_ptr<RenderBox> create_render_node() override {
        return make_render_node<RenderOsFileDropZone>(m_app);
    }
    void update_render_node(std::shared_ptr<RenderBox>) override {}

private:
    GalleryApp* m_app{nullptr};
};

} // namespace

// ==================== OS 文件拖放与窗口内控件拖拽 ====================
WidgetPtr build_drag_drop_page(GalleryApp& app) {
    auto board_state = std::make_shared<KanbanBoardState>();
    board_state->reset();
    app.drag_event_log.set(board_state->format_logs());
    app.os_drop_status.set("输出：从系统资源管理器拖入任意文件到此区域（支持多选，拖入图片可在 Image 页直接预览）");

    auto col_registry = std::make_shared<std::vector<std::weak_ptr<RenderTaskDropColumn>>>();
    board_state->on_changed = [col_registry]() {
        for (auto& w : *col_registry) {
            if (auto col = w.lock()) {
                col->rebuild_children();
            }
        }
    };

    return app.make_scroll_page(VStack {
        page_header(app, "Drag & Drop 拖放与文件投放",
                    "统一拖拽事件协议：同时支持窗口内控件拖拽（5px 防误触阈值 + DragPayload MIME 载荷 + 悬停高亮投放区）与操作系统文件拖放（Win32 WM_DROPFILES / Web HTML5 Drop）。"),

        ControlExample {
            .title = "窗口内控件拖拽：响应式任务看板 (is_draggable / is_drop_target)",
            .content = ResponsiveGrid {
                make_widget<TaskDropColumnWidget>(
                    0, "待处理", Color{0.00f, 0.56f, 0.92f, 1.0f}, board_state, col_registry, &app),
                make_widget<TaskDropColumnWidget>(
                    1, "进行中", Color{0.88f, 0.56f, 0.14f, 1.0f}, board_state, col_registry, &app),
                make_widget<TaskDropColumnWidget>(
                    2, "已完成", Color{0.12f, 0.70f, 0.42f, 1.0f}, board_state, col_registry, &app)
            }
            .min_columns(1)
            .max_item_width(240.0f)
            .spacing(10.0f, 10.0f),
            .output = Box {
                TextBlock()
                    .font_size(12.0f)
                    .overflow(TextOverflow::Wrap)
                    .is_text_selection_enabled(true)
                    .bind(&RenderTextBlock::set_text, app.drag_event_log)
                    .bind(&RenderTextBlock::set_color, app.muted_text)
            }
            .background_color(Color{0.0f, 0.0f, 0.0f, 0.16f})
            .border(Color{1.0f, 1.0f, 1.0f, 0.08f}, 1.0f)
            .corner_radius(6.0f)
            .padding(8.0f, 12.0f),
            .options = Button("重置看板")
                .on_click([&app, board_state]() {
                    board_state->reset();
                    app.drag_event_log.set(board_state->format_logs());
                    if (board_state->on_changed) board_state->on_changed();
                }),
            .stacked_layout = true,
            .source_code = R"ktui(// 1. 拖拽源卡片：开启 is_draggable 并构造 DragPayload
is_draggable = true;
drag_handlers().on_drag_start = [this](DragEvent& ev) {
    ev.accepted = true;
    ev.payload.mime_type = "application/x-ktui-kanban-task";
    ev.payload.data = m_task.id;
    ev.payload.source = this;
};
drag_handlers().on_drag_end = [this](DragEvent& ev) {
    if (ev.accepted && m_state->needs_rebuild) {
        m_state->on_changed();
    }
};

// 2. 投放目标列：开启 is_drop_target 并校验 MIME 接收 Drop
is_drop_target = true;
drag_handlers().on_drag_enter = [this](DragEvent& ev) {
    if (ev.payload.mime_type == "application/x-ktui-kanban-task") {
        ev.accepted = true;
    }
};
drag_handlers().on_drop = [this](DragEvent& ev) {
    if (ev.payload.mime_type == "application/x-ktui-kanban-task") {
        ev.accepted = true;
        m_state->move_task(ev.payload.data, m_col_idx);
    }
};

// 3. 响应式自适应排布（窄窗口自动多行折排，避免挤压溢出）
ResponsiveGrid {
    make_widget<TaskDropColumnWidget>(0, "待处理", accent0, board_state, col_registry, &app),
    make_widget<TaskDropColumnWidget>(1, "进行中", accent1, board_state, col_registry, &app),
    make_widget<TaskDropColumnWidget>(2, "已完成", accent2, board_state, col_registry, &app)
}
.min_columns(1)
.max_item_width(240.0f)
.spacing(10.0f, 10.0f))ktui"
        },

        ControlExample {
            .title = "操作系统文件拖放 (WM_DROPFILES / HTML5 Drop)",
            .content = make_widget<OsFileDropZoneWidget>(&app),
            .output = VStack {
                TextBlock()
                    .font_size(12.5f)
                    .overflow(TextOverflow::Wrap)
                    .is_text_selection_enabled(true)
                    .bind(&RenderTextBlock::set_text, app.os_drop_status)
                    .bind(&RenderTextBlock::set_color, app.accent_text),
                Box {
                    TextBlock()
                        .font_size(12.0f)
                        .overflow(TextOverflow::Wrap)
                        .is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_text, app.os_drop_files)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }
                .background_color(Color{0.0f, 0.0f, 0.0f, 0.16f})
                .border(Color{1.0f, 1.0f, 1.0f, 0.08f}, 1.0f)
                .corner_radius(6.0f)
                .padding(10.0f, 12.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .options = HStack {
                Button("复制路径")
                    .on_click([&app]() {
                        Clipboard::set_text(app.os_drop_files.get());
                        Toast("已写入系统剪贴板").title("已复制拖放路径").severity(ToastSeverity::Success).show();
                    }),
                Button("清空记录")
                    .on_click([&app]() {
                        app.os_drop_status.set("输出：已清空拖放记录，可继续从资源管理器拖入文件");
                        app.os_drop_files.set("尚未收到操作系统文件拖放");
                    })
            }
            .align_items(AlignItems::Center)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(// 1. 控件级专属投放区 (命中 RenderBox::on_drop)
is_drop_target = true;
drag_handlers().on_drag_enter = [this](DragEvent& ev) {
    if (!ev.payload.files.empty() || ev.payload.mime_type == "text/uri-list") {
        m_highlighted = true;
        ev.accepted = true;
        mark_needs_paint();
    }
};
drag_handlers().on_drop = [this](DragEvent& ev) {
    m_highlighted = false;
    if (!ev.payload.files.empty()) {
        ev.accepted = true;
        m_last_count = ev.payload.files.size();
        m_app->os_drop_status.set("输出：专属投放区命中 on_drop! 收到 " +
                                  std::to_string(ev.payload.files.size()) + " 个文件");
    }
};

// 2. 窗口级全局文件拖放监听 (Window::on_files_dropped)
window->on_files_dropped([&app](const std::vector<std::string>& files, PointF pos) {
    std::string list;
    for (size_t i = 0; i < files.size(); ++i) {
        if (i > 0) list += "\n";
        list += std::to_string(i + 1) + ". " + files[i];
    }
    app.os_drop_files.set(list);
});)ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
