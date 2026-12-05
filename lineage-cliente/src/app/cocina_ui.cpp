// Original cooking window (S3EP1U.bin: ctor 0x4d43f0, global [0x8f2fd4]; recipe grid 0x4d3840 / draw 0x4d3d10, global [0x8f2fd0]).
//  - S_PacketBox 52 (COOK_WINDOW, handler 0x49135f) opens it after using a cooking book (item gfx 2498..2502 = 0x9c2..0x9c6, 0x449a70):
//    the same stage again closes it. The book's item id is remembered ([0x8f2fb8], set where the item is used).
//  - Frame 1480 (190 x 292) at the window origin, translucent background 1481 at (6,8), ornaments 998 at (0,11) over the grid,
//    stage image 1482 + stage at (112,265), close 969 at (165,18), drag area (0,5,191,25), scrollbar at x 161 (up arrow y 48, rail 56, down arrow 235; 0x47cd80).
//  - Recipe grid: rect (21,42)-(155,244), 4 columns x 6 rows of 34 x 34 cells, the first at the rect corner. A cell is the dish icon (item icon
//    table, 32 x 32, normal state) from the static 24-row table at 0x6e52e8; stage n shows the first 8 * n rows (stage 3+ = all 24).
//    The scroll step is one row (4 recipes) until the last row ([0x4d4d00]: `offset + 4 < count`).
//  - A click chooses a cell (marker 536 at -1,-1); the hover box is the inventory one (0x4d3d10 = 0x44e45b): a chosen cell with text
//    gets the 142 px beveled box with the dish name (23 columns) and the string-e effect line (22 columns); any other, only its name.
//  - A double click (vtable slot 0x58, 0x4d39c0) on the chosen cell cooks (0x4d3900): no used book -> text 1167; otherwise
//    C_UseItem `d book, c 1, c recipe` (l1j-en's C_ItemUSe reads cookStatus, cookNo).
// Not modeled: the progress bar (0x4d4c40, set by a server message l1j-en never sends; text 1100 while running), the second
// recipe vector (cookNo >= 0x30), dragging a recipe to the shortcut bar (0x4d3ac0), the digit grouping of the exe's name.
// 原版烹饪窗口（S3EP1U.bin：构造函数 0x4d43f0，全局 [0x8f2fd4]；配方网格 0x4d3840 / 绘制 0x4d3d10，全局 [0x8f2fd0]）。
//  - 使用烹饪书（物品 gfx 2498..2502 = 0x9c2..0x9c6，0x449a70）后，S_PacketBox 52（COOK_WINDOW，处理函数 0x49135f）打开它：
//    再次进入同一阶段会关闭它。会记住书的物品 id（[0x8f2fb8]，在使用物品处设置）。
//  - 边框 1480（190 x 292），位于窗口原点，半透明背景 1481，位于 (6,8)，装饰 998，位于 (0,11)，在网格上方，
//    阶段图像 1482 + 阶段，位于 (112,265)，关闭 969，位于 (165,18)，拖动区域 (0,5,191,25)，滚动条位于 x 161（上箭头 y 48、轨道 56、下箭头 235；0x47cd80）。
//  - 配方网格：矩形 (21,42)-(155,244)，4 列 x 6 行 34 x 34 的格，第一个在矩形角。格中是来自 0x6e52e8 处静态 24 行表的
//    菜肴图标（物品图标表，32 x 32，普通状态）；阶段 n 显示前 8 * n 行（阶段 3+ = 全部 24 行）。
//    滚动步长为一行（4 个配方），直到最后一行（[0x4d4d00]：`offset + 4 < count`）。
//  - 点击选择一个格（标记 536，位于 -1,-1）；悬停框为背包的框（0x4d3d10 = 0x44e45b）：带文本的所选格
//    得到 142 像素的斜角框，含菜肴名称（23 列）和 string-e 效果行（22 列）；其他任何格只有名称。
//  - 在所选格上双击（vtable 槽 0x58，0x4d39c0）进行烹饪（0x4d3900）：没有使用过的书 -> 文本 1167；否则
//    C_UseItem `d 书，c 1，c 配方`（l1j-en 的 C_ItemUSe 读取 cookStatus、cookNo）。
// 未建模：进度条（0x4d4c40，由 l1j-en 从不发送的服务器消息设置；运行时显示文本 1100）、第二个
// 配方向量（cookNo >= 0x30）、把配方拖到快捷栏（0x4d3ac0）、exe 名称的数字分组。
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>
#include "app/app.h"
#include "app/item_icon.h"
#include "mundo/inventario.h"

