// Auto-buffs (PLAN_JUGABILIDAD.md, point 4): six slots to the right of the shortcut bar with
// own buffs that recast themselves when they end, and an "Auto" switch above (off by
// default). They are filled by dragging a spell from the magic window or from the bar; among them
// dragging reorders and right click empties. It is a client-side macro: it sends the same
// C_UseSkill as the player by hand, with the same wait between spells, and does not cut what the
// character is doing (waits until it stops). It is not paused in towns. With the auto-potion
// they share a turn (TurnoAuto): if several expire together, they go one at a time, with ESPACIO_AUTO_MS between them. It is saved per character
// in settings.ini: "autobuffs=Name:1|43,42,0,0,0,0" (on and the spells).
// Also the blue (mana), wisdom, haste (common and greater) and brave potions, and the elven
// wafer, dragged from the inventory or the bar
// (POCIONES_AUTO, with id from POCION_AUTO): they are taken with the C_UseItem of a double click, and as drinking
// cuts nothing, also while walking or fighting.
// 自动增益（PLAN_JUGABILIDAD.md，第 4 点）：快捷栏右侧的六个格，
// 放自身的增益，结束时会自动重新施放，上方有一个 “Auto” 开关（默认
// 关闭）。从魔法窗口或快捷栏拖动法术来填充；在它们之间
// 拖动可重排，右键清空。这是一个客户端宏：它发送与玩家手动
// 相同的 C_UseSkill，法术之间有相同的等待，并且不会打断角色
// 正在做的事（等它停下）。在城镇中不会暂停。它与自动药水
// 共享一个回合（TurnoAuto）：若多个同时到期，会逐个发出，它们之间间隔 ESPACIO_AUTO_MS。按角色保存在
// settings.ini：“autobuffs=名称:1|43,42,0,0,0,0”（开关和法术）。
// 还有蓝色（法力）、智慧、加速（普通和高级）和勇敢药水，以及精灵
// 威化饼，从背包或快捷栏
// 拖动（POCIONES_AUTO，id 来自 POCION_AUTO）：用双击的 C_UseItem 服用，由于喝药
// 不会打断任何事，行走或战斗时也可以。
#include <charconv>
#include <cstring>
#include "app/app.h"

