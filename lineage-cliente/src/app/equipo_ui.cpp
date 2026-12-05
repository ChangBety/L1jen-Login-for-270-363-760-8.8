// Equipment view (the "Equipment" tab of the status window): the original image (981 from
// Sprite.pak, 179×275: the character silhouette with a box per body part and "Armor
// Class") with the icon of what is equipped in each box. Each item's part comes from its use type
// (S_AddItem; the server's ItemTable) and "equipped" from the name suffix ($9 / $117).
// The boxes were measured over the image; which part goes in each is a deduction from where
// they fall on the silhouette (helm on the head, earring at the side, boots on the feet...). Rings have
// no box: they go smaller in the free space at the bottom right.
// With the simple UI the image is not used: a list of the parts (head to feet) with the
// icon and name of what is equipped, in the style of the other text panels.
// 装备视图（状态窗口的 “Equipment” 标签）：原版图像（来自
// Sprite.pak 的 981，179×275：角色轮廓，每个身体部位一个框，以及 “Armor
// Class”），每个框中是所装备物品的图标。每个物品的部位来自其使用类型
// （S_AddItem；服务器的 ItemTable），“已装备”来自名称后缀（$9 / $117）。
// 这些框是在图像上测量的；每个框对应哪个部位，是根据它们落在轮廓上的
// 位置推断的（头盔在头部、耳环在侧边、靴子在脚部……）。戒指没有
// 框：它们以更小尺寸放在右下方的空闲处。
// 简单 UI 不使用图像：以其他文本面板的样式列出各部位（从头到脚），带
// 所装备物品的图标和名称。
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "app/app.h"
#include "app/item_icon.h"

