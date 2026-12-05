// Sound definitions from the original client (Text.pak, CP949 text with ';' comments):
//  - music.def: music per zone. First "System Setting Begin ... SystemMenu Exit" with fixed
//    themes ("Login=0;", "Death=120;"...) and then zones:
//      LOC  <map> [x1 y1 x2 y2] \ <map> ...   (several rectangles; no coordinates = whole map)
//      MUSIC <n>                                  (sound/music<n>.mp3)
//      INTERVAL [seconds]                         (pause between repeats; empty = no pause)
//    The first zone containing the position wins, in file order (towns come before
//    the map surrounding them).
//  - envsound.def: ambient sounds. Groups "[NAME:seconds] id id ... [/NAME]" (one random
//    group sound every so many seconds) and zones:
//      <LOC>...</LOC> (same as in music.def), and per <TIME>DAY|NIGHT</TIME> (or no TIME,
//      always) a looping <MAIN_SOUND>id</MAIN_SOUND> and <ONE_SOUND>GROUP GROUP</ONE_SOUND>.
// Sounds are sound/<id>.wav.
#pragma once
#include <string_view>
#include <vector>
#include "core/tipos.h"

namespace lin {

struct RectZona {
    u16 mapa;
    bool todo_el_mapa;
    i32 x1, y1, x2, y2;
};

struct ZonaMusica {
    u32 primer_rect, n_rects;  // in DefSonidos::rects
    i16 musica = -1;
    u16 intervalo_s = 0;
};

struct GrupoSonido {
    std::string_view nombre;  // points to the loaded text
    u16 intervalo_s = 0;
    u32 primero, cantidad;    // in DefSonidos::ids_grupos
};

struct AmbienteZona {
    u32 primer_rect, n_rects;
    u8 momento;  // 0 always, 1 daytime, 2 nighttime
    i32 principal = -1;           // looping sound; -1 none
    u32 primer_grupo, n_grupos;   // in DefSonidos::grupos_ambiente (group indices)
};

struct DefSonidos {
    std::vector<RectZona> rects;
    std::vector<ZonaMusica> musica;
    std::vector<GrupoSonido> grupos;
    std::vector<u16> ids_grupos;
    std::vector<u32> grupos_ambiente;
    std::vector<AmbienteZona> ambiente;
    i16 musica_login = 0, musica_muerte = -1;
    i16 musica_caza = -1, musica_pk = -1;  // "Hunting" and "PlayrtKilling" (sic): the combat music tracks

    // `music_def` and `envsound_def` must outlive the table use (names point into them).
    void cargar(std::string_view music_def, std::string_view envsound_def);
    // Music zone at that position; nullptr if none.
    const ZonaMusica* musica_en(u16 mapa, i32 x, i32 y) const;
    // Ambient at that position and time of day; nullptr if none.
    const AmbienteZona* ambiente_en(u16 mapa, i32 x, i32 y, bool noche) const;

private:
    bool contiene(u32 primer, u32 n, u16 mapa, i32 x, i32 y) const;
};

}  // namespace lin