namespace lin {

namespace {

constexpr int CELDA = CELDA_AUTO, PASO = CELDA + 2;
const u32 VERDE = rgba(90, 170, 90);
constexpr u64 GRACIA_AL_ENTRAR_MS = 5000;

// Sets (or empties, with 0) a slot. What was requested or launched there was from another spell: forgotten.
// 设置（或用 0 清空）一个格。在那里请求或施放的属于另一个法术：遗忘。
void poner(App& a, int i, u32 id) {
    AutoBuffs& ab = a.autobuffs;
    if (ab.pidiendo == i) ab.pidiendo = -1;
    if (ab.ultimo == i) ab.ultimo = -1;
    CasilleroAuto& c = ab.c[i];
    c = {};
    if (!id) return;
    c.hechizo = id;
    if (const PocionAuto* p = pocion_auto(id)) {
        c.duracion_ms = p->duracion_s * 1000ull;
        return;
    }
    c.mp = a.hechizos[id].mp;
    c.duracion_ms = a.hechizos[id].duracion_s * 1000ull;
}

void cargar(App& a) {
    AutoBuffs& ab = a.autobuffs;
    ab.de = nombre_personaje(a);
    ab.encendido = false;
    ab.arrastrando = ab.pidiendo = ab.ultimo = -1;
    ab.apretado_interruptor = false;
    // On entry, the icons of the buffs still active on the server arrive later: without this
    // wait they would all be recast.
    // 进入时，服务器上仍生效的增益图标稍后到达：没有这段
    // 等待，它们会全部被重新施放。
    ab.desde_ms = a.entrada.ahora_ms + GRACIA_AL_ENTRAR_MS;
    for (int i = 0; i < CASILLEROS_AUTO; ++i) poner(a, i, 0);
    std::string_view v = valor_de_personaje(a.cfg.autobuffs, ab.de);
    const size_t barra = v.find('|');
    if (barra == std::string_view::npos) return;
    ab.encendido = v.substr(0, barra) == "1";
    v = v.substr(barra + 1);
    for (int i = 0; i < CASILLEROS_AUTO && !v.empty(); ++i) {
        std::string_view t = v.substr(0, v.find(','));
        v = t.size() < v.size() ? v.substr(t.size() + 1) : std::string_view{};
        u32 id = 0;
        std::from_chars(t.data(), t.data() + t.size(), id);
        if (id && (pocion_auto(id) || acepta_autobuff(a.hechizos[id]))) poner(a, i, id);
    }
}

void guardar(App& a) {
    std::string v = a.autobuffs.encendido ? "1|" : "0|";
    for (int i = 0; i < CASILLEROS_AUTO; ++i) {
        v += std::to_string(a.autobuffs.c[i].hechizo);
        if (i + 1 < CASILLEROS_AUTO) v += ',';
    }
    poner_valor_de_personaje(a.cfg.autobuffs, a.autobuffs.de, v);
    guardar_config(a.cfg);
}

// Something a spell would cut or that does not allow casting it: walking, attacking, another spell underway or
// waiting, an exchange, ghost mode.
// 法术会打断或不允许施放的情况：行走、攻击、另一个法术进行中或
// 等待中、交易、幽灵模式。
bool ocupado(const App& a, u64 ahora) {
    const EntradaFrame& e = a.entrada;
    const TablaObjetos& o = a.mundo.objetos;
    const Slot s = o.buscar(a.mundo.jugador.id);
    return s == SIN_SLOT || e.presionado || e.medio_presionado || e.arriba || e.abajo || e.izquierda || e.derecha ||
           a.objetivo || a.ataque_sostenido || a.hechizo_pendiente || a.hechizo_apuntando || ahora < a.hechizo_listo_ms ||
           ahora < a.fin_ataque || moviendose(a.mundo, s, ahora) || a.intercambio.abierto ||
           (o.col<O_FLAGS>()[s] & FLAG_FANTASMA);
}

// Icon of what is in a slot: the inventory one of the potion or the spell one (0 if it has none).
// 格中物品的图标：药水的背包图标或法术图标（没有则为 0）。
u16 icono_casillero(const App& a, u32 id) {
    const PocionAuto* p = pocion_auto(id);
    return p ? p->gfx : static_cast<u16>(a.hechizos[id].icono);
}

int y_interruptor(const App& a) { return a.autobuffs.y - ALTO_GLIFO - 5; }

}  // namespace

int autobuff_bajo_puntero(const App& a) {
    if (!a.cfg.usar_autobuffs) return -1;
    const EntradaFrame& e = a.entrada;
    const int dx = e.mx - a.autobuffs.x, dy = e.my - a.autobuffs.y;
    if (dx < 0 || dy < 0 || dx >= ANCHO_AUTO || dy >= CELDA || dx % PASO >= CELDA) return -1;
    return dx / PASO;
}

bool sobre_autobuffs(const App& a) {
    if (!a.cfg.usar_autobuffs) return false;
    const EntradaFrame& e = a.entrada;
    const int x = a.autobuffs.x, y = y_interruptor(a);
    return e.mx >= x - 4 && e.mx < x + ANCHO_AUTO + 4 && e.my >= y && e.my < a.autobuffs.y + CELDA + 4;
}

void poner_autobuff(App& a, int casillero, u32 id) {
    if (casillero < 0 || casillero >= CASILLEROS_AUTO) return;
    if (!pocion_auto(id) && !acepta_autobuff(a.hechizos[id])) {
        a.chat.agregar("Auto-buff: only buffs you can cast on yourself.", rgba(255, 200, 120), CHAT_SISTEMA);
        return;
    }
    for (int i = 0; i < CASILLEROS_AUTO; ++i)  // uno solo por hechizo: se mueve
        if (i != casillero && a.autobuffs.c[i].hechizo == id) poner(a, i, 0);
    poner(a, casillero, id);
    guardar(a);
}

void poner_autobuff_item(App& a, int casillero, ObjId item) {
    const Slot s = a.mundo.inventario.items.buscar(item);
    const u32 id = s != SIN_SLOT ? pocion_auto_de_item(a.mundo.inventario, s) : 0;
    if (id) poner_autobuff(a, casillero, id);
    else a.chat.agregar("Auto-buff: of the items, only blue, wisdom, haste and brave potions and elven wafers.", rgba(255, 200, 120), CHAT_SISTEMA);
}

void procesar_autobuffs(App& a) {
    if (!a.cfg.usar_autobuffs) return;
    AutoBuffs& ab = a.autobuffs;
    if (ab.de != nombre_personaje(a)) cargar(a);
    const u64 ahora = a.entrada.ahora_ms;
    // The requested one: it went out (paso_hechizo_pendiente marks hechizo_lanzado_ms) or was canceled (a click).
    // 所请求的：已发出（paso_hechizo_pendiente 标记 hechizo_lanzado_ms）或被取消（一次点击）。
    if (ab.pidiendo >= 0) {
        CasilleroAuto& c = ab.c[ab.pidiendo];
        if (a.hechizo_lanzado_ms >= ab.pedido_ms) {
            c.lanzado_ms = a.hechizo_lanzado_ms;
            ab.turno.usado(a.hechizo_lanzado_ms);  // went out later than requested: the space counts from there
            // 比请求的更晚发出：间隔从那时算起。
            ab.ultimo = ab.pidiendo;
            ab.pidiendo = -1;
        } else if (a.hechizo_pendiente != c.hechizo) {
            ab.pidiendo = -1;
        }
    }
    // Another spell went out after the last auto-buff: a "failed" that arrives is no longer from this one.
    // 另一个法术在最后一次自动增益后发出：到达的 “失败” 不再属于它。
    if (ab.ultimo >= 0 && a.hechizo_lanzado_ms > ab.c[ab.ultimo].lanzado_ms) ab.ultimo = -1;
    for (CasilleroAuto& c : ab.c)
        if (c.hechizo && !c.efecto_visto && resta_efecto_de_hechizo(a.mundo.jugador, c.hechizo, ahora)) c.efecto_visto = true;
    if (!ab.encendido || ab.pidiendo >= 0 || ahora < ab.desde_ms || !ab.turno.libre(ahora)) return;
    // Busy: no spells are cast, but potions are: choose only among them.
    // 忙碌时不施放法术，但药水可以：只在它们之间选择。
    CasilleroAuto libres[CASILLEROS_AUTO];
    const bool sin_hechizos = ocupado(a, ahora);
    for (int k = 0; k < CASILLEROS_AUTO; ++k)
        if (!sin_hechizos || pocion_auto(ab.c[k].hechizo)) libres[k] = ab.c[k];
    const int i = elegir_autobuff(a.mundo.jugador, libres, CASILLEROS_AUTO, ahora);
    if (i < 0) return;
    const u32 id = ab.c[i].hechizo;
    if (const PocionAuto* p = pocion_auto(id)) {
        // Fast without a timed effect (an equipped haste item: S_SkillHaste with -1): not needed.
        // 无定时效果的快速（装备的加速物品：带 -1 的 S_SkillHaste）：不需要。
        if (p->clase == EA_HASTE && a.mundo.jugador.haste == 1 && !resta_efecto_de_hechizo(a.mundo.jugador, id, ahora)) {
            ab.c[i].reintentar_ms = ahora + 1000;
        } else if (const ObjId item = buscar_pocion_auto(a.mundo.inventario, id)) {
            usar_item(a, item);
            ab.c[i].lanzado_ms = ahora;
            ab.turno.usado(ahora);
        } else {
            ab.c[i].reintentar_ms = ahora + ESPERA_FALLO_MS;  // none left: do not search every frame
            // 没有剩余：不要每帧搜索。
        }
        return;
    }
    pedir_hechizo(a, id, a.hechizos[id].con_objetivo ? a.mundo.jugador.id : 0);
    if (a.hechizo_pendiente == id) {
        ab.pidiendo = i;
        ab.pedido_ms = ahora;
        ab.turno.usado(ahora);
    } else {
        ab.c[i].reintentar_ms = ahora + ESPERA_FALLO_MS;  // it does not know: do not insist every frame
        // 它不知道：不要每帧坚持。
    }
}

// "Insufficient MP" (278) or "the spell failed" (280) shortly after casting one: that slot
// waits ESPERA_FALLO_MS, and stops counting as cast (the effect is not there).
// 施放后不久出现 “MP 不足”（278）或 “法术失败”（280）：该格
// 等待 ESPERA_FALLO_MS，并停止算作已施放（效果不在）。
void eventos_autobuffs(App& a, const Evento& e) {
    AutoBuffs& ab = a.autobuffs;
    if (e.tipo != Ev::MENSAJE_SERVIDOR || (e.v[MS_ID] != 278 && e.v[MS_ID] != 280) || ab.ultimo < 0) return;
    CasilleroAuto& c = ab.c[ab.ultimo];
    const u64 ahora = a.entrada.ahora_ms;
    if (ahora - c.lanzado_ms < ESPERA_RESPUESTA_MS) {
        c.lanzado_ms = 0;
        c.reintentar_ms = ahora + ESPERA_FALLO_MS;
    }
    ab.ultimo = -1;
}

void dibujar_autobuffs(App& a) {
    if (!a.cfg.usar_autobuffs || !a.cfg.ui_simple) return;
    AutoBuffs& ab = a.autobuffs;
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    const u64 ahora = e.ahora_ms;
    const int x0 = ab.x, y = ab.y;
    const u64 kf = clave_orden(CAPA_UI, 5), ki = clave_orden(CAPA_UI, 6), kt = clave_orden(CAPA_UI_TEXTO, 5);
    const bool arrastrando_algo = a.arrastrando || a.arrastrando_hechizo || a.arrastrando_atajo >= 0 || ab.arrastrando >= 0;

    // Switch above the first slot: green when on.
    // 第一个格上方的开关：开启时绿色。
    const int ty = y_interruptor(a), th = ALTO_GLIFO + 3;
    const bool sobre_int = ui::sobre(e, x0, ty, CELDA, th);
    g.gpu().rectangulo(x0, ty, CELDA, th, kf, ab.encendido ? rgba(40, 110, 40, 230) : rgba(20, 18, 15, sobre_int ? 230 : 200));
    g.texto("Auto", static_cast<float>(x0 + (CELDA - ancho_texto("Auto", 4)) / 2), static_cast<float>(ty + 1), kt,
            ab.encendido ? rgba(220, 255, 220) : rgba(160, 150, 130));
    // Only if the button was pressed on it: dropping something dragged there does not change it.
    // 只有按钮在其上按下才算：把拖动的东西放到那里不会改变它。
    if (e.pulsado) ab.apretado_interruptor = sobre_int && !arrastrando_algo;
    if (e.clic && sobre_int && ab.apretado_interruptor) {
        ab.encendido = !ab.encendido;
        guardar(a);
    }
    if (e.clic) ab.apretado_interruptor = false;

    const int bajo = autobuff_bajo_puntero(a);
    const bool trayendo = ((a.arrastrando && e.presionado) || a.arrastrando_hechizo || a.arrastrando_atajo >= 0 || ab.arrastrando >= 0) && bajo >= 0;
    for (int i = 0; i < CASILLEROS_AUTO; ++i) {
        const int x = x0 + i * PASO;
        const CasilleroAuto& c = ab.c[i];
        g.gpu().rectangulo(x, y, CELDA, CELDA, kf, i == bajo ? (trayendo ? rgba(60, 90, 40, 230) : rgba(45, 55, 35, 230)) : rgba(20, 18, 15, 200));
        g.gpu().rectangulo(x, y, CELDA, 1, kf + 1, VERDE);
        g.gpu().rectangulo(x, y + CELDA - 1, CELDA, 1, kf + 1, VERDE);
        g.gpu().rectangulo(x, y, 1, CELDA, kf + 1, VERDE);
        g.gpu().rectangulo(x + CELDA - 1, y, 1, CELDA, kf + 1, VERDE);
        if (!c.hechizo || (i == ab.arrastrando && e.presionado && arrastre_movido(a))) continue;
        const Hechizo& h = a.hechizos[c.hechizo];
        const bool disponible = pocion_auto(c.hechizo) ? buscar_pocion_auto(a.mundo.inventario, c.hechizo) != 0
                                                       : a.mundo.jugador.sabe(c.hechizo) && a.mundo.jugador.mp >= c.mp;
        const u32 color = disponible ? BLANCO : rgba(110, 110, 110);
        if (const u16 icono = icono_casillero(a, c.hechizo)) g.gpu().dibujar(g.icono(icono), x + 1, y + 1, ki, color);
        else g.texto(h.nombre.substr(0, 4), static_cast<float>(x + 2), static_cast<float>(y + 11), kt, color);
        // What is left of the effect, at the bottom inside the slot ("29m", "45s").
        // 效果剩余时间，在格内底部（“29m”、“45s”）。
        if (const u64 resta = (resta_efecto_de_hechizo(a.mundo.jugador, c.hechizo, ahora) + 999) / 1000; resta > 1) {
            char d[24];  // 20 digits of a u64, the unit and the zero
            // u64 的 20 位数字、单位和零。
            if (resta >= 60) std::snprintf(d, sizeof d, "%llum", static_cast<unsigned long long>((resta + 59) / 60));
            else std::snprintf(d, sizeof d, "%llus", static_cast<unsigned long long>(resta));
            g.texto_sombra(d, static_cast<float>(x + CELDA - 2 - ancho_texto(d, std::strlen(d))),
                           static_cast<float>(y + CELDA - 1 - ALTO_GLIFO), kt + (2ull << 24), rgba(220, 255, 220));
        }
    }

    // Name under the pointer.
    // 指针下的名称。
    if (bajo >= 0 && !trayendo && ab.c[bajo].hechizo) {
        const PocionAuto* p = pocion_auto(ab.c[bajo].hechizo);
        const std::string_view n = p ? p->nombre : std::string_view(a.hechizos[ab.c[bajo].hechizo].nombre);
        const int w = ancho_texto(n.data(), n.size());
        const int tx = std::max(4, std::min(e.mx - w / 2, a.gpu.ancho() - w - 4)), tyy = ty - ALTO_GLIFO - 6;
        g.gpu().rectangulo(tx - 4, tyy - 3, w + 8, ALTO_GLIFO + 6, clave_orden(CAPA_UI, 30), rgba(0, 0, 0, 220));
        g.texto(n, static_cast<float>(tx), static_cast<float>(tyy), clave_orden(CAPA_UI_TEXTO, 30), rgba(255, 255, 254));
    }

    // Drag between slots (reorder) or outside (empty); right click empties.
    // 在格之间拖动（重排）或拖到外面（清空）；右键清空。
    if (e.pulsado && bajo >= 0 && ab.c[bajo].hechizo && !arrastrando_algo) {
        ab.arrastrando = bajo;
        a.arrastre_x0 = e.mx;
        a.arrastre_y0 = e.my;
    }
    if (ab.arrastrando >= 0 && e.presionado && arrastre_movido(a)) {
        if (const u16 icono = icono_casillero(a, ab.c[ab.arrastrando].hechizo))
            g.gpu().dibujar(g.icono(icono), e.mx - 16, e.my - 16, clave_orden(CAPA_ARRASTRE, 0));
    }
    if (e.clic && ab.arrastrando >= 0) {
        const int desde = ab.arrastrando;
        ab.arrastrando = -1;
        if (arrastre_movido(a) && bajo >= 0 && bajo != desde) {
            std::swap(ab.c[desde], ab.c[bajo]);
            if (ab.ultimo == desde) ab.ultimo = bajo;
            else if (ab.ultimo == bajo) ab.ultimo = desde;
            ab.pidiendo = -1;
            guardar(a);
        } else if (arrastre_movido(a) && !sobre_autobuffs(a)) {
            poner(a, desde, 0);
            guardar(a);
        }
    }
    if (e.clic_derecho && bajo >= 0 && ab.c[bajo].hechizo) {
        poner(a, bajo, 0);
        guardar(a);
    }
}

}  // namespace lin
