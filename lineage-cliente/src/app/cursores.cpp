// Game cursors, as in the original client. The originals are monochrome 32x32 RT_CURSOR resources
// (ids 1..17) inside the game binary (S3EP1U.bin, otherwise S3EP1.bin / Lineage.exe), read at
// runtime with recursos/pe_resources and created with SDL_CreateCursor (data/mask bits, so inverted
// pixels work), scaled by the game's integer zoom and recreated when it changes.
// Role -> resource id (chosen by comparing with the reference video; the default pointer in
// the video is the pointing white hand): hand 2, sword 6, target ring 8, talk 7 ("?"), shop 13.
// If the binary or a resource is missing, the hand-drawn cursors below are used instead (16x16 art, like
// system color cursors).
// 游戏光标，与原版客户端一致。原版是游戏二进制文件（S3EP1U.bin，否则 S3EP1.bin / Lineage.exe）内的
// 单色 32x32 RT_CURSOR 资源（id 1..17），运行时用 recursos/pe_resources 读取，并用
// SDL_CreateCursor 创建（数据/掩码位，因此反色像素可用），按游戏的整数缩放放大，缩放变化时重建。
// 角色 -> 资源 id（通过与参考视频对比选出；视频中的默认指针是
// 指向的白色手）：手 2、剑 6、目标环 8、对话 7（“?”）、商店 13。
// 若缺少二进制或资源，则改用下方手绘光标（16x16 美术，如同
// 系统彩色光标）。
#include <algorithm>
#include <cmath>
#include "app/app.h"
#include "plataforma/archivo_mapeado.h"
#include "recursos/pe_resources.h"

