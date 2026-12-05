// World map objects (S_UseMap, opcode USEMAP). Using a map object (ids 40373..40390) makes the server send
// the object's objid and a map number (1..18). The 2009 US client (S3EP1U.bin) handles it at 0x48e0b0:
// it looks for the object in the inventory (0x44c110), stores `number - 1` in the object of the map window
// (global 0x816b08, class vtable 0x4f1aac) and opens it (0x4d0f30). The window (drawn at 0x46ba90):
//  - the image is that of Sprite.pak table[number - 1] at 0x6de444:
//    1296 1305 1307 1309 1303 1312 1311 1302 1304 1295 1293 1306 1308 1310 1301 1294 1292 1417
//    (380x230 each, except 1294 = 1478x825 and 1301 = 500x320);
//  - no frame: the image alone is cropped to a 311x215 view (the size of the "0.alp" mask,
//    Sprite.pak; its soft edge alpha is not reproduced, only its size and its zero pixels), drawn at the
//    window position, which starts at 0,0 of the game surface;
// 世界地图物品（S_UseMap，操作码 USEMAP）。使用地图物品（id 40373..40390）会让服务器发送
// 该物品的 objid 和地图编号（1..18）。2009 美国客户端（S3EP1U.bin）在 0x48e0b0 处理它：
// 在背包中查找该物品（0x44c110），把 “编号 - 1” 存入地图窗口的对象
// （全局 0x816b08，类 vtable 0x4f1aac）并打开它（0x4d0f30）。窗口（由 0x46ba90 绘制）：
//  - 图像是 Sprite.pak 中 0x6de444 处 table[编号 - 1] 的图像：
//    1296 1305 1307 1309 1303 1312 1311 1302 1304 1295 1293 1306 1308 1310 1301 1294 1292 1417
//    （每个 380x230，除了 1294 = 1478x825 和 1301 = 500x320）；
//  - 没有边框：图像本身裁剪为 311x215 的视图（“0.alp” 遮罩的尺寸，
//    Sprite.pak；不重现其柔和边缘 alpha，只重现其尺寸和零像素），绘制在
//    窗口位置，从游戏画面的 0,0 开始；
//  - dragging: a left drag that starts inside the window rect (54,45) 200x125 moves the window
//    (the callback 0x46afc0 adds the mouse delta to the window position; no limits);
//  - a right double click (WM_RBUTTONDBLCLK) inside the window rect (39,30)-(245,170)
//    closes it (0x46c1b0); a left or right press there only brings it to the front. There is no Escape handler;
//  - when the player's map is the one shown by the image, the image shifts to center the player (the
//    view follows it, bounded to the image) and the marker is drawn, image 1297 + frame. If not, the
//  - 拖动：在窗口矩形 (54,45) 200x125 内开始的左键拖动移动窗口
//    （回调 0x46afc0 把鼠标增量加到窗口位置；无限制）；
//  - 窗口矩形 (39,30)-(245,170) 内的右键双击（WM_RBUTTONDBLCLK）
//    关闭它（0x46c1b0）；在那里的左/右键按下只把它带到前面。没有 Escape 处理程序；
//  - 当玩家所在地图正是图像显示的地图时，图像移动以居中玩家（
//    视图跟随它，限制在图像内），并绘制标记，图像 1297 + 帧。否则
//    shift is 0 and there is no marker. The frame goes 0,1,2 every 250 ms (timer 0xfa, 0x46af90). The marker is
//    drawn only when it is strictly inside the view and the mask pixel below is not zero. Its position:
//    world coordinates relative to an anchor per image (tables below, built at 0x46acc0 and 0x46ae30):
//      dx = x - A[n], dy = y - B[n]; a = dx * 30 / 64, b = dy * 30 / 64 (truncated toward zero);
//      X = C[n] + a + b, Y = D[n] + (b - a) / 2          (image pixels)
//    drawn with its top-left corner at (window + X - OX[frame] - pan_x, window + Y - image height - pan_y).
//    仅在严格位于视图内且下方遮罩像素不为零时绘制。其位置：
//    相对于每幅图像锚点的世界坐标（下方表格，由 0x46acc0 和 0x46ae30 建立）：
//      dx = x - A[n]，dy = y - B[n]；a = dx * 30 / 64，b = dy * 30 / 64（向零截断）；
//      X = C[n] + a + b，Y = D[n] + (b - a) / 2          （图像像素）
//    以其左上角在（窗口 + X - OX[帧] - pan_x，窗口 + Y - 图像高度 - pan_y）绘制。
#include <algorithm>
#include <vector>
#include "app/app.h"

