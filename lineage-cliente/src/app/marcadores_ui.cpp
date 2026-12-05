// Teleport markers (bookmarks).
//  - "/bookmark name" in chat remembers the current place (C_AddBookmark); the server
//    confirms it with S_Bookmarks, which also sends all of them on entering the game.
//  - When using a blessed teleport scroll (use 29) or the Teleport / Mass Teleport spell with
//    saved markers, the destination is chosen: one of them or "Random". Right click on a
//    marker deletes it (C_DeleteBookmark); Esc cancels.
// 传送标记（书签）。
//  - 在聊天中输入 “/bookmark 名称” 会记住当前位置（C_AddBookmark）；服务器
//    用 S_Bookmarks 确认，进入游戏时也会发送全部标记。
//  - 使用祝福的传送卷轴（用途 29）或带已保存标记的传送/群体传送法术时，
//    选择目的地：其中一个标记或 “Random”。右键点击
//    标记会删除它（C_DeleteBookmark）；Esc 取消。
#include "app/app.h"

namespace lin {

namespace {

constexpr u32 HECHIZO_TELEPORT = 5, HECHIZO_MASS_TELEPORT = 69;
constexpr int ANCHO = 240, FILA = ALTO_GLIFO + 10, TITULO = 22, FILAS_VISIBLES = 6;

// Fixed height: rows that do not fit are traversed with the bar or wheel.
// 固定高度：放不下的行用滚动条或滚轮浏览。
int alto_ventana() { return TITULO + 4 + FILAS_VISIBLES * FILA + 6; }

// Window position: the one chosen by dragging it, or centered when opened.
// 窗口位置：拖动时选定的位置，或打开时居中。
void posicion(const App& a, int& x, int& y) {
    x = a.destino.x < 0 ? (a.gpu.ancho() - ANCHO) / 2 : a.destino.x;
    y = a.destino.y;
}

bool igual_sin_mayusculas(std::string_view x, std::string_view y) {
    if (x.size() != y.size()) return false;
    for (size_t i = 0; i < x.size(); ++i)
        if ((x[i] | 0x20) != (y[i] | 0x20)) return false;
    return true;
}

// Go to the chosen destination (a marker or, with nullptr, random).
// 前往所选目的地（标记，或 nullptr 表示随机）。
void ir(App& a, const Marcador* m) {
    ElegirDestino& d = a.destino;
    if (!a.cfg.ui_simple) d.enviado = true;  // the window stays until the teleport happens (0x418d84, closed at 0x4623aa)
    // 窗口一直保留到传送发生（0x418d84，在 0x4623aa 关闭）。
    else d.abierto = false;
    // A row without coordinates (x = y = 0, what l1j-en sends) goes out with the current map (0x418b50).
    // 没有坐标的行（x = y = 0，l1j-en 发送的内容）随当前地图发出（0x418b50）。
    const u16 mapa = m ? (m->x == 0 && m->y == 0 ? static_cast<u16>(a.mundo.mapa) : m->mapa) : 0;
    const u32 id = m ? m->id : 0;
    if (d.item) {
        enviar(a, cmd::usar_teleport(a.op, d.item, mapa, id));
    } else {
        a.destino_mapa = mapa;
        a.destino_marcador = id;
        a.destino_elegido = true;
        pedir_hechizo(a, d.hechizo, 0);
    }
}

}  // namespace

bool es_hechizo_teleport(u32 id) { return id == HECHIZO_TELEPORT || id == HECHIZO_MASS_TELEPORT; }

void eventos_marcadores(App& a, const Evento& e) {
    if (e.tipo == Ev::TELETRANSPORTE || e.tipo == Ev::MAPA) a.destino.abierto = false;  // the teleport happened
    // 传送已发生。
    if (e.tipo != Ev::MARCADOR) return;
    auto it = std::find_if(a.marcadores.begin(), a.marcadores.end(), [&](const Marcador& m) { return m.id == e.id; });
    if (it == a.marcadores.end()) it = a.marcadores.insert(a.marcadores.end(), Marcador{});
    it->id = e.id;
    it->mapa = static_cast<u16>(e.v[MK_MAPA]);
    it->x = static_cast<u16>(e.v[MK_X]);
    it->y = static_cast<u16>(e.v[MK_Y]);
    it->nombre.assign(e.s[0]);
}

static void aviso_cadena(App& a, int id) {
    a.chat.agregar(a.mensajes.linea(static_cast<size_t>(id)), rgba(255, 230, 120), CHAT_SISTEMA);
}

// Maps where markers are rejected (0x406df0): text 0xd6.
// 拒绝标记的地图（0x406df0）：文本 0xd6。
static bool mapa_sin_marcadores(u32 m) {
    return m == 2 || m == 5 || m == 6 || m == 0x53 || m == 0x54 || m == 0x1be || m == 0x1bf || (m >= 8 && m <= 0xf) || m == 0x12 ||
           m == 0x14 || m == 0x15;
}

void marcar_lugar_aqui(App& a, std::string_view nombre) {
    if (nombre.empty()) return;
    if (nombre.size() > 27) return aviso_cadena(a, 0xcc);
    if (mapa_sin_marcadores(a.mundo.mapa)) return aviso_cadena(a, 0xd6);
    enviar(a, cmd::marcar_lugar(a.op, nombre));
}

bool comando_marcador(App& a, std::string_view orden, std::string_view nombre) {
    if (igual_sin_mayusculas(orden, "bookmark")) {
        // No name: the original opens its text prompt (text 0x246, callback 0x40d240); the typed name follows the same path.
        // 没有名称：原版打开其文本输入框（文本 0x246，回调 0x40d240）；输入的名称走相同路径。
        if (nombre.empty()) abrir_prompt_marcador(a);
        else marcar_lugar_aqui(a, nombre);
        return true;
    }
    if (igual_sin_mayusculas(orden, "delbookmark")) {
        auto it = std::find_if(a.marcadores.begin(), a.marcadores.end(), [&](const Marcador& m) { return m.nombre == nombre; });
        if (it == a.marcadores.end()) {
            a.chat.agregar("/delbookmark: there is no bookmark with that name.", rgba(255, 230, 120), CHAT_SISTEMA);
        } else {
            enviar(a, cmd::borrar_marcador(a.op, nombre));
            a.marcadores.erase(it);
        }
        return true;
    }
    return false;
}

bool elegir_destino(App& a, ObjId item, u32 hechizo) {
    // Only with the Ring of Teleport Control equipped (S_Ability 1, bit 1 of player.anillos); otherwise, random.
    // The original client (0x409690, 0x4ac830) opens its marker window whenever the ring is equipped, even without markers.
    // It also opens for a level 50+ elf with /telcon active (0x409690: class == 2 && level >= 50 && telcon).
    // The blessed scroll (the only one arriving with an item, inventario_ui.cpp) always chooses, without a ring.
    // 只有装备了传送控制戒指（S_Ability 1，player.anillos 的第 1 位）才会打开；否则随机。
    // 原版客户端（0x409690、0x4ac830）只要装备了戒指就打开标记窗口，即使没有标记。
    // 对 /telcon 激活的 50 级以上精灵也会打开（0x409690：class == 2 && level >= 50 && telcon）。
    // 祝福卷轴（唯一带 item 到达的，inventario_ui.cpp）无需戒指，始终可选。
    const bool control = item || (a.mundo.jugador.anillos & 2) || (a.telcon && clase_personaje(a) == 2 && a.mundo.jugador.nivel >= 50);
    if (!control || (a.marcadores.empty() && a.cfg.ui_simple)) return false;
    a.destino = ElegirDestino{};
    a.destino.abierto = true;
    a.destino.item = item;
    a.destino.hechizo = hechizo;
    return true;
}

bool sobre_destino(const App& a) {
    if (!a.cfg.ui_simple) return sobre_ventana(a, IdVentana::DESTINO);
    int x = 0, y = 0;
    posicion(a, x, y);
    return a.destino.abierto && ui::sobre(a.entrada, x, y, ANCHO, alto_ventana());
}

void dibujar_destino(App& a) {
    ElegirDestino& d = a.destino;
    if (!d.abierto || !a.cfg.ui_simple) return;  // the original UI draws it as a framed window (dibujar_destino_orig)
    // 原版界面把它绘制成带边框的窗口（dibujar_destino_orig）。
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const u64 kf = clave_orden(CAPA_UI, 3), kt = clave_orden(CAPA_UI_TEXTO, 3);
    int x = 0, y = 0;
    posicion(a, x, y);
    // Drag by the title (the close button stays outside).
    // 通过标题拖动（关闭按钮在其外）。
    const int alto = alto_ventana();
    if (e.pulsado && ui::sobre(e, x, y, ANCHO - 22, TITULO)) {
        d.arrastrando = true;
        d.dx = e.mx - x;
        d.dy = e.my - y;
    }
    if (d.arrastrando) {
        a.clic_consumido = true;  // does not walk even if the pointer leaves the window
        // 即使指针离开窗口也不会行走。
        if (!e.presionado) {
            d.arrastrando = false;
            e.clic = false;  // stuck to the screen edge, releasing could land on a row
            // 贴在屏幕边缘时，松开可能落在某一行上。
        } else {
            x = std::clamp(e.mx - d.dx, 0, std::max(0, a.gpu.ancho() - ANCHO));
            y = std::clamp(e.my - d.dy, 0, std::max(0, a.gpu.alto() - alto));
        }
    }
    d.x = x;
    d.y = y;

    ui::recuadro(g, x, y, ANCHO, alto, 240);
    g.gpu().rectangulo(x, y, ANCHO, TITULO, kf + (1u << 24), rgba(44, 34, 24, 240));
    g.texto("Teleport to...", static_cast<float>(x + 8), static_cast<float>(y + 5), kt, ui::COLOR_TITULO);
    const bool cerrar_boton = ui::boton_texto(g, e, "x", x + ANCHO - 20, y + 3, 16, 16);

    // Rows: the marker or "Random" at the end. The wheel over the window traverses them.
    // 行：标记或末尾的 “Random”。窗口上的滚轮可浏览它们。
    const u32 total = static_cast<u32>(a.marcadores.size()) + 1;
    const int ry = y + TITULO + 4, rancho = ANCHO - 8 - 24;
    barra_scroll_ventana(a, d.barra, x + ANCHO - 14, ry, FILAS_VISIBLES * FILA, total, FILAS_VISIBLES, d.desplaza,
                         clave_orden(CAPA_UI, 4), sobre_destino(a));
    const Marcador* elegido = nullptr;
    bool azar = false, borrado = false;
    for (int f = 0; f < FILAS_VISIBLES; ++f) {
        const size_t i = d.desplaza + static_cast<size_t>(f);
        if (i >= total) break;
        const int fy = ry + f * FILA;
        const bool encima = ui::sobre(e, x + 8, fy, rancho, FILA - 2);
        g.gpu().rectangulo(x + 8, fy, rancho, FILA - 2, kf, encima ? rgba(60, 50, 35, 230) : rgba(28, 24, 20, 230));
        if (i == a.marcadores.size()) {
            g.texto("Random", static_cast<float>(x + 14), static_cast<float>(fy + 5), kt, rgba(170, 160, 140));
            azar |= encima && e.clic;
            continue;
        }
        const Marcador& m = a.marcadores[i];
        g.texto(m.nombre, static_cast<float>(x + 14), static_cast<float>(fy + 5), kt, ui::COLOR_TEXTO);
        if (encima && e.clic) elegido = &m;
        if (encima && e.clic_derecho) {  // delete it
            // 删除它。
            enviar(a, cmd::borrar_marcador(a.op, m.nombre));
            a.marcadores.erase(a.marcadores.begin() + static_cast<std::ptrdiff_t>(i));
            borrado = true;
            break;
        }
    }

    const bool cancelar = e.escape || (e.clic_derecho && !borrado) || cerrar_boton;
    e.escape = false;
    if (elegido || azar) ir(a, elegido);
    else if (cancelar || a.marcadores.empty()) d.abierto = false;
}

// Original UI: the marker list window of S3EP1U.bin. Using teleport with the Ring of Teleport Control (S_Ability 1) opens it
// (0x409690 scroll, 0x4ac830 spell); a click on a name sends the use with that marker (0x418b50 -> 0x418d62 `cdhhh`: object,
// then the three words of the S_Bookmarks row; the spell sends 0x500320 `ccchhh`). Class: window ctor 0x419040, draw
// 0x419360, row list 0x418a50 (rect (23,46)-(174,260), 12 px row, rows at (25,49), up to 17).
//  - translucent background 978 at (8,11), frame 979, ornament 980 at (2,11) over the rows, close 969 at (182,19);
//  - scrollbar (0x47cd80): rail 971 at (176,60), up arrow at (176,52), down arrow at (177,239), range 0..count-1 (0..2 with
//    fewer than 3 rows);
//  - no title, no Random row, no buttons: names in the plain color 0x5ef7 (chat stretch 0x432aa0), the clicked row tinted over
//    145 px like the NPC lists (0x498d90); closing the window cancels, Esc closes it.
// 原版界面：S3EP1U.bin 的标记列表窗口。用传送控制戒指（S_Ability 1）使用传送时会打开它
// （0x409690 卷轴，0x4ac830 法术）；点击名称会带该标记发送使用（0x418b50 -> 0x418d62 `cdhhh`：对象，
// 然后是 S_Bookmarks 行的三个词；法术发送 0x500320 `ccchhh`）。类：窗口构造函数 0x419040，绘制
// 0x419360，行列表 0x418a50（矩形 (23,46)-(174,260)，12 像素行，行位于 (25,49)，最多 17 行）。
//  - 半透明背景 978，位于 (8,11)，边框 979，装饰 980，位于 (2,11)，在行上方，关闭 969，位于 (182,19)；
//  - 滚动条（0x47cd80）：轨道 971，位于 (176,60)，上箭头位于 (176,52)，下箭头位于 (177,239)，范围 0..数量-1（少于
//    3 行时为 0..2）；
//  - 没有标题、没有 Random 行、没有按钮：名称用普通颜色 0x5ef7（聊天拉伸 0x432aa0），点击的行像 NPC 列表一样在
//    145 像素上染色（0x498d90）；关闭窗口即取消，Esc 关闭它。
bool destino_orig_abierto(const App& a) { return !a.cfg.ui_simple && a.destino.abierto; }

Rect rect_destino_orig(const App& a) { return rect_lista_orig(a); }

void dibujar_destino_orig(App& a) {
    ElegirDestino& d = a.destino;
    if (!destino_orig_abierto(a)) return;
    constexpr u32 IMG_BG = 978, IMG_FRAME = 979, IMG_ORNAMENT = 980, IMG_CLOSE = 969;
    constexpr int CLOSE_X = 182, CLOSE_Y = 19, ROWS = 17, ROW_H = 12, ROW_X = 25, ROW_Y = 49, TINT_W = 145;
    constexpr int HIT_L = 23, HIT_T = 46, HIT_R = 174, HIT_B = 260;
    constexpr int SCROLL_X = 176, SCROLL_Y = 52, SCROLL_H = 199;
    arrastrar_ventana(a, IdVentana::DESTINO);
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const Rect r = rect_ventana(a, IdVentana::DESTINO);
    const u64 kb = clave_orden(CAPA_UI, 10), kf = clave_orden(CAPA_UI, 11), km = clave_orden(CAPA_UI, 12), kc = clave_orden(CAPA_UI, 16),
              kt = clave_orden(CAPA_UI_TEXTO, 16);
    g.gpu().dibujar(g.img(IMG_BG), r.x + 8, r.y + 11, kb, rgba(255, 255, 255, opacidad_ventanas(a)));
    g.gpu().dibujar(g.img(IMG_FRAME), r.x, r.y, kf);
    const bool sobre_cierre = ui::sobre(e, r.x + CLOSE_X, r.y + CLOSE_Y, 14, 14);
    g.gpu().dibujar(g.img(IMG_CLOSE), r.x + CLOSE_X, r.y + CLOSE_Y, kc, sobre_cierre ? rgba(255, 255, 255) : rgba(200, 200, 200));
    if ((sobre_cierre && e.clic) || e.escape) {
        d.abierto = false;
        e.escape = false;
        return;
    }
    const u32 total = static_cast<u32>(a.marcadores.size());
    // Del / Backspace on the selected row (otherwise the one under the pointer) asks whether to delete it (text 0x34e).
    // 在所选行上按 Del / Backspace（否则为指针下的那一行）会询问是否删除（文本 0x34e）。
    if ((e.suprimir || e.retroceso) && !a.escribiendo_chat && !d.enviado) {
        int fila = d.sel;
        if (fila < 0 && ui::sobre(e, r.x + HIT_L, r.y + HIT_T, HIT_R - HIT_L, HIT_B - HIT_T))
            fila = static_cast<int>(std::min<u32>(d.desplaza, total ? total - 1 : 0)) + (e.my - (r.y + HIT_T)) / ROW_H;
        if (fila >= 0 && static_cast<u32>(fila) < total) abrir_prompt_borrar_marcador(a, a.marcadores[static_cast<size_t>(fila)].id);
        e.suprimir = e.retroceso = false;
    }
    // The bar moves one row per step until the last one (the original range is count-1, 2 with fewer than 3 rows).
    // 滚动条每步移动一行直到最后一行（原版范围为数量-1，少于 3 行时为 2）。
    const bool sobre_lista = sobre_ventana(a, IdVentana::DESTINO);
    original_scrollbar(a, d.barra, r.x + SCROLL_X, r.y + SCROLL_Y, SCROLL_H, std::max<u32>(total, 3) + ROWS - 1, ROWS, d.desplaza,
                       sobre_lista, 0, -2);
    const u32 primero = std::min(d.desplaza, total ? total - 1 : 0);
    // A click on a row: hit rows start 3 px above the drawn ones (the list rect top 46 vs text 49).
    // 点击某一行：命中行比绘制的行靠上 3 像素开始（列表矩形顶部 46 对比文本 49）。
    if (sobre_lista && e.clic && !d.enviado && ui::sobre(e, r.x + HIT_L, r.y + HIT_T, HIT_R - HIT_L, HIT_B - HIT_T)) {
        const u32 i = primero + static_cast<u32>((e.my - (r.y + HIT_T)) / ROW_H);
        if (i < total) {
            d.sel = static_cast<int>(i);
            ir(a, &a.marcadores[i]);
        }
    }
    for (int k = 0; k < ROWS && primero + static_cast<u32>(k) < total; ++k) {
        const u32 i = primero + static_cast<u32>(k);
        const int y = r.y + ROW_Y + k * ROW_H;
        if (d.sel == static_cast<int>(i)) g.gpu().rectangulo(r.x + ROW_X, y, TINT_W, ROW_H, km, rgba(0, 0, 85), Mezcla::PANTALLA);
        g.texto(a.marcadores[i].nombre, static_cast<float>(r.x + ROW_X), static_cast<float>(y), kt, rgb555(0x5ef7));
    }
    draw_original_overlay(a, r.x + 2, r.y + 11, IMG_ORNAMENT);
}

}  // namespace lin
