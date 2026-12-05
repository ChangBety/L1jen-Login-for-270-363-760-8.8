// Allocation counter for the current thread (operator new instrumented in asignaciones.cpp).
// Used to verify "zero allocations in steady state" (PLAN_CLIENTE.md, principle 5): the main
// loop measures how many each frame makes. It only counts if asignaciones.cpp is linked (the
// executable and tests); otherwise it stays 0.
#pragma once
#include "core/tipos.h"

namespace lin {

u64 asignaciones_hilo();

}  // namespace lin
