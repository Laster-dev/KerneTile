#include "../gallery_pages.hpp"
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

// 轻量辅助：捕获控件创建后的 RenderBox 弱引用，用于触发逐词补全与预设填充
class RefCaptureWidget : public Widget {
public:
    RefCaptureWidget(WidgetPtr inner, std::shared_ptr<std::weak_ptr<RenderBox>> slot)
        : m_inner(std::move(inner)), m_slot(std::move(slot)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = m_inner ? m_inner->create_render_node() : nullptr;
        if (m_inner && node) m_inner->set_render_node(node);
        if (m_slot) *m_slot = node;
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (m_slot) *m_slot = node;
        if (m_inner) m_inner->update_render_node(std::move(node));
    }

private:
    WidgetPtr m_inner;
    std::shared_ptr<std::weak_ptr<RenderBox>> m_slot;
};

WidgetPtr with_ref(WidgetPtr child, std::shared_ptr<std::weak_ptr<RenderBox>> slot) {
    return make_widget<RefCaptureWidget>(std::move(child), std::move(slot));
}

} // namespace

// ==================== GhostTextBox ====================
WidgetPtr build_ghost_text_box_page(GalleryApp& app) {
    State<std::string> status_text{
        "输出：提示尝试输入 \"SELECT \"、\"git \" 或 \"kubectl \"，按 Tab 逐词上屏，按 Esc 忽略"
    };
    auto ref_slot = std::make_shared<std::weak_ptr<RenderBox>>();

    static const std::vector<std::string> kSuggestions = {
        "SELECT id, status, latency_ms FROM requests WHERE latency_ms > 200 ORDER BY id DESC;",
        "git checkout -b feat/fluent-dock-panel",
        "git commit -m \"feat: add ghost text autocomplete\"",
        "kubectl get pods -n production --watch",
        "docker compose up -d --build"
    };

    State<std::string> predictor_status{
        "输出：尝试输入 \"https://\"、\"cmake \" 或 \"std::\" 触发自定义动态前缀预测"
    };

    return app.make_scroll_page(VStack {
        page_header(app, "GhostTextBox",
                    "GitHub Copilot 风格行内半透明幽灵补全输入框：支持固定候选前缀匹配与自定义 predictor 动态预测函数，每次按 Tab 仅补全至下一词边界。"),

        // 1. 静态建议集与 Tab 逐词补全
        ControlExample {
            .title = "增量式幽灵文本补全 (Suggestions + Tab 逐词上屏)",
            .content = VStack {
                with_ref(GhostTextBox("SELECT ")
                    .placeholder("输入 SELECT / git / kubectl / docker 体验行内幽灵补全...")
                    .suggestions(kSuggestions)
                    .on_change([status_text](const std::string& val) {
                        status_text.set("输出：当前输入 = " + (val.empty() ? "(空)" : val));
                    })
                    .on_accepted([status_text](const std::string& val) {
                        status_text.set("输出：已按 Tab 接受补全 -> " + val);
                    }), ref_slot),
                Wrap {
                    Button("试试 \"SELECT \"")
                        .on_click([ref_slot]() {
                            if (auto b = ref_slot->lock()) static_cast<RenderGhostTextBox*>(b.get())->set_text("SELECT ", true);
                        }),
                    Button("试试 \"git ch\"")
                        .on_click([ref_slot]() {
                            if (auto b = ref_slot->lock()) static_cast<RenderGhostTextBox*>(b.get())->set_text("git ch", true);
                        }),
                    Button("试试 \"kubectl \"")
                        .on_click([ref_slot]() {
                            if (auto b = ref_slot->lock()) static_cast<RenderGhostTextBox*>(b.get())->set_text("kubectl ", true);
                        }),
                    Button("Tab 逐词补全")
                        .variant(ButtonVariant::Accent)
                        .on_click([ref_slot]() {
                            if (auto b = ref_slot->lock()) static_cast<RenderGhostTextBox*>(b.get())->accept_next_word();
                        })
                }
                .spacing(8.0f)
                .run_spacing(8.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(10.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, status_text)
                .bind(&RenderTextBlock::set_color, app.accent_text),
            .stacked_layout = true,
            .source_code = R"ktui(static const std::vector<std::string> kSuggestions = {
    "SELECT id, status, latency_ms FROM requests WHERE latency_ms > 200 ORDER BY id DESC;",
    "git checkout -b feat/fluent-dock-panel",
    "git commit -m \"feat: add ghost text autocomplete\"",
    "kubectl get pods -n production --watch",
    "docker compose up -d --build"
};

GhostTextBox("SELECT ")
    .placeholder("输入 SELECT / git / kubectl / docker 体验行内幽灵补全...")
    .suggestions(kSuggestions)
    .on_change([](const std::string& val) { /* 实时变更 */ })
    .on_accepted([](const std::string& val) { /* Tab 接受补全 */ });)ktui"
        },

        // 2. 自定义 predictor 动态预测器
        ControlExample {
            .title = "自定义预测回调 (.predictor(Fn<std::string(const std::string&)>))",
            .content = GhostTextBox("cmake ")
                .placeholder("输入 https:// / cmake  / std:: ...")
                .predictor([](const std::string& input) -> std::string {
                    static const std::vector<std::string> kDynamic = {
                        "https://api.kernetile.dev/v2/telemetry/metrics",
                        "cmake --build build --config Release -j 8",
                        "std::vector<ktui::WidgetPtr> children;"
                    };
                    if (input.empty()) return {};
                    for (const auto& candidate : kDynamic) {
                        if (candidate.size() > input.size() && candidate.rfind(input, 0) == 0) {
                            return candidate;
                        }
                    }
                    return {};
                })
                .on_change([predictor_status](const std::string& val) {
                    predictor_status.set("输出：实时内容 -> " + (val.empty() ? "(空)" : val));
                })
                .on_accepted([predictor_status](const std::string& val) {
                    predictor_status.set("输出：已接受动态预测 -> " + val);
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, predictor_status)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(GhostTextBox("cmake ")
    .placeholder("输入 https:// / cmake  / std:: ...")
    .predictor([](const std::string& input) -> std::string {
        static const std::vector<std::string> kDynamic = {
            "https://api.kernetile.dev/v2/telemetry/metrics",
            "cmake --build build --config Release -j 8",
            "std::vector<ktui::WidgetPtr> children;"
        };
        if (input.empty()) return {};
        for (const auto& candidate : kDynamic) {
            if (candidate.size() > input.size() && candidate.rfind(input, 0) == 0) {
                return candidate;
            }
        }
        return {};
    });)ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
