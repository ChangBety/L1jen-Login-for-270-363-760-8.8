#include "app/item_icon.h"
#include "render/icon_aura.h"

namespace lin {

void draw_item_icon(Gpu& gpu, const RegionAtlas& r, int x, int y, float w, float h, u64 key, u8 bless,
                    bool identified) {
    const u8 kind = identified ? bless_kind(bless) : static_cast<u8>(BLESS_NORMAL);
    const float fx = static_cast<float>(x + r.ox), fy = static_cast<float>(y + r.oy);
    const u64 over = key + 1;  // the low 24 bits of the key are free: above the base icon, below the next depth
    // 键的低 24 位是空闲的：位于基础图标之上、下一深度之下。
    if (kind == BLESS_CURSED) {
        // Original: pixel = icon / 2 + 0x3800 (565), i.e. half brightness plus a constant (58, 0, 0).
        // 原版：像素 = 图标 / 2 + 0x3800（565），即半亮度加一个常量 (58, 0, 0)。
        gpu.dibujar_escalado(r, fx, fy, w, h, key, rgba(128, 128, 128));
        gpu.dibujar_escalado(r, fx, fy, w, h, over, rgba(58, 0, 0), Mezcla::SILUETA_ADITIVA);
        return;
    }
    // Blessed: the halo first lightens what is below and the icon is copied opaque on top (0x44638a), so the icon
    // itself is not lightened: icon over the aura.
    // 祝福：光晕先提亮下方内容，图标再以不透明方式复制到上方（0x44638a），因此图标
    // 本身不会被提亮：图标在光环之上。
    const bool aura_on = kind == BLESS_BLESSED && r.aura_dx != 0 && r.w != 0;
    gpu.dibujar_escalado(r, fx, fy, w, h, aura_on ? over : key, BLANCO);
    if (aura_on) {
        // Blessed, as in the 2009 client (0x445fd0, LUT 0x8f173c: v' = (2v + max) / 3): the icon silhouette shifted
        // +/-2 px and +/-1 px lightens the screen one third toward white each time, a whitish 1-2 px halo around the icon.
        // 祝福，与 2009 客户端一致（0x445fd0，LUT 0x8f173c：v' = (2v + max) / 3）：图标轮廓偏移
        // +/-2 像素和 +/-1 像素，每次将屏幕向白色提亮三分之一，在图标周围形成 1-2 像素的发白光晕。
        RegionAtlas aura = r;
        aura.x = static_cast<u16>(r.x + r.aura_dx);
        aura.w = static_cast<u16>(r.w + AURA_PAD);
        aura.h = static_cast<u16>(r.h + AURA_PAD);
        aura.ox = aura.oy = aura.aura_dx = 0;
        const float sx = w / static_cast<float>(r.w), sy = h / static_cast<float>(r.h);
        const float pad = AURA_PAD / 2;
        gpu.dibujar_escalado(aura, fx - pad * sx, fy - pad * sy, static_cast<float>(aura.w) * sx,
                             static_cast<float>(aura.h) * sy, key, BLANCO, Mezcla::SILUETA);
    }
}

}  // namespace lin
