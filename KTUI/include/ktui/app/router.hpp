#pragma once

#include <ktui/animation/animation_controller.hpp>
#include <ktui/animation/motion.hpp>
#include <ktui/app/window.hpp>
#include <ktui/binding/binding.hpp>
#include <ktui/binding/property.hpp>
#include <ktui/core/fn.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/breadcrumb_bar/breadcrumb_bar_data.hpp>
#include <ktui/widgets/tab_view/tab_view_data.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ktui {

// ==============================================================================
// RouteTransition / RouteDirection — 页面路由转场动画与导航方向
// ==============================================================================
enum class RouteTransition : uint8_t {
    None = 0,        ///< 无转场动画，立即切换
    Fade,            ///< 柔和淡入转场
    SlideHorizontal  ///< 按前进/后退方向平滑水平滑入转场
};

enum class RouteDirection : uint8_t {
    Forward = 0,     ///< 压栈前进（push / forward）
    Backward,        ///< 出栈返回（back）
    Replace          ///< 原地替换（replace）
};

// ==============================================================================
// RouteMatch — 路径匹配结果（含动态参数 :id 与查询参数 ?k=v）
// ==============================================================================
struct RouteMatch {
    std::string location;                                  ///< 完整原始地址（含 query，如 "/users/42?tab=logs"）
    std::string path;                                      ///< 纯路径部分（如 "/users/42"）
    std::string pattern;                                   ///< 命中的路由模板（如 "/users/:id"）
    std::string title;                                     ///< 路由显示标题
    std::string nav_id;                                    ///< 关联的 NavigationView 菜单项 ID
    std::vector<std::pair<std::string, std::string>> params; ///< 路径动态参数列表（如 {"id", "42"}）
    std::vector<std::pair<std::string, std::string>> query;  ///< URL 查询参数列表（如 {"tab", "logs"}）
    bool matched{false};

    [[nodiscard]] std::string param(const std::string& key, const std::string& fallback = "") const {
        for (const auto& kv : params) {
            if (kv.first == key) return kv.second;
        }
        return fallback;
    }

    [[nodiscard]] std::string query_param(const std::string& key, const std::string& fallback = "") const {
        for (const auto& kv : query) {
            if (kv.first == key) return kv.second;
        }
        return fallback;
    }
};

// ==============================================================================
// RouteEntry — 单条声明式路由定义
// ==============================================================================
struct RouteEntry {
    std::string pattern;                             ///< 路径模板，支持 "/home"、"/users/:id"、"/files/*"
    std::string title;                               ///< 用于 BreadcrumbBar / TabView 的显示标题
    std::string nav_id;                              ///< 可选：关联的 NavigationView 项 ID
    Fn<WidgetPtr(const RouteMatch&)> builder{nullptr}; ///< 页面构建器
    RouteTransition transition{RouteTransition::Fade}; ///< 默认转场动画
};

// ==============================================================================
// Router — 声明式页面路由与历史导航栈
// - 支持动态路径参数 (:param) 与查询参数 (?k=v)
// - 完整历史栈：push / replace / back / forward / go
// - 内置响应式 State<T>，可直接绑定 NavigationView / BreadcrumbBar / TabView
// - attach_window() 自动桥接 Android 系统返回手势与 Web URL Hash/History
// ==============================================================================
class Router : public std::enable_shared_from_this<Router> {
public:
    using Listener = Fn<void(const RouteMatch&, RouteDirection)>;

    [[nodiscard]] static std::shared_ptr<Router> create(std::string initial_location = "/") {
        auto r = std::shared_ptr<Router>(new Router());
        r->init_initial(std::move(initial_location));
        return r;
    }

    ~Router();

    Router(const Router&) = delete;
    Router& operator=(const Router&) = delete;

    // 注册一条路由规则
    Router& route(std::string pattern,
                  Fn<WidgetPtr(const RouteMatch&)> builder,
                  std::string title = "",
                  std::string nav_id = "",
                  RouteTransition transition = RouteTransition::Fade) {
        RouteEntry e;
        e.pattern = normalize_path(std::move(pattern));
        e.title = std::move(title);
        e.nav_id = std::move(nav_id);
        e.builder = std::move(builder);
        e.transition = transition;
        m_routes.push_back(std::move(e));
        refresh_current_match(false, RouteDirection::Replace);
        return *this;
    }

