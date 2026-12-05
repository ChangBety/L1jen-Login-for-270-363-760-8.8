// Korean text CP949 (EUC-KR). The server sends names and messages in CP949 (ClientLanguage=1).
// For drawing, Unicode is not required: the KS X 1001 code directly gives the glyph index in
// kor.fnt. Conversion to Unicode (for IME input and records) is still pending.
#pragma once
#include "core/tipos.h"

namespace lin {

// Glyph index in kor.fnt for the CP949 pair (b1, b2), or -1 if the font does not have it
// (hanja, symbols and the extended CP949 syllables outside KS X 1001).
int indice_glifo_coreano(u8 b1, u8 b2);

}  // namespace lin
