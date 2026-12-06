# 创建第一个完整应用

本教程带你从零构建一个符合 **Microsoft WinUI 3 / Fluent 2** 规范的跨平台应用，包含：
- 自定义标题栏与 Windows 11 Mica 云母材质
- 响应式 `NavigationView` 侧边导航栏（窄屏自动折叠）
- `State<T>` 与 `computed(...)` 响应式状态驱动
- 标准 `"__settings__"` 设置路由（深浅色波纹切换、云母材质切换、窗口置顶）

## 引入头文件（按你的接入方式三选一）

::: code-group

```cpp [CMake 源码接入]
#include <string>
#include <ktui/ktui.hpp>
```

```cpp [单文件 C++20 Module (kernetile.ixx)]
#include <string>
import kernetile; // 标准头文件必须位于 import 之前
```

```cpp [双文件 SDK (kernetile.hpp + .cpp)]
#include <string>
#include "kernetile.hpp"
```

:::

::: tip 命名空间规范
业务代码推荐使用显式 `ktui::` 前缀（与单文件 SDK 官方示例一致），避免与 `<windows.h>` 或第三方库中的短名符号产生冲突。
:::

## 完整源码

```cpp
#include <string>
#include <ktui/ktui.hpp> // 或按上方切换为 import kernetile; / #include "kernetile.hpp"

int main() {
    ktui::Application app;

    // 1. 配置主窗口描述符
    ktui::WindowDesc desc;
    desc.title = "KerneTile Starter";
    desc.size = {920.0f, 620.0f};
    desc.min_size = {520.0f, 420.0f};

    auto win = app.create_window(desc);
    if (!win) return 1;
    win->titlebar().set_icon_text("❖");

    // 2. 声明应用级响应式状态（State<T> 可安全按值捕获进 Lambda）
    ktui::State<std::string> nav_selected{"home"};
    ktui::State<int> sub_tab{0};
    ktui::State<int> counter{0};
    ktui::State<bool> is_dark{true};
    ktui::State<bool> always_on_top{false};
    ktui::State<int> backdrop_idx{0}; // 0=Mica, 1=MicaAlt, 2=None

    auto counter_text = ktui::computed([&]() {
        return "当前计数值：" + std::to_string(counter.get());
    }, counter);

    // 3. 构建标准 "__settings__" 设置页
    auto build_settings_page = [&]() -> ktui::WidgetPtr {
        return ktui::ScrollView {
            ktui::Box {
                ktui::VStack {
                    ktui::Text("设置")
                        .font_size(22.0f)
                        .font_weight(ktui::FontWeight::SemiBold),
                    ktui::SettingsCard("应用主题")
                        .description("在浅色与深色 Fluent 2 主题之间平滑波纹切换")
                        .child(
                            ktui::ToggleSwitch("深色模式")
                                .checked(is_dark.get())
                                .on_change([&](bool dark) {
                                    app.set_theme(dark ? ktui::Theme::dark() : ktui::Theme::light());
                                })
                                .bind_two_way(is_dark)
                        ),
                    ktui::SettingsCard("窗口背景材质")
                        .description("调整 Windows 11 原生云母 (Mica) 与纯色背景")
                        .child(
                            ktui::ComboBox {
                                ktui::ComboBoxItem("Mica 云母"),
                                ktui::ComboBoxItem("MicaAlt 深层云母"),
                                ktui::ComboBoxItem("纯色背景")
                            }
                            .selected_index(backdrop_idx.get())
                            .width(160.0f)
                            .on_change([&](int idx, const std::string&) {
                                static constexpr ktui::WindowBackdrop kMap[] = {
                                    ktui::WindowBackdrop::Mica,
                                    ktui::WindowBackdrop::MicaAlt,
                                    ktui::WindowBackdrop::None
                                };
                                if (idx >= 0 && idx < 3) win->set_backdrop(kMap[idx]);
                            })
                            .bind_two_way(backdrop_idx)
                        ),
                    ktui::SettingsCard("窗口置顶")
                        .description("使窗口始终保持在其他窗口最前方")
                        .child(
                            ktui::ToggleSwitch()
                                .checked(always_on_top.get())
                                .on_change([&](bool on) { win->set_always_on_top(on); })
                                .bind_two_way(always_on_top)
                        ),
                    ktui::SettingsExpander("关于本应用")
                        .description("v2.3.0 — 由 KerneTile & KTUI (C++20) 驱动")
                        .expanded(true)
                        .items({
                            ktui::SettingsCard("16×16 脏瓦片同源引擎")
                                .description("支持 D3D12 / Vulkan / Metal / WebGPU 与多线程 SIMD CPU 回退")
                                .is_nested(true)
                        })
                }
                .align_items(ktui::AlignItems::Stretch)
                .spacing(12.0f)
            }
            .padding(20.0f, 28.0f)
        };
    };

    // 4. 构建主页内容
    auto build_home_page = [&]() -> ktui::WidgetPtr {
        return ktui::ScrollView {
            ktui::Box {
                ktui::VStack {
                    ktui::HStack {
                        ktui::Text("主页")
                            .font_size(22.0f)
                            .font_weight(ktui::FontWeight::SemiBold),
                        ktui::Spacer(),
                        ktui::Pivot {
                            ktui::PivotItem("概览"),
                            ktui::PivotItem("活动日志")
                        }
                        .bind_two_way(sub_tab)
                    }
                    .align_items(ktui::AlignItems::Center),

                    ktui::Box {
                        ktui::VStack {
                            ktui::Text()
                                .font_size(16.0f)
                                .font_weight(ktui::FontWeight::SemiBold)
                                .bind(&ktui::RenderText::set_text, counter_text),
                            ktui::HStack {
                                ktui::Button("计数 +1")
                                    .variant(ktui::ButtonVariant::Accent)
                                    .on_click([counter]() mutable {
                                        counter.set(counter.get() + 1);
                                    }),
                                ktui::Button("重置")
                                    .variant(ktui::ButtonVariant::Standard)
                                    .on_click([counter]() mutable {
                                        counter.set(0);
                                    })
                            }
                            .spacing(8.0f)
                        }
                        .spacing(12.0f)
                    }
                    .theme_card(true)
                    .corner_radius(8.0f)
                    .padding(16.0f, 20.0f)
                }
                .align_items(ktui::AlignItems::Stretch)
                .spacing(16.0f)
            }
            .padding(20.0f, 28.0f)
        };
    };

    // 5. 装配 NavigationView 骨架
    win->set_content(
        ktui::NavigationView()
            .menu_items({
                ktui::NavigationViewItem("home", "主页", ktui::NavigationIcon::Home)
            })
            .selected_id("home")
            .pane_title("KerneTile Starter")
            .is_back_button_visible(true)
            .is_settings_visible(true)
            .page_builder([&](const std::string& id) -> ktui::WidgetPtr {
                if (id == "__settings__") return build_settings_page();
                return build_home_page();
            })
            .bind_two_way(nav_selected)
    );

    win->show();
    return app.run();
}
```