    // 注册 404 兜底路由构建器
    Router& not_found(Fn<WidgetPtr(const RouteMatch&)> builder) {
        m_not_found_builder = std::move(builder);
        return *this;
    }

    // ==================== 导航控制 ====================
    bool push(const std::string& location);
    bool replace(const std::string& location);
    bool back();
    bool forward();
    bool go(int delta);

    // 按 NavigationView 的 nav_id 导航（若未匹配则按 "/" + nav_id 导航）
    bool navigate_by_nav_id(const std::string& nav_id);

    // ==================== 状态查询 ====================
    [[nodiscard]] bool can_go_back() const noexcept { return m_cursor > 0; }
    [[nodiscard]] bool can_go_forward() const noexcept {
        return !m_history.empty() && (m_cursor + 1 < m_history.size());
    }
    [[nodiscard]] size_t history_size() const noexcept { return m_history.size(); }
    [[nodiscard]] size_t history_index() const noexcept { return m_cursor; }
    [[nodiscard]] const std::string& current_location() const noexcept { return m_current_match.location; }
    [[nodiscard]] const std::string& current_path() const noexcept { return m_current_match.path; }
    [[nodiscard]] const RouteMatch& current_match() const noexcept { return m_current_match; }

    // 解析任意地址（无副作用，便于单测或预览）
    [[nodiscard]] RouteMatch resolve(const std::string& location) const;

    // 构建当前激活路由对应的页面 Widget
    [[nodiscard]] WidgetPtr build_current_page() const;

    // 获取当前路由命中的转场类型
    [[nodiscard]] RouteTransition current_transition() const noexcept { return m_current_transition; }

    // ==================== 响应式状态（可直接 .bind(...)） ====================
    State<std::string> current_path_state{"/"};
    State<std::string> current_nav_id_state{""};
    State<bool> can_go_back_state{false};
    State<bool> can_go_forward_state{false};

    // ==================== 导航控件联动适配器 ====================
    // 根据当前路径自动生成 BreadcrumbBar 节点列表
    [[nodiscard]] std::vector<BreadcrumbItem> build_breadcrumbs() const;

    // 根据已访问/固定路由生成 TabView 标签列表
    [[nodiscard]] std::vector<TabViewItem> build_tab_items(const std::vector<std::string>& locations) const;

    // ==================== 跨平台桥接（Android 系统返回 + Web URL Hash） ====================
    void attach_window(Window& win);
    void enable_web_hash_sync(bool enabled = true);
    void handle_external_hash_change(const std::string& hash_location);

    // ==================== 变更订阅（生命周期安全） ====================
    uint64_t subscribe(Listener listener);
    void unsubscribe(uint64_t id);
    [[nodiscard]] std::weak_ptr<bool> alive_token() const noexcept { return m_alive; }

private:
    Router() = default;

    void init_initial(std::string initial_location);
    void refresh_current_match(bool notify_listeners, RouteDirection dir);
    void sync_states();
    void sync_web_hash(bool replace_mode);
    void notify(RouteDirection dir);

    static std::string normalize_path(std::string p);
    static void split_location(const std::string& location,
                               std::string& out_path,
                               std::vector<std::pair<std::string, std::string>>& out_query);
    static bool match_pattern(const std::string& pattern,
                              const std::string& path,
                              std::vector<std::pair<std::string, std::string>>& out_params);

    std::vector<RouteEntry> m_routes;
    Fn<WidgetPtr(const RouteMatch&)> m_not_found_builder{nullptr};

    std::vector<std::string> m_history;
    size_t m_cursor{0};
    RouteMatch m_current_match{};
    RouteTransition m_current_transition{RouteTransition::Fade};
    RouteDirection m_last_direction{RouteDirection::Replace};

