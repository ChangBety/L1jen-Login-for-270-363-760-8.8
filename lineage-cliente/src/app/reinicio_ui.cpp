// Reset attributes with the Candle of Reminiscence (49142): talk to Lolo (Gludio) and the
// server takes the character to a separate room (map 997) and sends S_CharReset 1. The player:
//  1. allocates the 75 initial points, as when creating the character (the server does not validate:
//     each attribute between the class base and base + bonus, and the sum 75);
//  2. levels up to the previous level: one or ten at a time up to 50; from there each level adds one
//     point to the chosen attribute; the last level finishes (C_CharReset 2, 8 + attribute);
//  3. if there were elixirs, the server asks to allocate those points (S_CharReset 3) and the 6
//     final attributes are sent.
// On finish, the server saves, removes the candle and leaves the character in Gludio.
// 用追忆之烛（49142）重置属性：与 Lolo（古鲁丁）对话，
// 服务器把角色带到一个独立房间（地图 997）并发送 S_CharReset 1。玩家：
//  1. 分配 75 点初始点数，如同创建角色时（服务器不校验：
//     每个属性在职业基础值与基础值 + 加成之间，总和为 75）；
//  2. 升级到原来的等级：到 50 级前每次升 1 级或 10 级；从那以后每级给所选
//     属性加一点；最后一级结束（C_CharReset 2，8 + 属性）；
//  3. 若曾有灵药，服务器要求分配这些点数（S_CharReset 3），并发送 6
//     个最终属性。
// 结束后，服务器保存、移除蜡烛，并把角色留在古鲁丁。
#include <cstdio>
#include "app/app.h"

namespace lin {

namespace {

constexpr int ANCHO = 300, ALTO = 250;
constexpr const char* NOMBRES[6] = {"STR", "INT", "WIS", "DEX", "CON", "CHA"};
// C_CharReset order (str, int, wis, dex, con, cha) -> creation table order (str, dex, con, wis, cha, int).
// C_CharReset 顺序（力量、智力、智慧、敏捷、体质、魅力）-> 创建表顺序（力量、敏捷、体质、智慧、魅力、智力）。
constexpr int A_CREAR[6] = {0, 5, 3, 1, 2, 4};

int clase(const App& a) { return a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size()) ? a.pjs[a.pj_sel].v[PJ_CLASE] : 0; }
int base_de(const App& a, int i) { return stats_base_clase(clase(a))[A_CREAR[i]]; }

int libres_inicial(const App& a) {
    int suma = 0;
    for (int i = 0; i < 6; ++i) suma += base_de(a, i) + a.reinicio.extra[i];
    return 75 - suma;
}

}  // namespace

void eventos_reinicio(App& a, const Evento& e) {
    if (e.tipo != Ev::REINICIO) return;
    ReinicioAtributos& r = a.reinicio;
    if (e.v[RE_TIPO] == 1) {
        r = {};
        r.fase = ReinicioAtributos::INICIAL;
        r.hp = e.v[RE_HP];
        r.mp = e.v[RE_MP];
        r.ac = e.v[RE_AC];
        r.maximo = e.v[RE_MAX];
        for (int i = 0; i < 6; ++i) r.stats[i] = static_cast<u8>(base_de(a, i));
    } else if (e.v[RE_TIPO] == 2) {
        r.fase = ReinicioAtributos::SUBIR;
        r.nivel = e.v[RE_NIVEL];
        r.maximo = e.v[RE_MAX];
        r.hp = e.v[RE_HP];
        r.mp = e.v[RE_MP];
        r.ac = e.v[RE_AC];
        for (int i = 0; i < 6; ++i) r.stats[i] = static_cast<u8>(e.v[RE_FUE + i]);
    } else {
        r.fase = ReinicioAtributos::ELIXIR;
        r.puntos = e.v[RE_PUNTOS];
        for (u8& x : r.extra) x = 0;
    }
}

