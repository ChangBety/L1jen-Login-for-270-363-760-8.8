// Light, water and world vision (PLAN_LUZ_AGUA.md, F3 to F5b). Each frame only one effect is chosen
// over what goes below CAPA_EFECTOS:
//   underwater: blue tint (1416.img, by rows) and wave;
//   elf or dark elf in the dark: the vision filter (replaces the light);
//   night and dungeons: the brightness map, with the lights of on-screen characters.
// Each effect can be turned off in the configuration (cfg.efecto_*).
// 光照、水和世界视野（PLAN_LUZ_AGUA.md，F3 到 F5b）。每帧只选择一个
// 作用于 CAPA_EFECTOS 之下的内容：
//   水下：蓝色色调（1416.img，按行）和波浪；
//   黑暗中的精灵或黑暗精灵：视野滤镜（取代光照）；
//   夜晚和地下城：亮度图，带屏幕上角色的灯光。
// 每个效果都可以在配置中关闭（cfg.efecto_*）。
#include <algorithm>
#include <cmath>
#include <cstring>
#include "app/app.h"
#include "mundo/luz.h"
#include "recursos/imagen.h"

namespace lin {

namespace {

constexpr int CELDA = 2;          // logical pixels per cell (the original light runs at half resolution)
// 每格的逻辑像素（原版光照以半分辨率运行）。
constexpr int DIA = 86400;        // seconds of a game day (S_GameTime)
// 一个游戏日的秒数（S_GameTime）。

// source.lmp: 16 u32 offsets, 16 (width, height) i32 pairs and the data. The mask of radius r
// is entry r (radius 14 = 312 × 156 cells).
// source.lmp：16 个 u32 偏移，16 对（宽、高）i32 和数据。半径 r 的遮罩
// 是条目 r（半径 14 = 312 × 156 格）。
struct Mascara {
    const u8* px;
    int w, h;
};

bool leer_mascara(Bytes lmp, int radio, Mascara& m) {
    if (radio < 0 || radio > 15 || lmp.size() < 192) return false;
    u32 off;
    i32 w, h;
    std::memcpy(&off, lmp.data() + 4 * radio, 4);
    std::memcpy(&w, lmp.data() + 64 + 8 * radio, 4);
    std::memcpy(&h, lmp.data() + 68 + 8 * radio, 4);
    if (w <= 0 || h <= 0 || off + static_cast<size_t>(w) * h > lmp.size()) return false;
    m = {lmp.data() + off, w, h};
    return true;
}

// The mask runs at half resolution: one entry per cell, not per pixel. It is centered on the
// feet cell (cx, cy) and the maximum is taken with what was already there.
// 遮罩以半分辨率运行：每格一个条目，不是每像素。它以脚部
// 格（cx, cy）为中心，与已有内容取最大值。
void estampar(std::vector<u8>& mascara, int bw, int bh, const Mascara& m, int cx, int cy) {
    const int izq = cx - m.w / 2, arr = cy - m.h / 2;
    const int x0 = std::max(0, izq), x1 = std::min(bw - 1, izq + m.w - 1);
    const int y0 = std::max(0, arr), y1 = std::min(bh - 1, arr + m.h - 1);
    for (int y = y0; y <= y1; ++y) {
        const int my = y - arr;
        for (int x = x0; x <= x1; ++x) {
            u8& d = mascara[static_cast<size_t>(y) * bw + x];
            d = std::max(d, m.px[static_cast<size_t>(my) * m.w + (x - izq)]);
        }
    }
}

// Average of the colored pixels of a row of 1416.img (the transparent one, value 0, does not count).
// 0 if the whole row is transparent.
// 1416.img 一行中带颜色像素的平均值（透明的，值为 0，不计）。
// 整行透明则为 0。
u32 color_de_fila(const ImagenRGBA& img, int y) {
    u32 sr = 0, sg = 0, sb = 0, n = 0;
    for (int x = 0; x < img.ancho; ++x) {
        const u32 p = img.px[static_cast<size_t>(y) * img.ancho + x];
        if (!p) continue;
        sr += p & 0xFF;
        sg += (p >> 8) & 0xFF;
        sb += (p >> 16) & 0xFF;
        ++n;
    }
    return n ? rgba(static_cast<u8>(sr / n), static_cast<u8>(sg / n), static_cast<u8>(sb / n)) : 0;
}

// Per-row color of the water (the gradient is vertical). Transparent rows take the color of the
// previous one, and the topmost ones, that of the first with data (otherwise they would have no tint). It is loaded
// once; if the image is not there, it stays white (no tint).
// 水的逐行颜色（渐变是垂直的）。透明行取前一行的
// 颜色，最上面的行取第一个有数据行的颜色（否则它们没有色调）。它加载
// 一次；如果图像不存在，保持白色（无色调）。
void cargar_agua_filas(App& a) {
    ImagenRGBA img;
    if (!decodificar_img(a.rec.sprite("1416.img"), img) || img.alto <= 0) {
        a.agua_filas.assign(1, BLANCO);
        return;
    }
    u32 primero = 0;
    for (int y = 0; y < img.alto && !primero; ++y) primero = color_de_fila(img, y);
    u32 anterior = primero ? primero : BLANCO;
    a.agua_filas.resize(img.alto);
    for (int y = 0; y < img.alto; ++y) {
        const u32 c = color_de_fila(img, y);
        if (c) anterior = c;
        a.agua_filas[y] = anterior;
    }
}

void aplicar_agua(App& a, u64 ahora, int w, int h, int fase_borracho) {
    if (a.cfg.efecto_agua_tinte) {
        static const u8 uno = 255;
        a.gpu.multiplicar_mundo(&uno, 1, 1, std::max(w, h) + 1, BLANCO, a.agua_filas.data(),
                                static_cast<int>(a.agua_filas.size()));
    }
    // The wave advances one column every 50 ms and makes a full turn every 5 s (see desplazamiento_ola).
    // 波浪每 50 ms 推进一列，每 5 s 转一圈（见 desplazamiento_ola）。
    const int fase_ola = a.cfg.efecto_agua_ola ? static_cast<int>((ahora / 50) % 100) : -1;
    a.gpu.reemplazar_mundo(fase_ola, 0, fase_borracho);
}

// Per-cell brightness: the level LUT over the maximum of the masks of on-screen lights.
// 逐格亮度：屏幕上灯光遮罩最大值之上的等级 LUT。
void aplicar_oscuridad(App& a, int nivel, u32 color, int w, int h) {
    const int bw = (w + CELDA - 1) / CELDA, bh = (h + CELDA - 1) / CELDA;
    const size_t n = static_cast<size_t>(bw) * bh;
    a.luz_mascara.assign(n, 0);
    // The lights are in content coordinates; the mask covers the window grid, in
    // logical world pixels (with world zoom, the interface origin measures origin / zoom).
    // 灯光在内容坐标中；遮罩覆盖窗口网格，以
    // 世界逻辑像素计（世界缩放时，界面原点度量为原点 / 缩放）。
    const float z = a.gpu.zoom_mundo();
    const float ox = a.gpu.origen_x() / z, oy = a.gpu.origen_y() / z;

    const Bytes lmp = a.rec.sprite("source.lmp");
    int suma_radios = 0;
    for (const App::LuzEnPantalla& l : a.luces) {
        if ((suma_radios += l.radio) >= 700) break;  // original cap; the own light goes first in the list
        // 原版上限；自己的灯光在列表中最先。
        Mascara mk;
        if (!leer_mascara(lmp, l.radio, mk)) continue;
        estampar(a.luz_mascara, bw, bh, mk, static_cast<int>(std::lround((l.x + ox) / CELDA)),
                 static_cast<int>(std::lround((l.y + oy) / CELDA)));
    }

    a.luz_brillo.resize(n);
    u8 brillo[256];
    for (int m = 0; m < 256; ++m) brillo[m] = static_cast<u8>(brillo_lut(nivel, m) * 255 / 31);
    for (size_t i = 0; i < n; ++i) a.luz_brillo[i] = brillo[a.luz_mascara[i]];
    a.gpu.multiplicar_mundo(a.luz_brillo.data(), bw, bh, CELDA, color);
}

}  // namespace

void preparar_luz(App& a) {
    cargar_agua_filas(a);
    a.luces.reserve(512);
    // What the largest view of this window asks (zoom x1). Only a window that grows later
    // reserves again, and only once.
    // 此窗口最大视图所需（缩放 x1）。只有后来变大的窗口
    // 才会再次预留，且只一次。
    int pw = 0, ph = 0;
    if (a.ventana) SDL_GetWindowSizeInPixels(a.ventana, &pw, &ph);
    if (pw <= 0 || ph <= 0) return;
    const int bw = (pw + CELDA - 1) / CELDA, bh = (ph + CELDA - 1) / CELDA;
    const size_t n = static_cast<size_t>(bw) * bh;
    a.luz_mascara.reserve(n);
    a.luz_brillo.reserve(n);
    a.gpu.reservar_brillo(bw, bh);
}

// Game clock as 0x4bad30 reads it: the unsigned dword of S_GameTime, values >= 2^31 first shifted in 0x879e0800 (mod 2^32),
// then gmtime. The orb, the light level, the status window indicator and the ambient all use this same value.
// 0x4bad30 读取的游戏时钟：S_GameTime 的无符号 dword，>= 2^31 的值先在 0x879e0800 中移位（模 2^32），
// 然后 gmtime。法球、光照等级、状态窗口指示器和环境都使用这个相同的值。
i64 hora_de_juego(const App& a) {
    if (a.hora_forzada >= 0) return a.hora_forzada;
    const u32 crudo = static_cast<u32>(a.mundo.hora);
    return crudo >= 0x80000000u ? static_cast<u32>(crudo + 0x879e0800u) : crudo;
}

void aplicar_luz(App& a, u64 ahora) {
    const Mundo& m = a.mundo;
    // In logical world pixels, which with world zoom cover more than the interface grid.
    // 以世界逻辑像素计，世界缩放时覆盖的范围比界面网格大。
    const float z = a.gpu.zoom_mundo();
    const int w = static_cast<int>(std::ceil(a.gpu.grid_ancho() / z)), h = static_cast<int>(std::ceil(a.gpu.grid_alto() / z));
    // Drunkenness (S_Liquor 1): the world sways by rows; it goes in the same pass as the wave and vision.
    // 醉酒（S_Liquor 1）：世界逐行摇摆；与波浪和视野在同一趟处理。
    const int fase_borracho = m.jugador.borracho ? static_cast<int>((ahora / 50) % 100) : -1;
    if (m.submarino) {
        aplicar_agua(a, ahora, w, h, fase_borracho);
        return;
    }

    const i64 hora = hora_de_juego(a);
    const int seg = static_cast<int>(hora % DIA);
    const bool lluvia = m.nieve > 0 || m.lluvia > 0;
    int nivel = nivel_ambiente(m.mapa, seg / 60, dia_del_anio(hora), lluvia);
    if (m.jugador.luz_hechizo) nivel = nivel_con_luz_hechizo(nivel);
    // Original: blindness has no overlay image; the world is drawn with light level 0 (0x4626c0).
    // 原版：失明没有叠加图像；世界以光照等级 0 绘制（0x4626c0）。
    if (m.jugador.ceguera && !a.cfg.ui_simple) nivel = 0;
    // A flash effect forces maximum brightness (the day/night updater is skipped while it lasts); blindness is drawn after.
    // 闪光效果强制最大亮度（持续期间跳过昼夜更新器）；失明在之后绘制。
    else if (a.flash_luz_frame && a.frame - a.flash_luz_frame <= 1) nivel = 15;

    // Elf and dark elf: vision replaces light (no lights or brightness map).
    // 精灵和黑暗精灵：视野取代光照（没有灯光或亮度图）。
    const int clase = (a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())) ? a.pjs[a.pj_sel].v[PJ_CLASE] : -1;
    const Vision vis = modo_vision(static_cast<u8>(clase < 0 ? 255 : clase), a.cfg.efecto_infravision, nivel, false,
                                   m.jugador.ceguera, a.infracon, m.jugador.habilidad[4]);
    if (vis != Vision::NINGUNA) {
        a.gpu.reemplazar_mundo(-1, vis == Vision::ELFO ? 1 : 2, fase_borracho);
        return;
    }

    if (fase_borracho >= 0) a.gpu.reemplazar_mundo(-1, 0, fase_borracho);
    u8 tr = 255, tg = 255, tb = 255;
    const bool tinte = tinte_mapa(m.mapa, tr, tg, tb);
    const u32 color = tinte ? rgba(tr, tg, tb) : BLANCO;
    if (!(a.cfg.efecto_luz && nivel < 15)) {
        // Day, or light off: only the map tint, with one cell covering the whole view.
        // 白天，或光照关闭：只有地图色调，用一个格覆盖整个视图。
        if (tinte) {
            static const u8 uno = 255;
            a.gpu.multiplicar_mundo(&uno, 1, 1, std::max(w, h) + 1, color);
        }
        return;
    }
    aplicar_oscuridad(a, nivel, color, w, h);
}

}  // namespace lin