## 关键点解析

1. **为什么用 `State<T>` 而不是裸 `Property<T>`？**
   `State<T>` 内部持有引用计数，按值捕获进按钮 `on_click` 或绑定进 `page_builder` 构造的子控件后永不悬空。详见 [State 与 Property 生命周期](/guides/state/state-and-property)。
2. **为什么用 `Pivot` 做局部页签而不是 `SegmentedControl`？**
   按照 WinUI 3 规范，局部内容头部切换使用无边框下划线的 `Pivot`；紧凑卡片内的 2~4 项互斥开关才使用 `SegmentedControl`。
3. **跨端自适应**：将上述代码编译至 WebAssembly 或 Android 时，只需在移动端关闭 `desc.custom_titlebar = false`，`NavigationView` 会自动切换为抽屉式导航。

<RelatedLinks :items="[
  { title: 'v2.0 流式链式 DSL 详解', description: '掌握容器初始化列表、无序链式 Setter 与 DCE 裁剪原理', link: '/guides/layout/fluent-dsl' },
  { title: 'v2.3 三层解耦与可插拔样式', description: '学习如何一行代码将界面切换为自定义设计语言', link: '/guides/styling/pluggable-styles' },
  { title: '控件目录 (Widget Catalog)', description: '浏览全部 46 个核心控件的独立参考页', link: '/widgets/' }
]" />
