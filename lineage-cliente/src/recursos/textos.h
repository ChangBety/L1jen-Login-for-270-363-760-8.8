// Text .tbl tables from Text.pak (DES-decrypted): first line = count, then one
// entry per line. desc-e.tbl resolves the "$N" names sent by the server.
#pragma once
#include <string_view>
#include <vector>
#include "recursos/pak.h"

namespace lin {

class TablaTexto {
public:
    bool cargar(const Recursos& r, std::string_view nombre);
    size_t cantidad() const { return lineas_.size(); }
    std::string_view linea(size_t i) const { return i < lineas_.size() ? lineas_[i] : std::string_view{}; }
    // "$1422" -> entry 1422; any other text is returned unchanged.
    std::string_view resolver(std::string_view texto) const;

private:
    std::vector<u8> datos_;
    std::vector<std::string_view> lineas_;
};

}  // namespace lin