namespace lin {

namespace {

constexpr u32 IMG_FRAME = 1480, IMG_BACK = 1481, IMG_CLOSE = 969, IMG_ORNAMENT = 998, IMG_MARK = 536, IMG_STAGE = 1482;
constexpr int WINDOW_W = 190, WINDOW_H = 292, CLOSE_X = 165, CLOSE_Y = 18;
constexpr int GRID_X = 21, GRID_Y = 42, GRID_W = 134, GRID_H = 202, CELL = 34, COLS = 4;  // 6 visible rows
// 6 个可见行。
constexpr int SCROLL_X = 161, SCROLL_Y = 48, SCROLL_H = 199;
constexpr int RECIPES = 24;
constexpr int MSG_NO_COOK_BOOK = 1167;  // 0x48f: no cook book has been used
// 0x48f：没有使用过烹饪书。

struct Row {
    u16 gfx;
    u16 effect;  // string-e line of the effect text
    // 效果文本的 string-e 行。
};
// Static table at 0x6e52e8 (24 x 12 bytes: u16 gfx, u16 0, u32 string-e index, u32 tier).
// 0x6e52e8 处的静态表（24 x 12 字节：u16 gfx、u16 0、u32 string-e 索引、u32 层级）。
constexpr Row TABLE[RECIPES] = {
    {2612, 1144}, {2578, 1145}, {2609, 1146}, {2576, 1147}, {2610, 1148}, {2611, 1149}, {2580, 1150}, {2582, 1151},
    {2723, 1211}, {2721, 1212}, {2726, 1213}, {2725, 1214}, {2720, 1215}, {2722, 1216}, {2719, 1217}, {2724, 1218},
    {2949, 1394}, {2942, 1395}, {2948, 1396}, {2943, 1397}, {2945, 1398}, {2944, 1399}, {2947, 1400}, {2946, 1401}};

const u64 KEY_BACK = clave_orden(CAPA_UI, 10), KEY_FRAME = clave_orden(CAPA_UI, 11), KEY_MARK = clave_orden(CAPA_UI, 12),
          KEY_ICON = clave_orden(CAPA_UI, 14), KEY_CTRL = clave_orden(CAPA_UI, 16), KEY_TIP = clave_orden(CAPA_UI_TEXTO, 30);

// recipe.tbl: `"name" "title" cookNo type n ("ingredient" qty)*`; only cookNo < 0x30 goes to the window (0x4d3130), in file order.
// recipe.tbl：`“名称” “标题” cookNo 类型 n (“配料” 数量)*`；只有 cookNo < 0x30 进入窗口（0x4d3130），按文件顺序。
void load_recipes(App& a) {
    a.cocina.nombres.clear();
    TablaTexto t;
    if (!t.cargar(a.rec, "recipe.tbl")) return;
    for (size_t i = 0; i < t.cantidad() && a.cocina.nombres.size() < RECIPES; ++i) {
        const std::string_view line = t.linea(i);
        const size_t q1 = line.find('"');
        const size_t q2 = q1 == std::string_view::npos ? q1 : line.find('"', q1 + 1);
        const size_t q3 = q2 == std::string_view::npos ? q2 : line.find('"', q2 + 1);
        const size_t q4 = q3 == std::string_view::npos ? q3 : line.find('"', q3 + 1);
        if (q4 == std::string_view::npos) continue;
        int cook_no = -1;
        const std::string_view rest = line.substr(q4 + 1);
        const size_t d = rest.find_first_of("0123456789");
        if (d != std::string_view::npos) std::from_chars(rest.data() + d, rest.data() + rest.size(), cook_no);
        if (cook_no < 0 || cook_no >= 0x30) continue;
        a.cocina.nombres.emplace_back(line.substr(q1 + 1, q2 - q1 - 1));
    }
}

int visible_recipes(const App& a) {
    return std::min({RECIPES, 8 * static_cast<int>(a.cocina.modo), static_cast<int>(a.cocina.nombres.size())});
}

}  // namespace

bool cocina_abierta(const App& a) { return !a.cfg.ui_simple && a.cocina.abierta; }

// Default place (0x4d43f0): right-aligned in the 640 x 480 block, y 0 (the base object starts at 0 and the ctor adds 640 - frame width).
// 默认位置（0x4d43f0）：在 640 x 480 块中右对齐，y 为 0（基础对象从 0 开始，构造函数加 640 - 边框宽度）。
Rect rect_cocina(const App& a) { return {(a.gpu.ancho() - 640) / 2 + 640 - WINDOW_W, 0, WINDOW_W, WINDOW_H}; }

void eventos_cocina(App& a, const Evento& e) {
    if (e.tipo != Ev::COCINA || e.v[0] != 1) return;  // sub 0 makes the exe answer with C_ItemUse; l1j-en never sends it
    // sub 0 使 exe 以 C_ItemUse 回应；l1j-en 从不发送它。
    const u8 mode = static_cast<u8>(e.v[1] + 1);
    if (a.cocina.abierta && a.cocina.modo == mode) {
        a.cocina.abierta = false;  // the same book again closes it
        // 同一本书再次关闭它。
        return;
    }
    a.cocina.abierta = true;
    a.cocina.modo = mode;
    a.cocina.sel = -1;
    a.cocina.desplaza = 0;
    a.cocina.barra = {};
    load_recipes(a);
}

void dibujar_cocina(App& a) {
    if (!cocina_abierta(a)) return;
    arrastrar_ventana(a, IdVentana::COCINA);
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const Rect r = rect_ventana(a, IdVentana::COCINA);
    g.gpu().dibujar(g.img(IMG_BACK), r.x + 6, r.y + 8, KEY_BACK, rgba(255, 255, 255, opacidad_ventanas(a)));
    g.gpu().dibujar(g.img(IMG_FRAME), r.x, r.y, KEY_FRAME);
    const bool over_close = ui::sobre(e, r.x + CLOSE_X, r.y + CLOSE_Y, 14, 14);
    g.gpu().dibujar(g.img(IMG_CLOSE), r.x + CLOSE_X, r.y + CLOSE_Y, KEY_CTRL, over_close ? rgba(255, 255, 255) : rgba(200, 200, 200));
    if ((over_close && e.clic) || e.escape) {
        a.cocina.abierta = false;
        e.escape = false;
        return;
    }
    const bool over_window = sobre_ventana(a, IdVentana::COCINA);
    const int count = visible_recipes(a);
    // Scroll in rows of 4: the exe allows `offset + 4 < count` over the 24 recipes (5 steps).
    // 以 4 行为单位滚动：exe 在 24 个配方上允许 `offset + 4 < count`（5 步）。
    original_scrollbar(a, a.cocina.barra, r.x + SCROLL_X, r.y + SCROLL_Y, SCROLL_H, (RECIPES - 1) / COLS + 1, 1, a.cocina.desplaza,
                       over_window, 0, -2);
    const int first = static_cast<int>(a.cocina.desplaza) * COLS;

    // Pointer over the grid -> recipe under the pointer (0x44f240: index = offset + row * 4 + column).
    // 指针在网格上 -> 指针下的配方（0x44f240：索引 = 偏移 + 行 * 4 + 列）。
    const int gx = r.x + GRID_X, gy = r.y + GRID_Y;
    int hover = -1;
    if (over_window && ui::sobre(e, gx, gy, GRID_W, GRID_H)) {
        const int idx = first + (e.my - gy) / CELL * COLS + (e.mx - gx) / CELL;
        if ((e.mx - gx) / CELL < COLS && idx < count) hover = idx;
    }
    if (hover >= 0 && e.clic) a.cocina.sel = hover;
    if (hover >= 0 && hover == a.cocina.sel && e.doble_izquierdo) {
        if (a.cocina.pan == 0) {
            a.chat.agregar(a.mensajes.linea(MSG_NO_COOK_BOOK), rgba(255, 255, 255), CHAT_SISTEMA);  // 0x4d3900, white
            // 0x4d3900，白色。
        } else {
            enviar(a, cmd::cocinar(a.op, a.cocina.pan, static_cast<u8>(hover)));
        }
    }

    // Cells: up to 24 from the offset, together (hidden recipes are skipped without occupying a cell, and go last anyway).
    // 格：从偏移起最多 24 个，连在一起（隐藏的配方不占格而跳过，并且无论如何都在最后）。
    for (int k = 0; k < RECIPES && first + k < count; ++k) {
        const int i = first + k;
        const int x = gx + k % COLS * CELL, y = gy + k / COLS * CELL;
        if (i == a.cocina.sel) g.gpu().dibujar(g.img(IMG_MARK), x - 1, y - 1, KEY_MARK);
        draw_item_icon(g.gpu(), g.icono(TABLE[i].gfx), x, y, KEY_ICON, 1, true);
    }
    g.gpu().dibujar(g.img(IMG_STAGE + a.cocina.modo), r.x + 112, r.y + 265, KEY_CTRL);  // 4d4840: image 1482 + stage at (112,265)
    // 4d4840：图像 1482 + 阶段，位于 (112,265)。
    draw_original_ornament(a, r.x, r.y, IMG_ORNAMENT);

    if (hover >= 0) {
        char name[160];
        const size_t n = expandir_desc(a.desc, a.cocina.nombres[static_cast<size_t>(hover)], name, sizeof name);
        const bool selected = hover == a.cocina.sel;
        const std::string_view effect = selected ? a.mensajes.linea(TABLE[hover].effect) : std::string_view{};
        LineasTip tip;
        armar_tooltip_item({name, n}, effect, tip);
        const u32 color = original_item_color(1);
        const int k = hover - first, cell_x = gx + k % COLS * CELL, cell_y = gy + k / COLS * CELL;
        if (tip.n == tip.nombre) {
            // Only the name, below the cell and inside the screen (0x4d3d10).
            // 只有名称，位于格下方且在屏幕内（0x4d3d10）。
            const int w = ancho_texto(tip.texto[0], std::strlen(tip.texto[0]));
            const int tx = std::min(cell_x, a.gpu.ancho() - 4 - w);
            const int ty = cell_y + 32 + 12 > a.gpu.alto() ? cell_y - 12 : cell_y + 32;
            for (int i = 0; i < tip.n; ++i) g.texto_sombra(tip.texto[i], tx, ty + 12 * i, KEY_TIP, color);
        } else {
            const int lines = tip.n - tip.nombre, extra = tip.nombre == 2 ? 12 : 0;
            const int h = 12 + extra + 12 * lines + 10;
            int top = cell_y + 32;
            if (top > gy + 161) top = std::max(gy + 10, top - 12 * lines - extra - 52);
            else if (top + h > gy + 330) top = gy + 330 - h;
            draw_original_hover_box(a, gx, top, 142, h);
            for (int i = 0; i < tip.n; ++i) g.texto_sombra(tip.texto[i], gx + 5, top + 5 + 12 * i, KEY_TIP, color);
        }
    }
}

}  // namespace lin