void dibujar_reinicio(App& a) {
    ReinicioAtributos& r = a.reinicio;
    if (r.fase == ReinicioAtributos::CERRADO) return;
    if (r.fase == ReinicioAtributos::CERRADO) return;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const int x = (a.gpu.ancho() - ANCHO) / 2, y = (a.gpu.alto() - ALTO) / 3;
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 90);
    ui::recuadro(g, x, y, ANCHO, ALTO, 240);
    char t[96];
    g.texto("Reset Attributes", static_cast<float>(x + 10), static_cast<float>(y + 8), kt, ui::COLOR_TITULO);

    const bool inicial = r.fase == ReinicioAtributos::INICIAL, elixir = r.fase == ReinicioAtributos::ELIXIR;
    const int libres = inicial ? libres_inicial(a) : elixir ? r.puntos - [&] {
        int s = 0;
        for (u8 v : r.extra) s += v;
        return s;
    }() : 0;
    if (inicial) std::snprintf(t, sizeof t, "Initial stats: %d points left", libres);
    else if (elixir) std::snprintf(t, sizeof t, "Elixir points: %d left", libres);
    else std::snprintf(t, sizeof t, "Level %d / %d   HP %d  MP %d  AC %d", r.nivel, r.maximo, r.hp, r.mp, r.ac);
    g.texto(t, static_cast<float>(x + 10), static_cast<float>(y + 30), kt, ui::COLOR_TEXTO);

    // The six attributes; in the initial and elixir phases, with − and +.
    // 六个属性；在初始和灵药阶段，带 − 和 +。
    for (int i = 0; i < 6; ++i) {
        const int fy = y + 54 + i * 22;
        const int valor = (inicial ? base_de(a, i) : r.stats[i]) + ((inicial || elixir) ? r.extra[i] : 0);
        std::snprintf(t, sizeof t, "%s  %2d", NOMBRES[i], valor);
        g.texto(t, static_cast<float>(x + 16), static_cast<float>(fy + 3), kt, ui::COLOR_TEXTO);
        if (inicial || elixir) {
            const int tope = inicial ? bonus_clase(clase(a)) : 255;
            if (ui::boton_texto(g, e, "-", x + 100, fy, 22, 18) && r.extra[i] > 0) --r.extra[i];
            if (ui::boton_texto(g, e, "+", x + 126, fy, 22, 18) && libres > 0 && r.extra[i] < tope) ++r.extra[i];
        }
    }

    const int by = y + ALTO - 28;
    if (inicial) {
        if (libres == 0 && ui::boton_texto(g, e, "OK", x + ANCHO - 86, by, 76, 20)) {
            u8 v[6];
            for (int i = 0; i < 6; ++i) v[i] = static_cast<u8>(base_de(a, i) + r.extra[i]);
            enviar(a, cmd::reinicio(a.op, 1, {v[0], v[1], v[2], v[3], v[4], v[5]}));
        }
    } else if (elixir) {
        if (libres == 0 && ui::boton_texto(g, e, "Finish", x + ANCHO - 86, by, 76, 20)) {
            u8 v[6];
            for (int i = 0; i < 6; ++i) v[i] = static_cast<u8>(r.stats[i] + r.extra[i]);
            enviar(a, cmd::reinicio(a.op, 3, {v[0], v[1], v[2], v[3], v[4], v[5]}));
            r.fase = ReinicioAtributos::CERRADO;
        }
    } else if (r.nivel < std::min(r.maximo, 50)) {
        // Up to 50, no points: one or ten at a time (without passing 50, which would lose the points).
        // 到 50 级前没有点数：每次升 1 或 10 级（不超过 50，否则会失去点数）。
        if (ui::boton_texto(g, e, "+1 level", x + 120, by, 80, 20)) enviar(a, cmd::reinicio(a.op, 2, {0}));
        if (r.nivel + 10 <= std::min(r.maximo, 50) && ui::boton_texto(g, e, "+10", x + ANCHO - 86, by, 76, 20))
            enviar(a, cmd::reinicio(a.op, 2, {7}));
    } else {
        // From 50, each level with its point; the last level (or the max if it is ≤ 50) finishes.
        // 从 50 级开始，每级带一个点数；最后一级（或最大值 ≤ 50 时的最大值）结束。
        const bool ultimo = r.maximo <= 50 || r.nivel >= r.maximo - 1;
        g.texto(r.maximo <= 50 ? "Done." : ultimo ? "Last level: pick a stat" : "Next level: pick a stat",
                static_cast<float>(x + 160), static_cast<float>(y + 57), kt, rgba(255, 230, 150));
        if (r.maximo <= 50) {
            if (ui::boton_texto(g, e, "Finish", x + ANCHO - 86, by, 76, 20)) {
                enviar(a, cmd::reinicio(a.op, 2, {8, 0}));
                r.fase = ReinicioAtributos::CERRADO;  // if elixirs are missing, S_CharReset 3 reopens it
                // 若缺少灵药，S_CharReset 3 会重新打开它。
            }
        } else {
            for (int i = 0; i < 6; ++i)
                if (ui::boton_texto(g, e, "+1", x + 100, y + 54 + i * 22, 30, 18)) {
                    enviar(a, ultimo ? cmd::reinicio(a.op, 2, {8, static_cast<u8>(i + 1)}) : cmd::reinicio(a.op, 2, {static_cast<u8>(i + 1)}));
                    if (ultimo) r.fase = ReinicioAtributos::CERRADO;
                }
        }
    }
    // The keyboard belongs to the dialog while it is open.
    // 对话框打开期间，键盘归该对话框所有。
    e.ntexto = 0;
    e.enter = e.escape = false;
}

}  // namespace lin
