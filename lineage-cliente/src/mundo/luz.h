// Light and night (PLAN_LUZ_AGUA.md, F1): original client rules, no GPU. Pure functions;
// the drawing (light map, infravision filters) relies on them in later stages.
#pragma once
#include "core/tipos.h"

namespace lin {

// Brightness of a world cell, 0..31, for the ambient level and the light mask (0..255).
// It is the original's LUT table (0x6e3638), approximated by this formula (max error 1).
int brillo_lut(int nivel, int mascara);

// Fixed tint of some maps (the original multiplies it over the whole world). False if the map has none.
bool tinte_mapa(MapId m, u8& r, u8& g, u8& b);

// Vertical wave offset underwater, in pixels (-6 to 6) for column x and phase
// (0..99, advances every 50 ms). The shader does the same; this version is the test reference.
int desplazamiento_ola(int x, int fase);

// Horizontal world sway while drunk (S_Liquor 1), in pixels (-3 to 3) for the row and
// phase (0..99). Same as the shader (fs_mundo, gpu.cpp).
int desplazamiento_borracho(int fila, int fase);

// Special vision of the player's class (S_CharPack class field: 2 elf, 4 dark elf).
enum class Vision : u8 { NINGUNA, ELFO, ELFO_OSCURO };

// Closed maps (dungeons, houses): the original keeps them dark at any hour. List from
// plan appendix A (0x6ddae8) plus every map >= 0x4000 (houses).
bool mapa_oscuro(MapId m);

// Ambient light level, 0..15 (15 = day with no darkness). `minuto` is the playtime in minutes
// of the day (0..1439) and `dia_anio` (0..365, see dia_del_anio) sets sunrise and sunset. `lluvia` is the
// rain or snow weather. Maps with a fixed level (see luz.cpp) ignore the time.
int nivel_ambiente(MapId m, int minuto, int dia_anio, bool lluvia);

// Which half of the day the game clock is in and how far into it (original status page indicator, 0x4b2e30): day
// runs from sunrise to sunset (the nivel_ambiente thresholds), night is the rest. `elapsed` and `length` are in minutes.
struct DayPhase {
    bool night;
    int elapsed, length;
};
DayPhase day_phase(int minute, int day_of_year);

// Day of the year (0 = Jan 1) of an S_GameTime playtime. The original treats it as a date
// (seconds since 1970, sub_4bad30): seasons follow the game clock, not the machine clock.
int dia_del_anio(i64 segundos);

// Mask radius of an object from its light: the player never goes below 5 (S_OwnCharPack sends 0)
// and the cap is 14, the last source.lmp mask with data.
int radio_de_luz(bool es_jugador, int luz);

// Light radius of a fixed map effect (.s32 layer 8) by its gfx; 0 = it does not illuminate. Table from the segment loader
// of the original (0x460580, with lists 0x6de0ac and 0x6de0c4); the "dot range" 3442-3446 give 5, 7, 9, 11 and 13.
int luz_efecto_mapa(GfxId gfx);

// LIGHT spell: adds 5 to the level, capped at 15.
int nivel_con_luz_hechizo(int nivel);

// Infravision: elves and dark elves see in the dark with their own filter instead of the
// normal light. Does not apply underwater (submarine), with blindness, at day level, or if the option
// is off.
// `infracon` is the "/infracon" toggle (0x6f1e4b, on by default): with it on classes 2 and 4 get their own filter; with it off only
// S_Ability 4 = 1 (`habilidad4`) grants one (class 4 keeps its own filter, others use the elf one). RE_ROUND4 section 2.
Vision modo_vision(u8 clase, bool opcion_activa, int nivel, bool submarino, bool ceguera, bool infracon = true, u8 habilidad4 = 0);

}  // namespace lin