namespace lin {

namespace {

constexpr int MAP_COUNT = 18;
// Sprite.pak image of each map number (index = number - 1), the table at 0x6de444 of the original.
// 每个地图编号的 Sprite.pak 图像（索引 = 编号 - 1），原版 0x6de444 处的表格。
constexpr u32 MAP_IMAGE[MAP_COUNT] = {1296, 1305, 1307, 1309, 1303, 1312, 1311, 1302, 1304,
                                      1295, 1293, 1306, 1308, 1310, 1301, 1294, 1292, 1417};
// World-image anchors per image index: {A, B, C, D}. A, B: world cell x, y (0x816a78, 0x816a7c, set at
// 0x46acc0); C, D: the image pixel of that cell (0x8169e8, 0x8169ec, set at 0x46ae30).
// 按图像索引的世界-图像锚点：{A, B, C, D}。A、B：世界格 x、y（0x816a78、0x816a7c，由
// 0x46acc0 设置）；C、D：该格的图像像素（0x8169e8、0x8169ec，由 0x46ae30 设置）。
struct Anchor {
    int a, b, c, d;
};
constexpr Anchor ANCHOR[MAP_COUNT] = {
    {32632, 32983, 221, 93},  {32560, 32726, 125, 151}, {33014, 32785, 143, 128}, {32655, 32523, 218, 182},
    {33136, 32244, 188, 93},  {32865, 33251, 252, 74},  {32865, 33251, 38, 152},  {33136, 32244, 1, 149},
    {33505, 32735, 177, 115}, {32818, 32745, 195, 110}, {32688, 32870, 220, 110}, {33443, 33493, 200, 160},
    {33714, 32498, 264, 136}, {34035, 32178, 102, 108}, {34217, 33134, 278, 138}, {32614, 32696, 284, 562},
    {32753, 32905, 191, 129}, {32280, 33066, 98, 175}};
constexpr int MARKER_IMAGE = 1297, MARKER_FRAMES = 3, MARKER_MS = 250;
constexpr int MARKER_OX[MARKER_FRAMES] = {11, 6, 7};  // ebp-0x20.. at 0x46ba90
// ebp-0x20.. 在 0x46ba90。
constexpr int DEFAULT_MASK_W = 311, DEFAULT_MASK_H = 215;
// Rects relative to the window: drag (arguments of 0x46b0db) and close/hit (0x46c1b0).
// 相对于窗口的矩形：拖动（0x46b0db 的参数）和关闭/命中（0x46c1b0）。
constexpr int DRAG_X = 54, DRAG_Y = 45, DRAG_W = 200, DRAG_H = 125;
constexpr int HIT_X0 = 39, HIT_Y0 = 30, HIT_X1 = 245, HIT_Y1 = 170;

struct Mask {
    int w = DEFAULT_MASK_W, h = DEFAULT_MASK_H;
    std::vector<u8> px;  // empty: every pixel counts
    // 空：每个像素都算。
};

const Mask& mask(const App& a) {
    static Mask m;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        const Bytes b = a.rec.sprite("0.alp");  // u16 w, u16 h, then w*h bytes of alpha
        // u16 宽，u16 高，然后 w*h 字节的 alpha。
        if (b.size() >= 4) {
            const int w = b[0] | b[1] << 8, h = b[2] | b[3] << 8;
            if (w > 0 && h > 0 && b.size() >= 4 + static_cast<size_t>(w) * h) {
                m.w = w;
                m.h = h;
                m.px.assign(b.begin() + 4, b.begin() + 4 + static_cast<size_t>(w) * h);
            }
        }
    }
    return m;
}

// Is the player's map shown in image `idx`? (0x46bbb3 / 0x46bf3c)
// 玩家的地图显示在图像 `idx` 中吗？（0x46bbb3 / 0x46bf3c）
bool player_on_picture(MapId map, int idx) {
    switch (map) {
    case 4: return idx != 9 && idx != 10 && idx != 0 && idx != 16 && idx != 17;
    case 0x44: return idx == 9;
    case 0x45: return idx == 10;
    case 0x130: return idx == 16;
    case 0: return idx == 0;
    case 0x1b8: return idx == 17;
    default: return false;
    }
}

// Truncated division of 30 * v by 64, like the original's cdq / and 0x3f / add / sar 6.
// 30 * v 除以 64 的截断除法，如原版的 cdq / and 0x3f / add / sar 6。
int scale30(int v) {
    const int p = v * 30;
    return (p + (p < 0 ? 63 : 0)) >> 6;
}

struct Marker {
    bool on_map = false;
    int x = 0, y = 0;  // picture pixels
    // 图像像素。
};

Marker marker_of(const App& a, int idx) {
    Marker r;
    if (!player_on_picture(a.mundo.mapa, idx)) return r;
    const TablaObjetos& o = a.mundo.objetos;
    const Slot s = o.buscar(a.mundo.jugador.id);
    if (s == SIN_SLOT) return r;
    const Anchor& k = ANCHOR[idx];
    const int px = scale30(o.col<O_X>()[s] - k.a), py = scale30(o.col<O_Y>()[s] - k.b);
    const int d = py - px;
    r.on_map = true;
    r.x = k.c + py + px;
    r.y = k.d + d / 2;  // C++ division truncates toward zero, like the original
    // C++ 除法向零截断，如原版。
    return r;
}

}  // namespace

