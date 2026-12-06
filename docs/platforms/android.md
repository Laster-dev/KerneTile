# Android（NDK / Gradle）

仓库根目录内置完整的 `android/` Gradle 工程模板，可直接将 KTUI 应用打包为原生 Android APK。

## 统一响应式架构（无需重写移动端 UI）

- 将 `WindowDesc::custom_titlebar = false`，隐藏桌面标题栏；
- `NavigationView` 自动折叠为顶部工具栏 + 侧滑抽屉；
- `HStack` 与 `SettingsCard` 窄屏自动双行堆叠防挤压；
- 所有交互控件触控热区自动扩展至 `>= 44×44 px`，支持长按 480ms 弹出右键菜单与滚动惯性随时打断。

## 构建方式

1. 安装 Android Studio（含 NDK r26+ 与 CMake 3.22+）；
2. 打开仓库内的 `android/` 目录，或执行：

```bash
cd android
./gradlew assembleRelease
```

## 体积与性能

Android Release 默认开启 Clang + LLD `-Oz`、ThinLTO、ICF、`--gc-sections`、`-fvisibility=hidden` 与 `--strip-all`，中端设备实测稳定运行在 ~89–120 FPS。
