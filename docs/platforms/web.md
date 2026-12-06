# WebAssembly（WebGPU / Canvas 2D）

KerneTile 可通过 Emscripten 编译为高性能 WebAssembly 应用，在线体验地址：[https://laster-dev.github.io/KerneTile/](https://laster-dev.github.io/KerneTile/)。

## 安装 Emscripten SDK

推荐使用 `3.1.56` 或更高版本：

```powershell
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
.\emsdk install 3.1.56
.\emsdk activate 3.1.56 --permanent
```

## 构建与本地预览

```powershell
emcmake cmake -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-web --target ktui_gallery
```

Windows 下也可直接运行仓库自带的 `scripts/build_web.bat` 与 `scripts/run_web.bat` 自动编译并启动本地 HTTP 预览服务。

## Web 端核心机制

- **WebGPU 优先 + Canvas 2D 自动回退**：浏览器支持 WebGPU 时异步初始化 GPU Compute 管线；初始化首帧或不支持 WebGPU 的浏览器自动由 CPU 光栅器呈递至 Canvas 2D。
- **视口缩放同步（v2.3.0）**：内置 `ResizeObserver` 监听 `#ktui-stage`，并在 WebGPU 接管及窗口缩放时保持事件画布 CSS 尺寸恒为 `100% × 100%`，彻底解决窗口由小拉大后局部无法点击的问题。
- **原生 IME 与滚轮归一化**：保留隐藏 `<input>` 焦点承接中文/日文/韩文组合输入，并将跨浏览器滚轮增量统一归一化为 `36px / notch`。
- **WASM 体积优化**：Release 默认启用 `-Oz -flto`、`bulk-memory`、`nontrapping-fptoint`、`WASM_BIGINT`、`emmalloc` 与 `-sFILESYSTEM=0`。
