// Pets and summons.
//  - S_PetCtrlMenu adds or removes one from the list: to the left of the shortcut bar, with its
//    health (S_HpMeter).
//    A click on the name, or on its body, talks to it (the server answers with its "anicom" or
//    "moncom" menu: attack, defend,
//    stay, gather items, release it...) and "Bag" asks for its inventory (C_PetMenu -> S_PetInventory,
//    shown in the NPC window: a click uses or equips the item with C_UsePetItem).
//  - The menu's "Attack" makes the server send S_SelectTarget: the next click on a
//    character or monster is its target (C_SelectTarget); right click or Esc cancel.
//  - S_TrueTarget (elf skill): a mark over the target for 16 s.
// 宠物与召唤物。
//  - S_PetCtrlMenu 向列表添加或移除一个：位于快捷栏左侧，带其
//    生命值（S_HpMeter）。
//    点击名称或其身体会与它对话（服务器用其 “anicom” 或
//    “moncom” 菜单回应：攻击、防御、
//    停留、收集物品、释放它……），“Bag” 请求其背包（C_PetMenu -> S_PetInventory，
//    显示在 NPC 窗口中：点击用 C_UsePetItem 使用或装备物品）。
//  - 菜单的 “Attack” 使服务器发送 S_SelectTarget：下一次点击
//    角色或怪物即为其目标（C_SelectTarget）；右键或 Esc 取消。
//  - S_TrueTarget（精灵技能）：目标上方的标记，持续 16 秒。
#include "app/app.h"

