// Auto-potion (PLAN_JUGABILIDAD.md, item 5): which healing potion to drink. No app state,
// for the tests; the timing and interface live in app/autopocion_ui.cpp.
#pragma once
#include <string_view>
#include "mundo/inventario.h"

namespace lin {

struct PocionElegida {
    ObjId id = 0;        // 0 = none
    u32 demora_ms = 0;   // potion delay_time: another one cannot be drunk before it
};

// The $N the server-sent name starts with ("$1251 (12)" -> 1251); 0 if it does not start that way.
u32 numero_de_nombre(std::string_view nombre);
// The healing potion to drink for that HP: the family (condensed, old, normal, in that order)
// and within it the color by what is missing (transparent if at least its average heal is missing,
// orange if at least its own heal is missing, otherwise red). Without that color, the closest one in the family
// (first a smaller one, to avoid waste); with none, the next family. They are recognized by
// the name's $N, or, if the name has none (3.80C), by the icon.
PocionElegida elegir_pocion(const Inventario& inv, i32 hp, i32 hp_max);

}  // namespace lin
