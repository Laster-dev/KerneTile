#pragma once

// ==============================================================================
// KTUI - 现代化极简 C++20 声明式桌面 UI 框架 (单头文件全功能导出)
// 特性：
// 1. SwiftUI / Flutter 风格 C++20 流式链式 DSL（容器直接 {} 装子控件，属性一律无序 .prop(...) 链式设置）
// 2. 桌面级高信息密度与硬朗微圆角美学 (2~4px 紧凑圆角，4~8px 紧凑间距，杜绝移动端大圆角)
// 3. 响应式双向数据绑定 (Property / Computed / ObservableList)
// 4. 解析物理弹簧动画引擎 (二阶常微分闭式解，C1 连续极速打断)
// 5. 跨平台抽象层与 Headless 自动化测试支持
// 6. 双通道 Flex 弹性布局引擎与侵入式四指针双向链表场景图 (Relayout Boundary 隔离)
// 7. 双级脏区自适应合成管线，无缝对接 KerneTile 16x16 瓦片分箱与 GPGPU 2D 计算着色器
// ==============================================================================

// 跨平台抽象与类型
#include <ktui/core/strings.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/pal/platform_backend.hpp>
#include <ktui/pal/clipboard.hpp>
#include <ktui/pal/file_dialog.hpp>
#include <ktui/pal/system_tray.hpp>
#include <ktui/pal/font_resolver.hpp>

// 响应式数据绑定与状态管理
#include <ktui/binding/property.hpp>
#include <ktui/binding/computed.hpp>
#include <ktui/binding/observable_list.hpp>
#include <ktui/binding/binding.hpp>

// 物理弹簧动画系统
#include <ktui/animation/spring_curve.hpp>
#include <ktui/animation/spring_presets.hpp>
#include <ktui/animation/animation.hpp>
#include <ktui/animation/animation_controller.hpp>
#include <ktui/animation/frame_clock.hpp>
#include <ktui/animation/hero_transition.hpp>
#include <ktui/animation/spring_caret.hpp>
#include <ktui/animation/tactile_press.hpp>

// 设计令牌与主题级联系统
#include <ktui/theme/color_palette.hpp>
#include <ktui/theme/design_tokens.hpp>
#include <ktui/theme/theme.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/theme/style_registry.hpp>

// 全局应用宿主与窗口调度
#include <ktui/app/dispatcher.hpp>
#include <ktui/app/application.hpp>
#include <ktui/app/ui_inspector.hpp>
#include <ktui/app/window.hpp>
#include <ktui/app/router.hpp>

// 布局与场景树核心
#include <ktui/layout/box_constraints.hpp>
#include <ktui/layout/flex_types.hpp>
#include <ktui/layout/flex_engine.hpp>
#include <ktui/tree/render_node.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/tree/render_flex.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/popup_handle.hpp>

// 事件与焦点管线 (Flutter 对齐架构)
#include <ktui/event/keyboard_keys.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/event/text_input_client.hpp>
#include <ktui/event/hit_test_tree.hpp>
#include <ktui/event/pointer_router.hpp>
#include <ktui/event/pointer_signal_resolver.hpp>
#include <ktui/event/gesture_arena.hpp>
#include <ktui/event/gesture_recognizer.hpp>
#include <ktui/event/hardware_keyboard.hpp>
#include <ktui/event/mouse_tracker.hpp>
#include <ktui/event/event_dispatcher.hpp>
#include <ktui/event/focus_tree.hpp>

// 渲染合成与绘制上下文
#include <ktui/presentation/paint_context.hpp>

// SwiftUI / Flutter 风格流式链式桌面控件库 (由 widgets/widgets.hpp 统一总管)
#include <ktui/widgets/widgets.hpp>