    struct ListenerEntry {
        uint64_t id{0};
        Listener fn;
    };
    std::vector<ListenerEntry> m_listeners;
    uint64_t m_next_listener_id{0};
    std::shared_ptr<bool> m_alive{std::make_shared<bool>(true)};

    bool m_web_hash_sync{false};
    bool m_suppress_web_push{false};
};

// ==============================================================================
// RenderRouterView / RouterView — 声明式路由出口控件（内置 Fade / Slide 转场动画）
// ==============================================================================
class RenderRouterView : public RenderBox {
public:
    RenderRouterView() = default;
    ~RenderRouterView() override {
        invalidate_alive_token();
        detach_router();
    }

    void set_router(std::shared_ptr<Router> router);
    void set_transition_override(RouteTransition t) noexcept { m_transition_override = t; m_has_transition_override = true; }
    void set_transition_duration(float sec) noexcept { m_transition_duration = std::clamp(sec, 0.0f, 1.0f); }

    [[nodiscard]] RenderBox* current_page() const noexcept { return m_current_page.get(); }
    [[nodiscard]] bool is_transitioning() const noexcept { return m_transition_active; }

    void on_unmounted() override {
        detach_router();
        RenderBox::on_unmounted();
    }

    void perform_layout() override;
    InputMessageResult handle_input_message(const InputMessage& msg) override;
    bool hit_test(HitTestResult& result, PointF position) override;
    bool hit_test_touch(HitTestResult& result, PointF position) override;
    void paint(PaintContext& ctx) override;

private:
    void detach_router();
    void rebuild_page(RouteDirection dir, bool animate);

    std::shared_ptr<Router> m_router;
    uint64_t m_sub_id{0};

    std::shared_ptr<RenderBox> m_current_page;
    std::shared_ptr<RenderBox> m_outgoing_page;
    WidgetPtr m_current_widget;

    RouteTransition m_active_transition{RouteTransition::Fade};
    RouteTransition m_transition_override{RouteTransition::Fade};
    bool m_has_transition_override{false};
    RouteDirection m_active_direction{RouteDirection::Forward};
    float m_transition_duration{0.18f};
    AnimationController m_anim;
    bool m_transition_active{false};
    std::chrono::steady_clock::time_point m_last_tick{};
};

struct RouterViewProps {
    std::shared_ptr<Router> router;
    RouteTransition transition{RouteTransition::Fade};
    bool has_transition_override{false};
    float transition_duration{0.18f};
};

class RouterView : public FluentMixin<RouterView, RenderRouterView> {
public:
    RouterView() = default;
    explicit RouterView(std::shared_ptr<Router> router) { m_props.router = std::move(router); }

    RouterView& transition(RouteTransition t) & noexcept { ///< 设置页面转场动画类型（None / Fade / SlideHorizontal）
        m_props.transition = t;
        m_props.has_transition_override = true;
        return *this;
    }
    RouterView&& transition(RouteTransition t) && noexcept { transition(t); return std::move(*this); }

    KTUI_FLUENT_PROP_NOEXCEPT(RouterView, m_props.transition_duration, transition_duration, float) ///< 页面转场动画持续时间（秒）

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    RouterViewProps m_props;
};

class RouterViewWidget : public Widget {
public:
    explicit RouterViewWidget(const RouterViewProps& desc) : m_desc(desc) {}
    explicit RouterViewWidget(RouterViewProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderRouterView>();
        apply_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto rv = std::static_pointer_cast<RenderRouterView>(node)) {
            apply_to_node(rv);
        }
        apply_bindings(node);
    }

private:
    void apply_to_node(const std::shared_ptr<RenderRouterView>& node) {
        node->set_transition_duration(m_desc.transition_duration);
        if (m_desc.has_transition_override) {
            node->set_transition_override(m_desc.transition);
        }
        node->set_router(m_desc.router);
    }

    RouterViewProps m_desc;
};

KTUI_NOINLINE inline RouterView::operator WidgetPtr() const& {
    return finalize_widget(make_widget<RouterViewWidget>(m_props));
}
KTUI_NOINLINE inline RouterView::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<RouterViewWidget>(std::move(m_props)));
}

} // namespace ktui
