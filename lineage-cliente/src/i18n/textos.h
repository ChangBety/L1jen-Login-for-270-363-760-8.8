// Client interface languages: Spanish, English, Portuguese, German, French and Chinese. The texts are
// in src/i18n/catalogo.def; requested by key with tr(). Server texts (CP949) are not
// translated: they come from the server as-is.
#pragma once
#include <string_view>
#include "core/tipos.h"

namespace lin
{

    enum class Idioma : u8
    {
        ES,
        EN,
        PT,
        DE,
        FR,
        ZH,
        CANTIDAD
    };

    // "es", "en", "pt", "de", "fr", "zh" -> the language. false if not one of them.
    bool idioma_de_codigo(std::string_view codigo, Idioma &salida);
    const char *codigo_de_idioma(Idioma i);
    // First available system language (SDL_GetPreferredLocales); English if none.
    Idioma idioma_del_sistema();

    void fijar_idioma(Idioma i);
    Idioma idioma_actual();

    // Catalog key (catalogo.def): UI_F2_ORIGINAL, LOGIN_CUENTA, ...
    enum class Tx : u16
    {
#define X(clave, ...) clave,
#include "i18n/catalogo.def"
#undef X
        CANTIDAD
    };

    // Text in the active language (UTF-8, valid until the next fijar_idioma).
    const char *tr(Tx clave);
    // Text in a specific language (for tests).
    const char *tr_en(Tx clave, Idioma i);
    // Whether the catalog carries that text in that language (tr_en falls back to English when missing).
    bool hay_traduccion(Tx clave, Idioma i);

} // namespace lin
