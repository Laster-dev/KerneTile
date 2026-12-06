---
layout: home

hero:
  name: KerneTile (KTUI)
  text: C++20 跨平台声明式 UI 框架文档
  tagline: Fluent 2 / WinUI 3 高工艺渲染 · v2.3 全量三层解耦可插拔样式 · Hybrid CRT ~500 KB 极致体积 · 五端同源
  actions:
    - theme: brand
      text: 开始学习
      link: /get-started/
    - theme: alt
      text: 浏览控件目录
      link: /widgets/
    - theme: alt
      text: C++ API 参考
      link: /api/
    - theme: alt
      text: 在线 Web 展厅 ↗
      link: https://laster-dev.github.io/KerneTile/
---

<div class="vp-doc" style="max-width: 1152px; margin: 0 auto; padding: 0 24px 64px;">

## 按路径快速探索

<DocCardGrid :columns="3" :items="[
  {
    title: '入门与安装',
    badge: '5 分钟上手',
    description: '支持 CMake FetchContent、单文件 C++20 Module (kernetile.ixx) 与双文件 SDK 三种接入方式，快速运行首个 WinUI 3 应用。',
    link: '/get-started/'
  },
  {
    title: '核心开发指南',
    badge: '6 大专题',
    description: '系统掌握流式链式 DSL、约束传递布局、State/Derived 响应式绑定、事件焦点、拖拽浮层与自定义 RenderBox。',
    link: '/guides/'
  },
  {
    title: 'v2.3 可插拔样式系统',
    badge: 'NEW',
    description: '全部 45 个视觉控件彻底分离 Data / Style / Logic 三层，零 RTTI 支持全局、局部作用域与单控件热替换视觉语言。',
    link: '/guides/styling/pluggable-styles'
  },
  {
    title: '控件目录 (Widget Catalog)',
    badge: '46 篇独立页',
    description: '按 8 大分类整理全部核心控件，一控件一独立页，涵盖适用场景、C++20 示例、完整属性表与 I*Style 定制方式。',
    link: '/widgets/'
  },
  {
    title: 'C++ API 参考',
    badge: 'All Classes',
    description: '按命名空间与模块查阅核心类签名、All C++ Classes 字母表索引、头文件定位与生命周期契约。',
    link: '/api/'
  },
  {
    title: '跨平台与极致体积',
    badge: '5 大平台',
    description: 'Windows (D3D12 / Pure-GDI / Hybrid CRT)、WebAssembly (WebGPU)、Android、Linux、macOS 与 F12 DevTools 调试指南。',
    link: '/platforms/'
  }
]" />

## 一分钟代码概览

KerneTile v2.0 采用 **SwiftUI / Flutter 风格流式链式 DSL**：最核心参数进构造、容器直接 `{ ... }` 装载子控件、属性与响应式绑定 `.bind()` / `.bind_two_way()` 无序链式编写，零包装堆分配。

::: code-group

```cpp [CMake / 源码模式]
#include <string>
#include <ktui/ktui.hpp>

int main() {
    ktui::Application app;
    ktui::WindowDesc desc;
    desc.title = "Hello KerneTile";
    desc.size = {520.0f, 320.0f};

    auto win = app.create_window(desc);
    if (!win) return 1;

    ktui::State<int> count{0};
    auto label = ktui::computed([&]() {
        return "点击次数：" + std::to_string(count.get());
    }, count);

    win->set_content(
        ktui::Center {
            ktui::Box {
                ktui::VStack {
                    ktui::Text().font_size(20.0f).bind(&ktui::RenderText::set_text, label),
                    ktui::Button("计数 +1")
                        .variant(ktui::ButtonVariant::Accent)
                        .on_click([count]() mutable { count.set(count.get() + 1); })
                }
                .spacing(14.0f)
                .align_items(ktui::AlignItems::Center)
            }
            .theme_card(true)
            .padding(24.0f, 36.0f)
        }
    );

    win->show();
    return app.run();
}
```

```cpp [单文件 C++20 Module (kernetile.ixx)]
#include <string>
import kernetile; // 标准头文件必须放在 import kernetile 之前

int main() {
    ktui::Application app;
    ktui::WindowDesc desc;
    desc.title = "Single-File Module";
    desc.size = {480.0f, 300.0f};

    auto win = app.create_window(desc);
    if (!win) return 1;

    win->set_content(
        ktui::Center {
            ktui::Button("Hybrid CRT 单文件仅 ~530 KB")
                .variant(ktui::ButtonVariant::Accent)
        }
    );

    win->show();
    return app.run();
}
```

```cpp [双文件 SDK (kernetile.hpp + .cpp)]
#include "kernetile.hpp"

int main() {
    ktui::Application app;
    ktui::WindowDesc desc;
    desc.title = "Dual-File SDK";
    desc.size = {480.0f, 300.0f};

    auto win = app.create_window(desc);
    if (!win) return 1;

    win->set_content(
        ktui::Center {
            ktui::Button("零外部依赖 · 跨平台 C++20")
                .variant(ktui::ButtonVariant::Accent)
        }
    );

    win->show();
    return app.run();
}
```

:::

</div>
