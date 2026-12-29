#pragma once

#include <algorithm>
#include <cstdint>

namespace kernetile::compute {

// 仅矩形内的行循环排列。offset 是逻辑首行相对 top 的物理偏移。
struct ScrollRows {
    uint32_t left{}, top{}, right{}, bottom{}, offset{};

    // 位移小于视口高度。露出带不一定会补绘，先按旧映射保存，再按新映射还原。
    template<class Save, class Restore>
    void advance(uint32_t shift, bool down, Save save, Restore restore) {
        const uint32_t height = bottom - top;
        const uint32_t y = down ? top : bottom - shift;
        spans(y, shift, save);
        offset = (offset + (down ? height - shift : shift)) % height;
        spans(y, shift, restore);
    }

    // 目标纹理始终是完整的线性画面，四周原位复制，滚动区最多拆成两段。
    template<class Copy>
    void copy_linear(uint32_t width, uint32_t height, Copy copy) const {
        if (top) copy(0, 0, width, top, 0);
        if (bottom < height) copy(0, bottom, width, height, bottom);
        if (left) copy(0, top, left, bottom, top);
        if (right < width) copy(right, top, width, bottom, top);
        spans(top, bottom - top, [&](uint32_t y, uint32_t row, uint32_t count) {
            copy(left, row, right, row + count, y);
        });
    }

private:
    template<class Copy>
    void spans(uint32_t y, uint32_t count, Copy copy) const {
        uint32_t row = y + offset;
        if (row >= bottom) row -= bottom - top;
        const uint32_t first = std::min(count, bottom - row);
        copy(y, row, first);
        if (first < count) copy(y + first, top, count - first);
    }
};

} // namespace kernetile::compute