namespace lin {

namespace {

constexpr u32 IMG_EQUIPO = 981;  // 179×275
// 179×275。

struct Recuadro {
    u8 uso;       // object use type (ItemTable)
    // 物品使用类型（ItemTable）。
    int px, py;   // top-left corner of the icon from the window corner: table at 0x8f0818 (filled by 0x4b2f50), used by 0x4b3220
    // 图标相对窗口角的左上角：0x8f0818 处的表（由 0x4b2f50 填充），0x4b3220 使用。
    const char* nombre;
};
// Use types: 1 weapon, 2 armor, 18 T-shirt, 19 cloak (also 10), 20 gloves, 21 boots, 22 helm, 24 amulet,
// 25 shield, 37 belt, 40 earring. The slot chosen by type is the classification of 0x4b30d0.
// 使用类型：1 武器、2 护甲、18 衬衫、19 披风（也有 10）、20 手套、21 靴子、22 头盔、24 护身符、
// 25 盾牌、37 腰带、40 耳环。按类型选择的格是 0x4b30d0 的分类。
constexpr Recuadro RECUADROS[] = {
    {22, 77, 46, "Helm"},     {40, 38, 52, "Earring"}, {19, 116, 89, "Cloak"},  {24, 116, 52, "Amulet"},
    {18, 38, 89, "T-shirt"},  {2, 77, 89, "Armor"},    {20, 33, 189, "Gloves"}, {1, 33, 157, "Weapon"},
    {25, 121, 125, "Shield"}, {37, 78, 131, "Belt"},   {21, 78, 189, "Boots"},
};
constexpr u8 USO_ANILLO = 23;
// The two ring slots (the first ring takes the first).
// 两个戒指格（第一个戒指占第一个）。
constexpr int ANILLO_POS[2][2] = {{33, 125}, {121, 157}};
constexpr int LADO_ANILLO = 32;

}  // namespace

void dibujar_equipo(App& a, int x0, int y0) {
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    const Inventario& inv = a.mundo.inventario;
    const TablaItems& t = inv.items;
    const bool framed_ui = uses_original_frame(a, IdVentana::ESTADO);
    // In the original frame the icons go over the background (10) and frame (11), below the ornament (15).
    // 在原版边框中，图标位于背景（10）和边框（11）之上，在装饰（15）之下。
    const u64 kf = clave_orden(CAPA_UI, 3), ki = clave_orden(CAPA_UI, framed_ui ? 14 : 5), kt = clave_orden(CAPA_UI_TEXTO, 5);
    // What is equipped in each part.
    // 每个部位所装备的物品。
    constexpr size_t N = std::size(RECUADROS);
    Slot en[N], anillos[4];
    std::fill(std::begin(en), std::end(en), SIN_SLOT);
    int nanillos = 0;
    for (Slot s = 0; s < t.tamano(); ++s) {
        if (!item_equipado(nombre_item(inv, s))) continue;
        const u8 uso = t.col<I_USO>()[s];
        if (uso == USO_ANILLO) {
            if (nanillos < 4) anillos[nanillos++] = s;
            continue;
        }
        for (size_t i = 0; i < N; ++i)
            if (RECUADROS[i].uso == uso) {
                en[i] = s;
                break;
            }
    }

    Slot bajo = SIN_SLOT;
    int bajo_x = 0, bajo_y = 0;  // top-left corner of the slot under the pointer (the label is placed relative to it)
    // 指针下格的左上角（标签相对它定位）。
    bool native = false;
    auto poner = [&](Slot s, int rx, int ry, int rw, int rh) {
        const RegionAtlas& ic = g.icono(t.col<I_GFX>()[s]);
        if (native) {
            // 0x4b3220 -> 0x445fd0 draws the icon at its size from the slot origin, like the inventory (without stretching).
            // 0x4b3220 -> 0x445fd0 从格的原点按其尺寸绘制图标，如同背包（不拉伸）。
            draw_item_icon(g.gpu(), ic, rx, ry, ki, t.col<I_BENDICION>()[s], t.col<I_IDENTIFICADO>()[s] != 0);
        } else {
            const int lado = std::min({32, rw, rh});
            draw_item_icon(g.gpu(), ic, rx + (rw - lado) / 2, ry + (rh - lado) / 2, static_cast<float>(lado),
                           static_cast<float>(lado), ki, t.col<I_BENDICION>()[s], t.col<I_IDENTIFICADO>()[s] != 0);
        }
        if (ui::sobre(e, rx, ry, rw, rh)) {
            bajo = s;
            bajo_x = rx;
            bajo_y = ry;
        }
    };
    char txt[160];
    const RegionAtlas& fondo = g.img(IMG_EQUIPO);
    if (a.cfg.ui_simple || !fondo.valida()) {
        // One row per part: label, icon (16×16) and name; rings, in the last row.
        // 每个部位一行：标签、图标（16×16）和名称；戒指在最后一行。
        constexpr int FILA = 18, ROTULO = 58, LADO = 16;
        const int x = x0 + 14, w = ui::VENTANA_ANCHO - 28;
        int y = y0 + 28;
        const u32 rotulo = rgba(214, 190, 140), vacio = rgba(110, 100, 80);
        auto fila = [&](const char* nombre, const Slot* ss, int n) {
            g.gpu().rectangulo(x, y, w, FILA - 2, kf, n && ss[0] != SIN_SLOT ? rgba(40, 32, 22, 200) : rgba(22, 18, 14, 200));
            g.texto(nombre, static_cast<float>(x + 4), static_cast<float>(y + 2), kt, rotulo);
            const int ix = x + ROTULO;
            if (!n || ss[0] == SIN_SLOT) {
                g.texto("-", static_cast<float>(ix + 2), static_cast<float>(y + 2), kt, vacio);
            } else if (n == 1) {
                poner(ss[0], ix, y - 1, LADO, LADO + 2);
                const size_t largo = expandir_desc(a.desc, nombre_item(inv, ss[0]), txt, sizeof txt);
                std::string_view nom(txt, largo);
                if (const size_t p = nom.rfind(" ("); p != std::string_view::npos && nom.ends_with(")")) nom = nom.substr(0, p);
                const int ancho = w - ROTULO - LADO - 10;
                if (ancho_texto(nom.data(), nom.size()) > ancho) nom = nom.substr(0, bytes_que_caben(nom.data(), nom.size(), ancho));
                g.texto(nom, static_cast<float>(ix + LADO + 4), static_cast<float>(y + 2), kt, ui::COLOR_TEXTO);
                if (ui::sobre(e, x, y, w, FILA - 2)) bajo = ss[0];
            } else {
                for (int i = 0; i < n; ++i) poner(ss[i], ix + i * (LADO + 4), y - 1, LADO, LADO + 2);
            }
            y += FILA;
        };
        for (size_t i : {0, 1, 3, 2, 4, 5, 6, 7, 8, 9, 10}) fila(RECUADROS[i].nombre, &en[i], 1);  // head to feet
        // 从头到脚。
        fila("Rings", anillos, nanillos);
        std::snprintf(txt, sizeof txt, "%d", a.mundo.jugador.ca);
        g.texto("Armor Class", static_cast<float>(x + 4), static_cast<float>(y + 6), kt, rotulo);
        g.texto(txt, static_cast<float>(x + ROTULO + 30), static_cast<float>(y + 6), kt, ui::COLOR_TEXTO);
    } else {
        // In the original frame the image is its background (the frame draws it, 1440 at (6,9));
        // in the upstream frame (the simple interface), 981 centered in the window.
        // 在原版边框中，图像是其背景（由边框绘制，1440 位于 (6,9)）；
        // 在上游边框（简单界面）中，981 在窗口居中。
        const bool framed = uses_original_frame(a, IdVentana::ESTADO);
        const int x = x0 + (framed ? 6 : 34), y = y0 + (framed ? 9 : 24);
        if (!framed) g.gpu().dibujar(fondo, x, y, kf);
        // The icons are placed in window coordinates (the image origin is 6,9 inside the original frame).
        // 图标以窗口坐标放置（图像原点在原版边框内的 6,9）。
        const int ox = x - 6, oy = y - 9;
        native = framed;
        for (size_t i = 0; i < N; ++i)
            if (en[i] != SIN_SLOT) poner(en[i], ox + RECUADROS[i].px, oy + RECUADROS[i].py, 32, 32);
        for (int i = 0; i < std::min(nanillos, 2); ++i)
            poner(anillos[i], ox + ANILLO_POS[i][0], oy + ANILLO_POS[i][1], LADO_ANILLO, LADO_ANILLO);
        // AC as 0x4b3740: white, centered between window x 92 and 149 at 6 px per character, text cap at window y 231.
        // AC 如同 0x4b3740：白色，在窗口 x 92 和 149 之间居中，每字符 6 像素，文本上限在窗口 y 231。
        std::snprintf(txt, sizeof txt, "%d", a.mundo.jugador.ca);
        const int ac_x = ox + 92 + (149 - 92 - 6 * static_cast<int>(std::strlen(txt)) + 1) / 2;
        g.texto(txt, static_cast<float>(ac_x), static_cast<float>(oy + 231), kt, rgba(255, 255, 255));
    }

    // Original frame: the slot under the pointer ([+0xa4], set by the mouse move handler 0x4b36c8) shows only the object
    // name, white with black outline, at (slot x - 32, slot y + 34) (second loop of 0x4b3220 via 0x4334f0). The name is not
    // the attribute box of the simple interface.
    // 原版边框：指针下的格（[+0xa4]，由鼠标移动处理 0x4b36c8 设置）只显示物品
    // 名称，白色带黑色轮廓，位于（格 x - 32，格 y + 34）（0x4b3220 经 0x4334f0 的第二个循环）。该名称不是
    // 简单界面的属性框。
    if (bajo != SIN_SLOT && !(a.cfg.ui_simple || !fondo.valida())) {
        const size_t n = expandir_desc(a.desc, nombre_item(inv, bajo), txt, sizeof txt);
        std::string_view nom(txt, n);
        if (const size_t p = nom.rfind(" ("); p != std::string_view::npos && nom.ends_with(")")) nom = nom.substr(0, p);
        g.texto_contorno(nom, static_cast<float>(bajo_x - 32), static_cast<float>(bajo_y + 34), clave_orden(CAPA_UI_TEXTO, 6),
                         rgba(255, 255, 255));
    } else if (bajo != SIN_SLOT) {
        // Simple interface: the object name and its attributes.
        // 简单界面：物品名称及其属性。
        char nombre[256], det[1024];
        const size_t n = expandir_desc(a.desc, nombre_item(inv, bajo), nombre, sizeof nombre);
        const size_t nd = describir_atributos(atributos_item(inv, bajo), det, sizeof det);
        int w = ancho_texto(nombre, n), lineas = 0;
        for (std::string_view resto(det, nd); !resto.empty(); ++lineas) {
            const size_t fin = std::min(resto.find('\n'), resto.size());
            w = std::max(w, ancho_texto(resto.data(), fin));
            resto.remove_prefix(std::min(fin + 1, resto.size()));
        }
        const int alto = ALTO_GLIFO + 3, tx = std::min(e.mx + 12, a.gpu.ancho() - w - 8),
                  ty = std::min(e.my + 16, a.gpu.alto() - (lineas + 1) * alto - 8);
        const u64 kc = clave_orden(CAPA_UI_TEXTO, 29), kn = clave_orden(CAPA_UI_TEXTO, 30);
        g.gpu().rectangulo(tx - 4, ty - 3, w + 8, (lineas + 1) * alto + 4, kc, rgba(0, 0, 0, 230));
        g.texto({nombre, n}, static_cast<float>(tx), static_cast<float>(ty), kn, rgba(255, 255, 254));
        int ly = ty + alto;
        for (std::string_view resto(det, nd); !resto.empty(); ly += alto) {
            const size_t fin = std::min(resto.find('\n'), resto.size());
            g.texto(resto.substr(0, fin), static_cast<float>(tx), static_cast<float>(ly), kn, rgba(200, 190, 160));
            resto.remove_prefix(std::min(fin + 1, resto.size()));
        }
    }
}

}  // namespace lin
