# Windows 平台与极致体积优化

KerneTile 在 Windows 上可同时兼顾 **极小单文件体积（~500–710 KB）**、**零 VC++ Redistributable 依赖** 与 **极低内存占用（Pure-GDI ~8.2 MB）**。

## D3D12 GPU 合成 vs Pure-GDI 模式

| 维度 | 默认 D3D12 模式 | Pure-GDI 模式（`-DKERNETILE_WINDOWS_PURE_GDI=ON`） |
| :--- | :--- | :--- |
| **渲染后端** | D3D12 Compute Shader + 自动 CPU 回退 | 纯多线程 SIMD CPU 瓦片光栅器 + Win32 GDI |
| **DLL 依赖** | `d3d12.dll` / `dxgi.dll` | **零 D3D12 / DXGI 依赖** |
| **常驻内存** | ~18–28 MB | **~8.2 MB** |
| **单文件体积** | ~530–650 KB | **~500–590 KB** |

## Hybrid CRT 原理（免运行库又省 ~400 KB）

常规 MSVC `/MT` 会将整个 `libucrt.lib`（~350–450 KB）静态塞进 `.exe`。KerneTile 默认采用 **Hybrid CRT**：使用 `/MT` 静态链接体积极小的 `libvcruntime`/`libcpmt`，同时通过 `/NODEFAULTLIB:libucrt.lib ucrt.lib` 动态链接 Windows 10/11 系统自带的 `ucrtbase.dll`，做到零外部运行库依赖且极致精简。

## 单文件 SDK 极致压缩编译命令

### 1. MSVC + `kernetile.ixx`（D3D12 + Hybrid CRT）

```powershell
cl /nologo /std:c++20 /O1 /Ob1 /GL /GF /Gy /Gw /GS- /Zc:inline /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 /interface /c kernetile.ixx
cl /nologo /std:c++20 /O1 /Ob1 /GL /GF /Gy /Gw /GS- /Zc:inline /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 main.cpp kernetile.obj /Fe:app.exe /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /LTCG /OPT:REF /OPT:ICF=5 /INCREMENTAL:NO /NODEFAULTLIB:libucrt.lib ucrt.lib
```

### 2. MSVC + Pure-GDI（~8.2 MB RAM）

在编译 `kernetile.ixx` 时追加 `/DKERNETILE_PURE_GDI=1`。

### 3. Clang-CL + `kernetile.cpp`（极限压缩 ~420–520 KB）

```powershell
clang-cl /nologo /std:c++20 /MT /GS- /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 -Oz -flto -ffunction-sections -fdata-sections -fmerge-all-constants -fno-asynchronous-unwind-tables -fno-unwind-tables main.cpp kernetile.cpp /Fe:app.exe /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /OPT:REF /OPT:ICF /INCREMENTAL:NO /NODEFAULTLIB:libucrt.lib ucrt.lib
```

::: warning 业务代码防膨胀提示
避免在 UI 源码中引入 `<iostream>`、`<sstream>`、`<regex>`、`<filesystem>`（仅 `<iostream>` + `<regex>` 即可膨胀 +200–400 KB）；优先使用 `<cstdio>`（`std::snprintf`）、`<string_view>`、`<charconv>` 与 `<cmath>`。
:::