namespace lin {

namespace {

constexpr int FILA = ALTO_GLIFO + 8, ANCHO_LISTA = 122, BOTON = 32;
constexpr u64 MS_MARCA = 16000;

// To the left of the shortcut bar, with the last row at its height (below the windows).
// 位于快捷栏左侧，最后一行与其齐平（在窗口下方）。
int y_lista(const App& a) { return a.barra_y + 36 - static_cast<int>(a.mascotas.size()) * FILA; }

}  // namespace

void eventos_mascotas(App& a, const Evento& e) {
    switch (e.tipo) {
    case Ev::MASCOTA: {
        auto it = std::find_if(a.mascotas.begin(), a.mascotas.end(), [&](const Mascota& m) { return m.id == e.id; });
        if (!e.v[MA_AGREGAR]) {
            if (it != a.mascotas.end()) a.mascotas.erase(it);
        } else if (it == a.mascotas.end()) {
            a.mascotas.push_back({e.id, std::string(e.s[0])});
            a.ventana_mascota = true;  // the summon opens its window (S_PetCtrlMenu, 0x495473)
            // 召唤物打开其窗口（S_PetCtrlMenu，0x495473）。
        }
        break;
    }
    case Ev::ELEGIR_OBJETIVO_MASCOTA: a.mascota_eligiendo = e.id; break;
    case Ev::MARCA_OBJETIVO:
        a.marca_objetivo = e.id;
        a.marca_texto.assign(e.s[0]);
        a.fin_marca = a.entrada.ahora_ms + MS_MARCA;
        break;
    default: break;
    }
}

bool sobre_mascotas(const App& a) {
    return a.cfg.ui_simple && !a.mascotas.empty() && ui::sobre(a.entrada, 4, y_lista(a), ANCHO_LISTA + 4, static_cast<int>(a.mascotas.size()) * FILA);
}

void procesar_mascotas(App& a) {
    if (!a.mascota_eligiendo) return;
    EntradaFrame& e = a.entrada;
    if (a.mundo.objetos.buscar(a.mascota_eligiendo) == SIN_SLOT || e.clic_derecho || e.escape) {
        a.mascota_eligiendo = 0;
        e.escape = false;  // Esc cancels only this
        // Esc 只取消这一项。
        return;
    }
    if (e.pulsado && !sobre_alguna_ventana(a) && !sobre_barra(a) && !sobre_mascotas(a)) {
        a.clic_consumido = true;  // the click neither makes the own character attack nor walk
        // 该点击既不会让自身角色攻击，也不会让其行走。
        const ObjId obj = objeto_bajo_puntero(a);
        if (obj == a.mascota_eligiendo) return;  // the same pet: keep choosing
        // 同一只宠物：继续选择。
        if (obj) enviar(a, cmd::objetivo_mascota(a.op, a.mascota_eligiendo, obj));
        a.mascota_eligiendo = 0;  // a click on the ground cancels
        // 点击地面取消。
    }
}

// ---- Original pet window (frame 1170; ctor 0x495473, draw 0x494880, order handler 0x494650 of S3EP1U.bin) ----
//  - background 1169 at (7,7), frame 1170, ornament 1171, close 1177 at (165,17), drag area (1,5,189,20);
//  - order buttons (image, hover = image + 1) at x 45 / 79 / 113, y 180 and 214: aggressive 1183, defensive 1185, stay 1193 /
//    spread 1187, alert 1179, and 1191 (the exe's case 7 closes the window: the fork puts "attackchr" there, the only way to
//    order an attack). Each sends the pet's NPC action (0x4a7df0 "cdss" 0x41 + name; here C_NPCAction on the pet).
//  - the pet's HP is the percentage from S_HpMeter (the server sends no level / exp / hunger for pets: the NAME / LEVEL / Exp /
//    MP / State / Hunger fields of the art stay empty). The bag (1351, 0x547 of the second window variant) opens the pet's bag.
// Unverified: the positions of the name and HP bar (estimated over the art), which of the two ctor variants the US client uses for
// tamed pets (the fork shows this one for pets and summons alike), the tooltips (texts 884..892).
// ---- 原版宠物窗口（边框 1170；S3EP1U.bin 的构造函数 0x495473、绘制 0x494880、命令处理 0x494650）----
//  - 背景 1169，位于 (7,7)，边框 1170，装饰 1171，关闭 1177，位于 (165,17)，拖动区域 (1,5,189,20)；
//  - 命令按钮（图像，悬停 = 图像 + 1），x 为 45 / 79 / 113，y 为 180 和 214：攻击 1183、防御 1185、停留 1193 /
//    散开 1187、警戒 1179，以及 1191（exe 的 case 7 关闭窗口：该分支在那里放 “attackchr”，这是
//    下令攻击的唯一方式）。每个都发送宠物的 NPC 动作（0x4a7df0 “cdss” 0x41 + 名称；此处为对宠物的 C_NPCAction）。
//  - 宠物的 HP 是来自 S_HpMeter 的百分比（服务器不发送宠物的等级/经验/饥饿度：美术的 NAME / LEVEL / Exp /
//    MP / State / Hunger 字段保持为空）。背包（1351，第二窗口变体的 0x547）打开宠物的背包。
// 未验证：名称和 HP 条的位置（在美术上估算）、美国客户端对
// 驯服宠物使用两个构造函数变体中的哪一个（该分支对宠物和召唤物都显示这个）、工具提示（文本 884..892）。
namespace {

struct PetBtn { u32 img; int x, y; const char* accion; int tip; };
constexpr PetBtn PET_BTNS[] = {{1183, 45, 180, "aggressive", 884}, {1185, 79, 180, "defensive", 888}, {1193, 113, 180, "stay", 887},
                               {1187, 45, 214, "extend", 889},     {1179, 79, 214, "alert", 890},     {1191, 113, 214, "attackchr", 892}};
constexpr u32 IMG_PET_BG = 1169, IMG_PET_FRAME = 1170, IMG_PET_ORN = 1171, IMG_PET_CLOSE = 1177, IMG_PET_BAG = 1351;

}  // namespace

bool mascota_orig_abierta(const App& a) { return !a.cfg.ui_simple && a.ventana_mascota && !a.mascotas.empty(); }

Rect rect_mascota_orig(const App& a) {
    const RegionAtlas f = a.g ? a.g->img(IMG_PET_FRAME) : RegionAtlas{};
    return {16, 60, f.w, f.h};
}

void dibujar_mascota_orig(App& a) {
    if (!mascota_orig_abierta(a)) return;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    arrastrar_ventana(a, IdVentana::MASCOTA);
    const Rect r = rect_ventana(a, IdVentana::MASCOTA);
    if (a.mascota_activa >= a.mascotas.size()) a.mascota_activa = 0;
    const Mascota& m = a.mascotas[a.mascota_activa];
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 16), ko = clave_orden(CAPA_UI, 15), kc = clave_orden(CAPA_UI, 16);
    if (draw_original_frame(a, r.x, r.y, IMG_PET_BG, 7, 7, IMG_PET_FRAME, 165, 17) || e.escape) {
        a.ventana_mascota = false;
        e.escape = false;
        return;
    }
    (void)IMG_PET_CLOSE;
    g.gpu().dibujar(g.img(IMG_PET_ORN), r.x - 2, r.y + 11, ko);
    const TablaObjetos& o = a.mundo.objetos;
    const Slot s = o.buscar(m.id);
    char nombre[128];
    const size_t n = expandir_desc(a.desc, s != SIN_SLOT ? texto(a.mundo, o.col<O_NOMBRE>()[s]) : std::string_view(m.nombre), nombre, sizeof nombre);
    if (a.mascotas.size() > 1 && ui::sobre(e, r.x + 20, r.y + 34, 140, ALTO_GLIFO + 4) && e.clic) a.mascota_activa = (a.mascota_activa + 1) % a.mascotas.size();
    g.texto_sombra({nombre, n}, static_cast<float>(r.x + 62), static_cast<float>(r.y + 38), kt, rgba(255, 255, 254));
    const u8 hp = s != SIN_SLOT ? o.col<O_HP>()[s] : 0xFF;
    if (hp <= 100) {
        RegionAtlas fill = g.img(1173);
        const int full = fill.w;
        fill.w = static_cast<u16>(full * hp / 100);
        if (fill.w > 0) g.gpu().dibujar(fill, r.x + 53, r.y + 70, kc);
    }
    for (const PetBtn& b : PET_BTNS) {
        if (draw_original_button(a, r.x + b.x, r.y + b.y, b.img, b.img + 1) && s != SIN_SLOT) enviar(a, cmd::accion_npc(a.op, m.id, b.accion));
    }
    if (draw_original_button(a, r.x + 73, r.y + 135, IMG_PET_BAG, IMG_PET_BAG + 1)) enviar(a, cmd::inventario_mascota(a.op, m.id));
}

