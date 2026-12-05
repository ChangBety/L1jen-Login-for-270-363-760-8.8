// Mouse-held sustained attack (like the original): holding the button over a monster attacks it nonstop, and
// releasing the button over the bottom panel leaves the attack hooked (a.ataque_sostenido).
#pragma once
#include "core/tipos.h"

namespace lin {

// Is the point (x, y), in window coordinates, outside a window of width × height?
inline bool punto_fuera_de_ventana(float x, float y, int ancho, int alto) {
    return x < 0 || y < 0 || x >= static_cast<float>(ancho) || y >= static_cast<float>(alto);
}

// On left button release: is the attack hooked? Yes, if held over an attackable target (not an NPC
// you talk to or an object) and released over the bottom panel.
inline bool sostener_ataque_al_soltar(bool objetivo_fijo, bool atacable, bool released_on_panel) {
    return objetivo_fijo && atacable && released_on_panel;
}

// Overweight: the original client does not check weight (the weight byte at 0x8f07f3 is only read by the HUD
// indicator, 0x4b2660/0x4b3d20/0x4b424b), so it still sends C_Attack / the spell packet. The server rejects with
// weight240 >= 197 (message 110 / 316) and sends no echo, and the client only animates with the echo.
// That is why our local prediction must skip it with the same threshold.
inline constexpr int PESO_SOBRECARGA = 197;  // on the 0..240 scale
inline bool sobrecargado(int peso240) { return peso240 >= PESO_SOBRECARGA; }

}  // namespace lin
