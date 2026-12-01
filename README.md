# KerneTile-Core

KerneTile 2D 瓦片光栅化与 GPU Compute 绘制内核。

## 导出 CMake 目标
- `KerneTile::engine`（`kernetile_engine`）
- `KerneTile::core`（`kernetile_core`）

## 独立编译与测试
```powershell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Release -j 8
ctest --test-dir build -C Release --output-on-failure
```
