# 跨线程 UI 派发（Dispatcher）

与 WPF、Flutter 和 Qt 一样，KTUI 采用**单线程 UI 亲和模型**：所有 `RenderNode` 变更、`Window` 操作及绑定了 UI 的 `State<T>::set()` 都必须在 **UI 主线程** 上执行。

## 使用 `app.dispatcher().post(...)`

在后台工作线程执行耗时计算、磁盘 IO 或网络请求后，通过 `app.dispatcher().post(fn)` 将回调安全投递到 UI 主线程队列：

```cpp
ktui::State<std::string> status{"空闲"};
ktui::State<bool> loading{false};

ktui::Button("拉取远端数据")
    .variant(ktui::ButtonVariant::Accent)
    .bind(&ktui::RenderButton::set_loading, loading)
    .on_click([&app, status, loading]() mutable {
        loading.set(true);
        status.set("正在请求...");

        std::thread([&app, status, loading]() mutable {
            // 在后台线程执行耗时任务
            std::string payload = perform_http_request();

            // 切回 UI 主线程更新状态
            app.dispatcher().post([status, loading, payload = std::move(payload)]() mutable {
                status.set("完成：" + payload);
                loading.set(false);
            });
        }).detach();
    });
```

## 工作原理与特性

- **线程安全无锁/轻量队列**：`Dispatcher` 内部采用 `LightMutex` 保护任务队列，投递开销极低。
- **即时唤醒休眠事件循环**：当界面静止休眠（0% CPU）时，`post(...)` 会立即发送平台原生唤醒信号（Win32 `PostMessage` / Linux `eventfd` / macOS GCD / Android `ALooper` / Web `rAF`），确保后台结果毫秒级呈现在屏幕上。
- **状态安全捕获**：配合按值捕获的 `State<T>`，即使发起请求的子页面已被切换销毁，回调也不会发生野指针崩溃。

<RelatedLinks :items="[
  { title: 'App & Window API 参考', description: '查阅 Application 与 Dispatcher 接口定义', link: '/api/app' },
  { title: 'State 与 Property 生命周期', description: '了解 State 按值跨线程捕获的安全机制', link: '/guides/state/state-and-property' }
]" />
