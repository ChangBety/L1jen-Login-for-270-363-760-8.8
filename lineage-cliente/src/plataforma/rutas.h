// Client configuration: original game folder, server and protocol version.
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "core/tipos.h"

namespace lin {

// A server in the login menu: "servidor=Nombre|host|puerto|protocolo|cuenta|lanzador" in settings.ini
// (the account is the last used on that server; optional).
// lanzador (optional, rest of the line): a command run before connecting, for servers reached
// through a local proxy that opens its own launcher. The client connects to host on the port the command prints
// (see puerto_en_salida); "puerto" then only names the server (emblem cache). On exit, or before running another
// launcher, it runs again with the "stop" argument. It runs through the system shell: a foreign settings.ini can
// execute anything.
struct Servidor {
    std::string nombre, host;
    u16 puerto = 2000;
    std::string protocolo = "jp363";
    std::string usuario;
    std::string lanzador;
};

constexpr int PAGINAS_BARRA_MAX = 9;  // shortcut bar pages
constexpr int MS_MANTENER_MIN = 150, MS_MANTENER_MAX = 1000;

// Flags of the original client's Options pages (option11/12/13, dispatcher 0x40b1de..0x40c660), one bit each.
// Default mask = the original data's initial bytes: getall 0x4ff200, dochat 0x4ff202, dotradechat 0x4ff203,
// dowhisper 0x4ff204, showMargetMsg 0x6da619, shortcutscroll 0x6da618, tooltip 0x6e50b8, accepttrade 0x6da629 are 1.
enum OpcionOrig : unsigned {
    OPC_GETALL, OPC_BUBBLE, OPC_DOCHAT, OPC_DOTRADECHAT, OPC_DOWHISPER, OPC_MARKETMSG, OPC_RANDOMPARTY, OPC_PARTYREJECT,
    OPC_COMBATMUSIC, OPC_SHORTCUTSCROLL, OPC_TOOLTIP, OPC_ACCEPTTRADE, OPC_TELCON, OPC_INFRACON, OPC_FLOATHPMP
};
constexpr int OPCIONES_ORIG_DEFECTO = (1 << OPC_GETALL) | (1 << OPC_DOCHAT) | (1 << OPC_DOTRADECHAT) | (1 << OPC_DOWHISPER) |
                                      (1 << OPC_MARKETMSG) | (1 << OPC_SHORTCUTSCROLL) | (1 << OPC_TOOLTIP) | (1 << OPC_ACCEPTTRADE) |
                                      (1 << OPC_FLOATHPMP);

struct Config {
    int opciones_orig = OPCIONES_ORIG_DEFECTO;  // "opciones_orig=": OpcionOrig bit mask
    int alpha_orig = 0;                         // "alpha_orig=": window transparency step 0..3 (0x7030e0; opaque, 20/31, 13/31, 7/31)
    std::string carpeta_hd;        // "hd=": HD interface pack folder (img_<id>.png, tbt_<id>.png); empty = off
    std::vector<std::string> carpetas_extra;  // "juego_extra=" (repeatable, in order): backup game folders for what juego= lacks
    std::string carpeta_juego;     // where Sprite*.pak, Tile.pak, map/, font/... are
    std::vector<Servidor> servidores;  // at least one (see leer_config)
    size_t servidor = 0;           // the chosen one ("servidor_elegido=Nombre")
    int ventana_ancho = 1920, ventana_alto = 1080;  // "ventana=AxB": in points, the last one (default 1080p)
    std::string vista = "amplia";  // "amplia": the view fills the whole window; "fija": 640x480 scaled, with black bars
    int zoom = 0;                  // in-game scale (real pixels per logical pixel); 0 = automatic
    std::string escalado = "fsr";  // final-present filter: entero | xbr | fsr | crt | anime4k (Shift+F5)
    bool camara_a_saltos = false;  // the camera follows walk frames, like the original (F4)
    bool ui_simple = false;         // text UI (ASCII style) in game; false = original panel (F2)
    bool mostrar_fps = false;      // fps and ms per frame in the top-right corner (Shift+F3)
    bool pantalla_completa = false;  // game: fullscreen (1) or borderless window (0, Alt+Enter)
    bool sombra_personajes = true; // characters standing in a tree's shadow are darkened (Shift+F4)
    // Light and water effects (PLAN_LUZ_AGUA.md), all on by default: night and dark dungeons
    // (with character lights), the blue underwater tint, the wave, and elf
    // and dark-elf vision.
    bool efecto_luz = true, efecto_agua_tinte = true, efecto_agua_ola = true, efecto_infravision = true;
    // Interface language: "zh" or "en". Empty/unknown falls back to the system (see i18n/textos.h).
    std::string idioma;
    // F5–F12 spell shortcuts per character: "Nombre:4,3,0,0,0,0,0,0;Otro:..." (skill ids, 0 = empty).
    std::string atajos;
    // Alt+1..Alt+0 shortcut bar per character: "Nombre:h4,i40308:268435461,0,...;Otro:..."
    // (h = spell, i = item gfx:id, 0 = empty, * after the chosen one); pages separated by "/".
    std::string barra;
    // Auto-buffs per character: "Nombre:1|43,42,0,0,0,0" (on and the spells of the 6 slots).
    std::string autobuffs;
    // Inventory order per character: "Nombre:268522252,268522254,..." (item ids; those
    // not present go to the end). Saved by the Sort button or moving an item to another cell.
    std::string inventario_orden;
    // Auto-buffs and auto-potion overall: off, neither drawn nor doing anything (nor their options).
    bool usar_autobuffs = true, usar_autopocion = true;
    // Auto-potion per character: "Nombre:1,60" (on and HP threshold in %). See autopocion_de.
    std::string autopocion;
    int paginas_barra = 3;  // visible pages (1 to PAGINAS_BARRA_MAX); extra pages are kept
    // Holding 1–0 on a targeted non-attack spell: after this time it casts
    // on oneself (and repeats while held). From MS_MANTENER_MIN to MS_MANTENER_MAX.
    int ms_mantener_tecla = 300;
    // Game windows: position of those moved ("inventario:900,36;estado:...") and
    // background opacity (0–255).
    std::string ventanas;
    int opacidad_ventanas = 170;
    int volumen_musica = 60, volumen_efectos = 80;  // 0–100
    // Own login screen logo with simple UI: a PNG (up to 2048×2048; scaled
    // down to fit). Absolute path or relative to the settings.ini folder; empty = text title.
    std::string logo;
    // Chat with Enter: keys are actions (1–0 use the bar) and Enter opens the chat line
    // (Enter sends, Esc cancels). false: always typing, and the bar goes with Alt+number.
    bool chat_con_enter = true;
    bool barra_personaje = false;  // HP/MP bar above the own character
    bool nombres_items_suelo = true;   // ground items always show their name (original UI hides it unless hovered)
    bool nombres_monstruos = true;     // monsters always show their name (original UI hides it unless hovered)
    bool texto_hd = true;          // text drawn after the scaling filter at output resolution (docs/fork/hd_text.md)
    bool fuente_original = true;   // ASCII text with the game's eng.fnt (like the original)
    bool texto_dano = false;       // received damage / floating "Miss" over the character
    bool globos_comic = false;     // what a character says, in a bubble with frame and tail (not plain text)
    // Attack compensation: when attacking, show the hit (own swing and target flinch) now,
    // without waiting for the server echo, so that combat feels instant under high latency.
    bool compensar_ataque = true;
    std::string lista_sprites;     // "lista_sprites=": plain-text list.spz that adds to / replaces sprite_table.txt; empty = look in the game folder
};

// Per-character values within an option ("Nombre:valor;Otro:valor").
std::string_view valor_de_personaje(std::string_view opcion, std::string_view personaje);
void poner_valor_de_personaje(std::string& opcion, std::string_view personaje, std::string_view valor);
// Removes a character's entries from an option (settings clear them with this).
void quitar_valor_de_personaje(std::string& opcion, std::string_view personaje);
// A character's auto-potion: no entry, off at 60 %. Threshold from 10 to 95, in steps of 5.
constexpr int UMBRAL_POCION_DEFECTO = 60, UMBRAL_POCION_MIN = 10, UMBRAL_POCION_MAX = 95;
struct OpcionPocion {
    bool encendida = false;
    int umbral = UMBRAL_POCION_DEFECTO;  // % of HP
};
OpcionPocion autopocion_de(const Config& c, std::string_view personaje);
void poner_autopocion(Config& c, std::string_view personaje, OpcionPocion o);
// Part `n` (from 0) of a value split by '/' (bar pages); empty if none.
std::string_view parte_de_valor(std::string_view valor, int n);
// Characters that have saved data (shortcuts, bar or auto-buffs), without repeats, in appearance order.
std::vector<std::string> personajes_con_datos(const Config& c);

// User configuration file path (settings.ini).
// macOS: ~/Library/Application Support/LineageCliente/settings.ini (via SDL_GetPrefPath).
// CROSS-PLATFORM: SDL_GetPrefPath already returns %APPDATA% on Windows and ~/.local/share on Linux.
std::string ruta_configuracion();

// Loads and saves settings.ini (the user's, or the given path's).
Config cargar_config();
Config cargar_config_de(const std::string& ruta);
bool guardar_config(const Config& c);
bool guardar_config_en(const std::string& ruta, const Config& c);
// The settings.ini text, without files (for tests). leer_config migrates the previous format
// (host=, puerto=, protocolo=, usuario=: one "Servidor") and, with none, adds the local one.
Config leer_config(std::string_view texto);
std::string escribir_config(const Config& c);
inline Servidor& servidor_elegido(Config& c) { return c.servidores[c.servidor]; }
inline const Servidor& servidor_elegido(const Config& c) { return c.servidores[c.servidor]; }

// Checks that the folder has the game's minimum files.
bool carpeta_juego_valida(const std::string& carpeta);

}  // namespace lin
