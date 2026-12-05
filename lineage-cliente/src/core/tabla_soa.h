// Columnar table (struct of arrays) indexed by server ObjId.
//
// Each column is a contiguous std::vector. Deletion swaps the row with the last one
// (swap-remove) so the table stays compact and systems iterate 0..n-1 with no
// gaps. The ObjId -> Slot map stays consistent on every deletion.
//
//   TablaSoa<u16, u16, u8> t;           // columnas x, y, heading
//   Slot s = t.insertar(id);
//   t.col<0>()[s] = 32691;
#pragma once
#include <cassert>
#include <span>
#include <tuple>
#include <vector>
#include "core/mapa_hash.h"

namespace lin {

template <typename... Cols>
class TablaSoa {
public:
    size_t tamano() const { return ids_.size(); }
    const std::vector<ObjId>& ids() const { return ids_; }

    template <size_t I>
    auto& col() { return std::get<I>(cols_); }
    template <size_t I>
    const auto& col() const { return std::get<I>(cols_); }

    Slot buscar(ObjId id) const {
        const u32* s = indice_.buscar(id);
        return s ? *s : SIN_SLOT;
    }

    // Inserts a row with default values; if the id already exists, returns its slot.
    Slot insertar(ObjId id) {
        Slot s = buscar(id);
        if (s != SIN_SLOT) return s;
        s = static_cast<Slot>(ids_.size());
        ids_.push_back(id);
        std::apply([](auto&... c) { (c.emplace_back(), ...); }, cols_);
        indice_.poner(id, s);
        return s;
    }

    bool quitar(ObjId id) {
        Slot s = buscar(id);
        if (s == SIN_SLOT) return false;
        Slot ultimo = static_cast<Slot>(ids_.size() - 1);
        if (s != ultimo) {
            ids_[s] = ids_[ultimo];
            std::apply([&](auto&... c) { ((c[s] = std::move(c[ultimo])), ...); }, cols_);
            indice_.poner(ids_[s], s);
        }
        ids_.pop_back();
        std::apply([](auto&... c) { (c.pop_back(), ...); }, cols_);
        indice_.quitar(id);
        return true;
    }

    // Reorders rows: row i becomes the one that was in slot orden[i] (a permutation of
    // 0..n-1). Allocates memory: only for user actions, not per frame.
    void reordenar(std::span<const Slot> orden) {
        assert(orden.size() == ids_.size());
        permutar(ids_, orden);
        std::apply([&](auto&... c) { (permutar(c, orden), ...); }, cols_);
        for (Slot s = 0; s < ids_.size(); ++s) indice_.poner(ids_[s], s);
    }

    void limpiar() {
        ids_.clear();
        std::apply([](auto&... c) { (c.clear(), ...); }, cols_);
        indice_.limpiar();
    }

private:
    template <typename V>
    static void permutar(V& c, std::span<const Slot> orden) {
        V nueva;
        nueva.reserve(c.size());
        for (Slot s : orden) nueva.push_back(std::move(c[s]));
        c.swap(nueva);
    }

    std::vector<ObjId> ids_;
    std::tuple<std::vector<Cols>...> cols_;
    MapaHash indice_;
};

}  // namespace lin
