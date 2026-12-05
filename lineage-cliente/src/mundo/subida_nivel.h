#pragma once
#include "core/tipos.h"

namespace lin {

// The original client plays a local effect when the level reported by the server rises (L1J sends no
// packet for that). Sprite 2127 is the "level up" light source (sound 517 comes with its frames).
constexpr i32 GFX_SUBIDA_NIVEL = 2127;

// True when `ahora` is a level-up worth showing. `previo` == 0 means the level was not known yet
// (login, first state packet, clean world), and that never counts.
constexpr bool subida_de_nivel(i32 previo, i32 ahora) { return previo > 0 && ahora > previo; }

}  // namespace lin
