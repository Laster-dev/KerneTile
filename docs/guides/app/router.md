# 声明式页面路由与导航栈（Router）

头文件：`<ktui/app/router.hpp>`（已包含在 `<ktui/ktui.hpp>` 与单文件 `kernetile.ixx` 中）

`ktui::Router` 与 `ktui::RouterView` 提供标准化的跨平台页面路由与历史导航栈，将 `NavigationView`、`TabView`、`BreadcrumbBar` 统一串联，并自动桥接 **Web URL Hash/History** 与 **Android 系统返回键**。

## 核心能力

- **路径匹配**：支持静态路径（`/home`）、动态参数（`/users/:id`）、通配路径（`/files/*`）与查询参数（`?tab=logs&sort=desc`）
- **完整历史栈**：`push`、`replace`、`back`、`forward`、`go(delta)`、`can_go_back()`、`can_go_forward()`
- **内置响应式状态**：`current_path_state`、`current_nav_id_state`、`can_go_back_state`、`can_go_forward_state`
- **页面转场动画**：`RouterView` 原生支持 `RouteTransition::Fade`、`SlideHorizontal` 与 `None`
- **跨平台自动桥接**：调用 `router->attach_window(*win)` 即可自动接管 Android 系统返回手势（`SystemBackPhase::Commit`）与 Web 端 `window.location.hash` / `hashchange` 双向同步

## 完整示例

```cpp
auto router = ktui::Router::create("/home");

router->route("/home", [](const ktui::RouteMatch&) -> ktui::WidgetPtr {
    return ktui::Center { ktui::Text("主页") };
}, "主页", "home", ktui::RouteTransition::Fade);

router->route("/users/:id", [](const ktui::RouteMatch& m) -> ktui::WidgetPtr {
    return ktui::VStack {
        ktui::Text("用户 ID：" + m.param("id")),
        ktui::Text("当前标签：" + m.query_param("tab", "profile"))
    }.spacing(8.0f);
}, "用户详情", "users", ktui::RouteTransition::SlideHorizontal);

// 自动桥接 Android 返回键与 Web URL Hash
router->attach_window(*win);

// 挂载声明式路由出口
win->set_content(
    ktui::VStack {
        ktui::HStack {
            ktui::Button("后退")
                .bind(&ktui::RenderButton::set_disabled, ktui::computed([&]() {
                    return !router->can_go_back_state.get();
                }, router->can_go_back_state))
                .on_click([router]() { router->back(); }),
            ktui::Button("查看用户 42")
                .variant(ktui::ButtonVariant::Accent)
                .on_click([router]() { router->push("/users/42?tab=logs"); })
        }.spacing(8.0f),
        ktui::Expanded {
            ktui::RouterView(router)
                .transition(ktui::RouteTransition::SlideHorizontal)
                .transition_duration(0.18f)
        }
    }.spacing(12.0f)
);
```

## 联动 `BreadcrumbBar` / `TabView` / `NavigationView`

- **面包屑**：调用 `router->build_breadcrumbs()` 自动按当前路径段生成 `BreadcrumbItem` 列表，点击节点后调用 `router->push(id)` 即可回跳。
- **多标签**：调用 `router->build_tab_items(open_locations)` 自动解析路由标题生成 `TabViewItem`。
- **侧边导航**：绑定 `router->current_nav_id_state` 与 `router->can_go_back_state`，在 `NavigationView::on_selection_changed` 调用 `router->navigate_by_nav_id(id)`，在 `on_back_requested` 调用 `router->back()`。

<RelatedLinks :items="[
  { title: 'NavigationView 控件', description: '响应式应用主导航骨架', link: '/widgets/navigation/navigation-view' },
  { title: 'BreadcrumbBar 控件', description: '层级路径面包屑导航', link: '/widgets/navigation/breadcrumb-bar' },
  { title: 'TabView 控件', description: '多文档可关闭标签页', link: '/widgets/navigation/tab-view' }
]" />
