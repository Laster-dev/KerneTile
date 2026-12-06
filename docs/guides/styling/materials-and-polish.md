# 高工艺渲染与表面材质

KerneTile 在内核层默认开启多项视觉工艺细节，使 2D 桌面与移动端界面在任意 DPI 缩放比例下都具备接近原生 Fluent 2 的锐利质感。

## 窗口级渲染工艺开关

以下选项可在 `WindowDesc` 初始化时配置，或运行期在 `Window` 上动态切换：

| 选项 | 默认值 | 视觉作用 |
| :--- | :--- | :--- |
| **G2 连续超椭圆圆角（Squircle）** | 开启 | 内置连续曲率超椭圆数学模型，圆角与直边过渡自然无生硬折痕 |
| `dithering_enabled`（IGN 梯度抖动） | `true` | 在暗色渐变与高斯模糊区域注入交错梯度噪点，彻底消除 8-bit 色带断层 |
| `pixel_snapping_enabled`（物理像素对齐） | `true` | 在 125% / 150% / 175% 分数 DPI 下将 1px 描边与布局边缘对齐至物理像素网格 |
| `font_gamma_enabled`（字体伽马与笔画增粗） | `true` | 线性空间亚像素混合 + Stem Darkening，深色模式下小号中文清晰饱满不发细 |
| `acrylic_grain_enabled`（亚克力微颗粒） | `false` | 按需开启细腻的亚克力磨砂颗粒纹理 |

```cpp
win->set_dithering_enabled(true);
win->set_pixel_snapping_enabled(true);
win->set_font_gamma_enabled(true);
win->set_acrylic_grain_enabled(false);
```

## 控件级微交互与表面修饰

- **`.theme_card(true)`**（`Box`）：自动填充 Fluent 2 卡片底色、1px 描边与顶部高光边。
- **`.pointer_reveal(true)`**（`Button`、`Box`、`ComboBox`、`SettingsCard`、`NavigationView`）：鼠标掠过时沿边框与表面呈现 WinUI 3 光晕跟随。
- **`.tactile_press(true)`**（`Button`、`ToggleButton`、`DropDownButton`、`Box`）：按压时触发物理弹簧微缩放与按压点微倾斜。
- **`.inset_shadow(true)`**（`ToggleSwitch`、`SegmentedControl`、`TextBox`、`Box`）：呈现精致的凹槽内阴影层次。
- **`.directional_rim(true)`**（`Box`、`SettingsCard`）：强化光源方向性高光边框。

<RelatedLinks :items="[
  { title: '自定义标题栏与云母材质', description: '配置 WindowBackdrop::Mica 与 MicaAlt', link: '/guides/app/titlebar-and-backdrop' },
  { title: 'Box 视觉盒容器', description: '查阅全部表面材质与圆角阴影修饰方法', link: '/widgets/layout/box' }
]" />
