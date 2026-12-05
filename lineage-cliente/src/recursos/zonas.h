// Map zone names (zone3-e.tbl / zone3.tbl from Text.pak): each useful line is
//   "Name" class map x1 y1 x2 y2 ;comment
// with the rectangle at 0 if it applies to the whole map. The class (0..5) indexes the colors in
// rows 2..7 of the table (blue = field, green..purple by zone level).
#pragma once
#include <string_view>
#include <vector>
#include "recursos/textos.h"

namespace lin {

struct ZonaNombre {
    std::string_view nombre;
    u8 clase = 0;
    u16 mapa = 0;
    i32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
};

class TablaZonas {
public:
    bool cargar(const Recursos& r);
    // Zone containing (x, y): the rectangle that includes it, otherwise the whole-map one.
    // nullptr if the map is not listed.
    const ZonaNombre* buscar(u16 mapa, i32 x, i32 y) const;
    // Color (0xRRGGBB) of a zone class.
    u32 color(u8 clase) const { return clase < 6 ? colores_[clase] : 0xFFFFFF; }

private:
    TablaTexto tabla_;
    std::vector<ZonaNombre> zonas_;
    u32 colores_[6] = {0x2D5FD1, 0x0AAD5A, 0xAE9D0E, 0xD58217, 0xDE3C3C, 0x850EBD};
};

}  // namespace lin
