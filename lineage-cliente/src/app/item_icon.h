// Drawing of an item icon with the blessing state of the original client (S3EP1 FUN_00445ac0 at 0x445ac0).
// 原版客户端中带祝福状态的物品图标绘制（S3EP1 FUN_00445ac0，位于 0x445ac0）。
#pragma once
#include "mundo/inventario.h"
#include "render/gpu.h"

namespace lin {

// Draws an inventory icon of w x h logical pixels at (x, y) (the atlas region offset is added here). `bless`
// is the raw protocol value from S_AddItem / S_InvList /
// S_ItemColor. The original shows the blessing state only on the icon, never on the name:
//  - blessed (0): white glow, an inner lighten plus a 1-2 px halo around the silhouette (precomputed aura);
//  - cursed (2): the icon at half brightness plus a constant dark red (58, 0, 0) (16-bit color 0x3800 in 565 mode);
//  - normal (1) and unidentified (3, or `identified` false): plain icon.
// `key` is the draw order key of the plain icon; the glow/tint passes go just above it.
// 在 (x, y) 处绘制一个 w x h 逻辑像素的背包图标（此处会加上图集区域的偏移）。`bless`
// 是来自 S_AddItem / S_InvList /
// S_ItemColor 的原始协议值。原版只在图标上显示祝福状态，从不在名称上显示：
//  - 祝福（0）：白色辉光，内部提亮，外加轮廓周围 1-2 像素的光晕（预计算光环）；
//  - 诅咒（2）：图标半亮度，外加恒定的暗红色 (58, 0, 0)（565 模式下的 16 位颜色 0x3800）；
//  - 普通（1）和未鉴定（3，或 `identified` 为 false）：普通图标。
// `key` 是普通图标的绘制顺序键；辉光/染色遍次就在其上方。
void draw_item_icon(Gpu& gpu, const RegionAtlas& r, int x, int y, float w, float h, u64 key, u8 bless,
                    bool identified = true);
inline void draw_item_icon(Gpu& gpu, const RegionAtlas& r, int x, int y, u64 key, u8 bless, bool identified = true) {
    draw_item_icon(gpu, r, x, y, static_cast<float>(r.w), static_cast<float>(r.h), key, bless, identified);
}

}  // namespace lin
