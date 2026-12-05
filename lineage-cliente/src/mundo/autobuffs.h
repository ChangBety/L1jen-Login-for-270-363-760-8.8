// Auto-buffs (PLAN_JUGABILIDAD.md, item 4): which buff to re-cast and when. No app state,
// for the tests; the interface and casting live in app/autobuffs_ui.cpp.
#pragma once
#include <algorithm>
#include "mundo/inventario.h"
#include "mundo/mundo.h"
#include "recursos/hechizos.h"

namespace lin {

constexpr int CASILLEROS_AUTO = 6;
constexpr u64 MARGEN_AUTO_MS = 2000;       // renewed when the effect has less than this left
constexpr u64 ESPERA_FALLO_MS = 10000;     // after "MP insufficient" or "spell failed"
constexpr u64 ESPERA_RESPUESTA_MS = 3000;  // after casting it, how long the effect may take to appear

// Potions that also self-maintain. A slot holds its own id (POCION_AUTO + its
// place in POCIONES_AUTO, saved in settings.ini: new ones go at the end), outside the spell range.
// They are recognized like healing potions (autopocion.h): by the $N the name starts with,
// or, if it has none, by the icon. Data from L1J's etcitem and C_ItemUSe (common duration;
// the blessed one lasts a bit longer). Effect: the blue one (mana) sends S_SkillIconGFX 34 and the wisdom one
// S_SkillIconWisdomPotion (0x39); haste ones S_SkillHaste 1 (same as the spell); the
// brave one (knights) S_SkillBrave 1 and the waffle (elves) S_SkillBrave 3.
constexpr u32 POCION_AUTO = 1000;
constexpr u8 ICONO_POCION_AZUL = 34, ICONO_SABIDURIA = 0x39;  // EA_ICONO type
struct PocionAuto {
    u32 n;      // $N of the name
    u16 gfx;    // inventory icon
    u8 clase, tipo;  // its EfectoActivo
    u32 duracion_s;
    std::string_view nombre;
};
constexpr PocionAuto POCIONES_AUTO[] = {
    {232, 75, EA_ICONO, ICONO_POCION_AZUL, 600, "Blue Potion"},
    {944, 1529, EA_ICONO, ICONO_SABIDURIA, 300, "Wisdom Potion"},
    {234, 77, EA_HASTE, 1, 300, "Haste Potion"},
    {1652, 621, EA_HASTE, 1, 1800, "Greater Haste Potion"},  // "$1652 $234"
    {943, 79, EA_BRAVE, 1, 300, "Brave Potion"},
    {110, 130, EA_BRAVE, 3, 600, "Elven Wafer"},
};
// The potion for that slot id, or nullptr if it is a spell (or nothing).
const PocionAuto* pocion_auto(u32 id);
// The slot id of the item at that inventory location; 0 if it is not one of those potions.
u32 pocion_auto_de_item(const Inventario& inv, Slot s);
// The first inventory item that is that potion; 0 if none left.
ObjId buscar_pocion_auto(const Inventario& inv, u32 id);

// Shared turn for automatic actions (auto-buffs and auto-potion): one at a time and with
// ESPACIO_AUTO_MS between them, even if several expire together. Healing goes first (pantalla_juego).
constexpr u64 ESPACIO_AUTO_MS = 200;
struct TurnoAuto {
    u64 siguiente_ms = 0;
    bool libre(u64 ahora) const { return ahora >= siguiente_ms; }
    void usado(u64 cuando) { siguiente_ms = std::max(siguiente_ms, cuando + ESPACIO_AUTO_MS); }
};

struct CasilleroAuto {
    u32 hechizo = 0;  // 0 = empty; from POCION_AUTO onward, a potion
    i32 mp = 0;
    u64 duracion_ms = 0;
    u64 lanzado_ms = 0;     // when its last C_UseSkill went out (0 = never)
    u64 reintentar_ms = 0;  // after a failure, not before this
    bool efecto_visto = false;  // its effect was seen at least once: if not, it ended (even if early)
};

// Spell that gives an active effect, or 0 if it comes from an item.
u32 hechizo_de_efecto(const EfectoActivo& ef);
// What remains (ms) on the effect the spell gives (or the potion of that id); 0 if not active.
u64 resta_efecto_de_hechizo(const EstadoJugador& j, u32 hechizo, u64 ahora);
// Buff that can be kept alone: not an attack one, lasts, and does not require choosing an item.
bool acepta_autobuff(const Hechizo& h);
// The first slot (left to right) to cast now, or -1. Cast when: the effect is not
// active or has less than MARGEN_AUTO_MS left; if its effect was never seen (some buffs have no icon or
// graphic), it was also not cast less than its duration ago. It also has enough MP, a possible failure and the
// previous cast's response have passed, and the character is neither dead nor immobilized.
int elegir_autobuff(const EstadoJugador& j, const CasilleroAuto* c, int n, u64 ahora);

}  // namespace lin