void eventos_mapa(App& a, const Evento& e) {
    if (e.tipo != Ev::USAR_MAPA) return;
    MapaItem& m = a.mapa_item;
    const int n = e.v[0];
    if (n < 1 || n > MAP_COUNT) return;
    m = {};  // the window opens at 0,0 of the game surface
    // 窗口在游戏画面的 0,0 打开。
    m.numero = n;
    m.objeto = e.id;
}

bool sobre_mapa(const App& a) {
    const MapaItem& m = a.mapa_item;
    if (!m.numero) return false;
    if (m.arrastrando) return true;
    return ui::sobre(a.entrada, m.x + HIT_X0, m.y + HIT_Y0, HIT_X1 - HIT_X0, HIT_Y1 - HIT_Y0) ||
           ui::sobre(a.entrada, m.x + DRAG_X, m.y + DRAG_Y, DRAG_W, DRAG_H);
}

void dibujar_mapa_item(App& a) {
    MapaItem& m = a.mapa_item;
    if (!m.numero) return;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const int idx = m.numero - 1;
    const RegionAtlas full = g.img(MAP_IMAGE[idx]);  // copy: other loads may move the cache
    // 副本：其他加载可能移动缓存。
    if (!full.valida()) return;                      // still loading
    // 仍在加载。
    const Mask& mk = mask(a);
    const u64 kf = clave_orden(CAPA_UI, 76);

    // Right double click inside the hit rect closes it; any press there is consumed (sobre_mapa).
    // 命中矩形内的右键双击关闭它；那里的任何按下都被消耗（sobre_mapa）。
    if (e.doble_derecho && ui::sobre(e, m.x + HIT_X0, m.y + HIT_Y0, HIT_X1 - HIT_X0, HIT_Y1 - HIT_Y0)) {
        m = {};
        return;
    }
    // Drag: moves the window by the mouse delta (no limits, like 0x46afc0).
    // 拖动：按鼠标增量移动窗口（无限制，如 0x46afc0）。
    if (e.pulsado && ui::sobre(e, m.x + DRAG_X, m.y + DRAG_Y, DRAG_W, DRAG_H)) {
        m.arrastrando = true;
        m.ult_x = e.mx;
        m.ult_y = e.my;
    }
    if (m.arrastrando && e.presionado) {
        m.x += e.mx - m.ult_x;
        m.y += e.my - m.ult_y;
        m.ult_x = e.mx;
        m.ult_y = e.my;
    }
    if (!e.presionado) m.arrastrando = false;

    // Shift: centered on the player when its map is the image's; if not, 0.
    // 移动：当玩家所在地图是图像的地图时居中玩家；否则为 0。
    const Marker pm = marker_of(a, idx);
    int pan_x = 0, pan_y = 0;
    if (pm.on_map) {
        pan_x = std::clamp(pm.x - mk.w / 2, 0, std::max(0, full.w - mk.w));
        pan_y = std::clamp(pm.y - mk.h / 2, 0, std::max(0, full.h - mk.h));
    }
    // The visible part of the image through the mask (soft edges), redone only when the view moves.
    // 通过遮罩的图像可见部分（柔和边缘），仅在视图移动时重做。
    if (!mk.px.empty()) {
        const RegionAtlas& part = g.img_mascara(MAP_IMAGE[idx], pan_x, pan_y, mk.px.data(), mk.w, mk.h);
        if (!part.valida()) return;  // still building
        // 仍在构建。
        g.gpu().dibujar(part, m.x, m.y, kf + 1);
    } else {
        RegionAtlas part = full;  // no mask file: a plain crop
        // 无遮罩文件：普通裁剪。
        const u32 k = full.escala_texel();
        part.x = static_cast<u16>(full.x + static_cast<u32>(pan_x) * k);
        part.y = static_cast<u16>(full.y + static_cast<u32>(pan_y) * k);
        part.w = static_cast<u16>(std::min(mk.w, full.w - pan_x));
        part.h = static_cast<u16>(std::min(mk.h, full.h - pan_y));
        part.ox = part.oy = 0;
        part.aura_dx = 0;
        g.gpu().dibujar(part, m.x, m.y, kf + 1);
    }

    if (!pm.on_map) return;
    const int vx = pm.x - pan_x, vy = pm.y - pan_y;  // marker in view coordinates
    // 视图坐标中的标记。
    if (vx <= 0 || vx >= mk.w || vy <= 0 || vy >= mk.h) return;
    if (!mk.px.empty() && mk.px[static_cast<size_t>(vy) * mk.w + vx] == 0) return;
    const int frame = static_cast<int>(e.ahora_ms / MARKER_MS % MARKER_FRAMES);
    RegionAtlas mr = g.img(MARKER_IMAGE + frame);
    if (!mr.valida()) return;
    mr.ox = mr.oy = 0;
    mr.aura_dx = 0;
    g.gpu().dibujar(mr, m.x + vx - MARKER_OX[frame], m.y + vy - mr.h, kf + 2);
}

}  // namespace lin
