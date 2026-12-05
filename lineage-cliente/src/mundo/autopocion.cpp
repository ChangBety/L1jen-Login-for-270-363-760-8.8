#include "mundo/autopocion.h"

namespace lin {

namespace {

// Name $N (desc-e.tbl) and inventory icon of each healing potion: HealingPotion.xml and
// L1J-JP server etc_items (see the table in PLAN_JUGABILIDAD.md, section 0); the same in
// L1J-EN. Colors: 0 red, 1 orange, 2 transparent.
// 3.80C (L1JGO-Whale) sends names in Chinese, with no $N, and the same use type as a common
// item: there they are recognized by the icon. The icons belong to those potions, except 80 (also the
// Ivory Tower healing potion, which heals the same) and 1161 (also the black mithril
// solution, a non-stacking quest item): that is why 1161 only counts with more than one unit.
enum Familia : u8 { CONDENSADA, ANTIGUA, NORMAL, FAMILIAS };
struct TipoPocion {
    u32 n;
    Familia familia;
    u8 color;
    u16 gfx;
};
constexpr u16 GFX_COMPARTIDO = 1161;  // old red and black mithril solution
constexpr TipoPocion POCIONES[] = {
    {1251, CONDENSADA, 0, 535}, {1252, CONDENSADA, 1, 532}, {1253, CONDENSADA, 2, 536},
    {2575, ANTIGUA, 0, 1161},   {2576, ANTIGUA, 1, 1162},   {2577, ANTIGUA, 2, 1163},
    {26, NORMAL, 0, 80},        {235, NORMAL, 1, 78},       {238, NORMAL, 2, 81},
};
// Average heal of each color (center of the HealingPotion.xml range) and family delay.
constexpr i32 MEDIA[FAMILIAS][3] = {{35, 60, 90}, {20, 32, 57}, {35, 60, 90}};
constexpr u32 DEMORA_MS[FAMILIAS] = {1000, 500, 1000};

}  // namespace

u32 numero_de_nombre(std::string_view nombre) {
    if (nombre.size() < 2 || nombre[0] != '$') return 0;
    u32 n = 0;
    for (size_t i = 1; i < nombre.size() && nombre[i] >= '0' && nombre[i] <= '9'; ++i) n = n * 10 + static_cast<u32>(nombre[i] - '0');
    return n;
}

PocionElegida elegir_pocion(const Inventario& inv, i32 hp, i32 hp_max) {
    // The first of each family and color present in the inventory.
    ObjId hay[FAMILIAS][3] = {};
    const TablaItems& t = inv.items;
    for (Slot s = 0; s < t.tamano(); ++s) {
        if (!t.col<I_CANTIDAD>()[s]) continue;
        const u32 n = numero_de_nombre(nombre_item(inv, s));
        const u16 gfx = t.col<I_GFX>()[s];
        for (const TipoPocion& p : POCIONES) {
            const bool es = n ? p.n == n : p.gfx == gfx && (gfx != GFX_COMPARTIDO || t.col<I_CANTIDAD>()[s] > 1);
            if (es && !hay[p.familia][p.color]) hay[p.familia][p.color] = t.ids()[s];
        }
    }
    const i32 falta = hp_max - hp;
    for (int f = 0; f < FAMILIAS; ++f) {
        const int deseado = falta >= MEDIA[f][2] ? 2 : falta >= MEDIA[f][1] ? 1 : 0;
        for (int c = deseado; c >= 0; --c)  // the requested one or a lesser one
            if (hay[f][c]) return {hay[f][c], DEMORA_MS[f]};
        for (int c = deseado + 1; c < 3; ++c)  // otherwise, a greater one
            if (hay[f][c]) return {hay[f][c], DEMORA_MS[f]};
    }
    return {};
}

}  // namespace lin