namespace lin {

namespace {

// Palette: K outline, Y/y light/dark gold, W/G/g light/medium/dark steel, B leather, R/r light/dark
// red, P pink (lip gloss).
// 调色板：K 轮廓，Y/y 浅/深金色，W/G/g 浅/中/深钢色，B 皮革，R/r 浅/深红，
// P 粉色（嘴唇光泽）。
u32 color(char c) {
    switch (c) {
    case 'K': return rgba(24, 16, 8);
    case 'Y': return rgba(240, 204, 104);
    case 'y': return rgba(186, 136, 52);
    case 'W': return rgba(244, 244, 236);
    case 'G': return rgba(176, 182, 194);
    case 'g': return rgba(112, 118, 130);
    case 'B': return rgba(128, 76, 34);
    case 'R': return rgba(226, 54, 42);
    case 'r': return rgba(150, 28, 30);
    case 'P': return rgba(255, 160, 150);
    default: return 0;
    }
}

// Pointing golden hand (hotspot: the tip of the index finger).
// 指向的金色手（热点：食指指尖）。
constexpr const char* MANO[16] = {
    "..KK............", ".KYYK...........", ".KYyK...........", ".KYyK...........",
    ".KYyKKK.........", ".KYyKYyKKK......", ".KYyKYyKYyKK....", ".KYyyYyyYyKyK...",
    ".KYyyyyyyyyyyK..", "KKYyyyyyyyyyyK..", "KYKyyyyyyyyyyK..", "KYYyyyyyyyyyK...",
    ".KYyyyyyyyyyK...", "..KYyyyyyyyK....", "...KYyyyyyK.....", "...KKKKKKKK.....",
};
// Diagonal sword (hotspot: the tip).
// 斜向的剑（热点：剑尖）。
constexpr const char* ESPADA[16] = {
    "KK..............", "KWGK............", ".KWGK...........", "..KWGK..........",
    "...KWGK.........", "....KWGK........", ".....KWGK.......", "......KWGK......",
    ".......KWGK..K..", "........KWGKKYK.", ".........KWYYK..", "..........KYyK..",
    ".........KYKKBK.", "........KYK..KBK", ".........K....KB", "..............KK",
};

// Coin with $: a player's shop (over the vendor; the click walks up to them and asks for their list).
// 带 $ 的硬币：玩家商店（位于摊主上方；点击会走到他面前并请求其列表）。
constexpr const char* MONEDA[16] = {
    "................",
    ".......KK.......",
    "....KKKYYKKK....",
    "...KYYYYYYYYK...",
    "...KYyKKKKKyK...",
    "...KYyK.........",
    "....KYYYYK......",
    ".....KYYYYKK....",
    "......KKKYyK....",
    ".........KyYK...",
    "...KKKKKKyYK....",
    "...KYYYYYYYYK...",
    "....KKKKKKKKK...",
    "................",
    "................",
    "................",
};

// Lips (talk to an NPC; hotspot: the center of the mouth).
// 嘴唇（与 NPC 对话；热点：嘴部中心）。
constexpr const char* LABIOS[16] = {
    "................", "................", "................", "................",
    "....KKK..KKK....", "...KRRRKKRRRK...", "..KRPRRRRRRPRK..", ".KRRRRRRRRRRRRK.",
    ".KKKKKKKKKKKKKK.", ".KrRRRRRRRRRRrK.", "..KrRRPPPPRRrK..", "...KrRRRRRRrK...",
    "....KKrrrrKK....", "......KKKK......", "................", "................",
};

// Target ring: a red ring with outline, cross marks and a dot in the center.
// 目标环：带轮廓的红色圆环、十字标记和中心的一个点。
char objetivo(int x, int y) {
    const double dx = x - 7.5, dy = y - 7.5, r = std::sqrt(dx * dx + dy * dy);
    if (r > 7.6) return '.';
    if (r > 6.6) return 'K';
    if (r > 5.0) return 'R';
    if (r > 4.2) return 'K';
    if ((x == 7 || x == 8) && (y <= 4 || y >= 11)) return 'Y';
    if ((y == 7 || y == 8) && (x <= 4 || x >= 11)) return 'Y';
    if (r < 1.3) return 'R';
    return '.';
}

SDL_Surface* superficie(char (*pixel)(int, int, const char* const*), const char* const* arte, int escala) {
    SDL_Surface* s = SDL_CreateSurface(16 * escala, 16 * escala, SDL_PIXELFORMAT_RGBA32);
    if (!s) return nullptr;
    u8* px = static_cast<u8*>(s->pixels);
    for (int y = 0; y < 16 * escala; ++y)
        for (int x = 0; x < 16 * escala; ++x) {
            u32 c = color(pixel(x / escala, y / escala, arte));
            std::memcpy(px + y * s->pitch + x * 4, &c, 4);  // RGBA32 = R, G, B, A bytes (like rgba())
            // RGBA32 = R、G、B、A 字节（如同 rgba()）。
        }
    return s;
}

char de_arte(int x, int y, const char* const* arte) { return arte[y][x]; }
char de_objetivo(int x, int y, const char* const*) { return objetivo(x, y); }

SDL_Cursor* crear(char (*pixel)(int, int, const char* const*), const char* const* arte, int hx, int hy) {
    SDL_Surface* base = superficie(pixel, arte, 2);
    SDL_Surface* doble = superficie(pixel, arte, 4);  // Retina displays
    // Retina 显示屏。
    if (!base) return nullptr;
    if (doble) SDL_AddSurfaceAlternateImage(base, doble);
    SDL_Cursor* c = SDL_CreateColorCursor(base, hx * 2, hy * 2);
    SDL_DestroySurface(doble);
    SDL_DestroySurface(base);
    return c;
}

// Original cursor resource id per role (Cursor order: HAND, SWORD, TARGET, LIPS, COIN).
// 每个角色的原版光标资源 id（光标顺序：手、剑、目标、嘴唇、硬币）。
constexpr u32 ORIGINAL_IDS[] = {2, 6, 8, 7, 13};
static_assert(std::size(ORIGINAL_IDS) == static_cast<size_t>(Cursor::ESTADO_1), "one id per role, then the 16 states");

// Cursor state -> LoadCursor group resource id (table 0x6e0de8, 0x477c50); the RT_CURSOR image comes from its group.
// 光标状态 -> LoadCursor 组资源 id（表 0x6e0de8，0x477c50）；RT_CURSOR 图像来自其组。
constexpr u32 STATE_GROUPS[16] = {130, 131, 105, 127, 132, 133, 144, 136, 138, 139, 140, 141, 142, 143, 145, 150};

std::vector<PeCursor> g_originals;  // read once; empty if absent
// 读取一次；若不存在则为空。
bool g_originals_tried = false;
int g_scale = 0;

void load_originals(const std::string& game_dir) {
    g_originals_tried = true;
    for (const char* name : {"S3EP1U.bin", "S3EP1.bin", "Lineage.exe"}) {
        ArchivoMapeado f;
        if (!f.abrir(ruta_real(game_dir + name))) continue;
        std::vector<PeCursor> all;
        bool any = false;
        // The fork's 5 roles (simple UI) and the 16 original states are each loaded on their own: S3EP1U.bin has the
        // state cursors (groups at 0x6e0de8) but not the role ids of older executables, and if one is missing only its slot stays empty.
        // 该分支的 5 个角色（简单界面）和 16 个原版状态各自独立加载：S3EP1U.bin 有
        // 状态光标（0x6e0de8 处的组），但没有更旧可执行文件的角色 id，若缺少一个，只有其格留空。
        for (u32 id : ORIGINAL_IDS) {
            PeCursor c;
            if (!pe_load_cursor(f.datos(), id, c) || c.width % 8 != 0) c = {};
            any = any || c.width > 0;
            all.push_back(std::move(c));
        }
        for (u32 group : STATE_GROUPS) {
            PeCursor c;
            const u32 rt = pe_cursor_group_image(f.datos(), group);
            const bool ok = rt && pe_load_cursor(f.datos(), rt, c);
            if (!ok || c.width % 8 != 0) c = {};
            any = any || c.width > 0;
            all.push_back(std::move(c));
        }
        if (any) {
            g_originals = std::move(all);
            return;
        }
    }
}

SDL_Cursor* from_original(const PeCursor& c, int scale) {
    const int w = c.width * scale, h = c.height * scale, stride = w / 8;
    std::vector<u8> data(static_cast<size_t>(stride) * h, 0), mask(data.size(), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const PePixel p = c.pixels[static_cast<size_t>(y / scale) * c.width + x / scale];
            const u8 bit = static_cast<u8>(0x80 >> (x & 7));
            const size_t i = static_cast<size_t>(y) * stride + x / 8;
            if (p == PePixel::BLACK || p == PePixel::INVERT) data[i] |= bit;  // inverted: data=1, mask=0
            // 反色：data=1，mask=0。
            if (p == PePixel::BLACK || p == PePixel::WHITE) mask[i] |= bit;
        }
    return SDL_CreateCursor(data.data(), mask.data(), w, h, c.hot_x * scale, c.hot_y * scale);
}

// Cursor scale: the game's logical pixels in screen points. SDL_CreateCursor takes the bitmap in
// points (on Retina, macOS shows it at double size), so the internal scale (in pixels) is divided by the density.
// 光标缩放：游戏逻辑像素换算为屏幕点。SDL_CreateCursor 接收以
// 点为单位的位图（在 Retina 上，macOS 以两倍显示），因此内部缩放（以像素为单位）除以密度。
int escala_cursor(const App& a) {
    const float densidad = a.ventana ? std::max(1.0f, SDL_GetWindowPixelDensity(a.ventana)) : 1.0f;
    return std::clamp(static_cast<int>(std::lround(static_cast<float>(a.gpu.escala()) / densidad)), 1, 4);
}

void build(App& a) {
    g_scale = escala_cursor(a);
    for (int i = 0; i < static_cast<int>(Cursor::CANTIDAD); ++i)
        if (i < static_cast<int>(g_originals.size()) && g_originals[i].width > 0)
            a.cursores[i] = from_original(g_originals[i], g_scale);
    // Every role without an original image (see load_originals) keeps the hand-drawn picture.
    // 每个没有原版图像的角色（见 load_originals）保留手绘图形。
    auto art = [&](Cursor role, SDL_Cursor* made) {
        if (!a.cursores[static_cast<int>(role)]) a.cursores[static_cast<int>(role)] = made;
        else if (made) SDL_DestroyCursor(made);
    };
    if (!a.cursores[static_cast<int>(Cursor::MANO)]) {
        art(Cursor::MANO, crear(de_arte, MANO, 2, 0));
        art(Cursor::ESPADA, crear(de_arte, ESPADA, 0, 0));
        art(Cursor::OBJETIVO, crear(de_objetivo, nullptr, 7, 7));
        art(Cursor::LABIOS, crear(de_arte, LABIOS, 7, 8));
        art(Cursor::MONEDA, crear(de_arte, MONEDA, 7, 7));
    }
}

}  // namespace

void crear_cursores(App& a) {
    if (!g_originals_tried) load_originals(a.cfg.carpeta_juego);
    build(a);
}

void aplicar_cursor(App& a) {
    if (!g_originals.empty() && escala_cursor(a) != g_scale) {
        SDL_Cursor* old[static_cast<int>(Cursor::CANTIDAD)];
        std::memcpy(old, a.cursores, sizeof old);
        std::memset(a.cursores, 0, sizeof old);
        build(a);
        a.cursor_aplicado = Cursor::CANTIDAD;
        if (SDL_Cursor* c = a.cursores[static_cast<int>(a.cursor)]) SDL_SetCursor(c);
        for (SDL_Cursor* c : old)
            if (c) SDL_DestroyCursor(c);
    }
    if (a.cursor == a.cursor_aplicado) return;
    if (SDL_Cursor* c = a.cursores[static_cast<int>(a.cursor)]) SDL_SetCursor(c);
    a.cursor_aplicado = a.cursor;
}

void destruir_cursores(App& a) {
    for (SDL_Cursor*& c : a.cursores) {
        if (c) SDL_DestroyCursor(c);
        c = nullptr;
    }
}

}  // namespace lin