void dibujar_mascotas(App& a) {
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    const u64 kf = clave_orden(CAPA_UI, 4), kt = clave_orden(CAPA_UI_TEXTO, 4);
    const TablaObjetos& o = a.mundo.objetos;
    int y = y_lista(a);
    for (size_t i = 0; a.cfg.ui_simple && i < a.mascotas.size(); ++i, y += FILA) {  // original UI: the pet window
        // 原版界面：宠物窗口。
        const Mascota& m = a.mascotas[i];
        const Slot s = o.buscar(m.id);
        const int x = 4, w_nombre = ANCHO_LISTA - BOTON - 4;
        const bool encima = ui::sobre(e, x, y, w_nombre, FILA - 2);
        g.gpu().rectangulo(x, y, w_nombre, FILA - 2, kf, encima ? rgba(60, 50, 35, 220) : rgba(20, 18, 15, 190));
        // Health, if the server sent it (S_HpMeter: % or 0xFF unknown).
        // 生命值，若服务器发送了（S_HpMeter：百分比，或 0xFF 表示未知）。
        const u8 hp = s != SIN_SLOT ? o.col<O_HP>()[s] : 0xFF;
        if (hp <= 100) g.gpu().rectangulo(x, y + FILA - 4, w_nombre * hp / 100, 2, kf + (1ull << 24), rgba(220, 50, 40));
        // The object's name in the world ("$N", translated); S_PetCtrlMenu brings it in the server's language.
        // 世界中对象的名称（“$N”，已翻译）；S_PetCtrlMenu 以服务器语言带来它。
        char nombre[128];
        const size_t n = expandir_desc(a.desc, s != SIN_SLOT ? texto(a.mundo, o.col<O_NOMBRE>()[s]) : std::string_view(m.nombre),
                                       nombre, sizeof nombre);
        g.texto({nombre, n}, static_cast<float>(x + 5), static_cast<float>(y + 3), kt,
                s != SIN_SLOT ? ui::COLOR_TEXTO : rgba(130, 120, 100));  // gray: out of sight
        // 灰色：在视野之外。
        if (encima && e.clic) enviar(a, cmd::hablar_npc(a.op, m.id));
        if (ui::boton_texto(g, e, "Bag", x + w_nombre + 4, y, BOTON, FILA - 2)) enviar(a, cmd::inventario_mascota(a.op, m.id));
    }
    if (a.mascota_eligiendo)
        g.texto_sombra("Choose the pet's target", static_cast<float>(e.mx + 14), static_cast<float>(e.my + 4),
                       clave_orden(CAPA_ARRASTRE, 1), rgba(255, 230, 120));
    if (a.marca_objetivo && e.ahora_ms >= a.fin_marca) a.marca_objetivo = 0;
}

}  // namespace lin
