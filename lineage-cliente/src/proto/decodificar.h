// Decoder: packet body (decrypted) -> Event. Function pointer table indexed
// by internal id; no allocations (texts are copied to the frame arena).
#pragma once
#include "proto/eventos.h"

namespace lin {

// Append the packet's events to `salida` (0 or 1; S_InvList, one per item plus one that empties the
// inventory). Returns false if the packet was truncated.
bool decodificar(Bytes cuerpo, const TablaOpcodes& tabla, Arena& arena, std::vector<Evento>& salida);

}  // namespace lin
