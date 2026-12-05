// Game state in columnar tables and the systems that transform it.
//
// Network events are applied in a batch (aplicar_eventos) at frame start. The interpolated
// position and animation frame are pure functions of state and time: there is no per-object
// animation state to update each frame.
#pragma once
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "core/tabla_soa.h"
#include "mundo/cargador_segmentos.h"
#include "mundo/inventario.h"
#include "proto/eventos.h"
#include "recursos/hechizos.h"
#include "recursos/mapa.h"
#include "recursos/pak.h"
#include "recursos/tabla_sprites.h"

namespace lin {

// Object busy queue (exe 0x4cb080 / 0x4cb8a0 IsBusy): S_MoveCharPacket, S_DoActionGFX and S_AttackPacket that
// arrive while the object is still doing an action or a step wait here and run when it finishes.
constexpr u32 MAX_COLA = 8;
struct ColaObjeto {
    u8 n = 0;
    Evento e[MAX_COLA];
};

// Object table columns (characters, NPCs, monsters, doors...).
enum ColObjeto : size_t {
    O_X, O_Y,            // current cell (destination if moving)
    O_XANT, O_YANT,      // position (in cells, fractional) from which the last step started
    O_TMOV,              // start of the last step (ms)
    O_DURMOV,            // step duration (ms): the walking animation of its sprite
    O_DIR, O_GFX, O_ESTADO,  // state = current weapon (added to the base action) or ESTADO_MUERTO
    O_ACCION, O_TACCION, // point action (attack, damage...) and its start (may be future); 0xFF = none
    O_LUZ, O_HP, O_FLAGS,  // HP in % (S_CharPack, S_HpMeter; 0xFF = unknown)
    O_VEL,               // S_CharPack speed: 0 normal, 1 fast (haste), 2 slow
    O_CANTIDAD,          // ground items: count (to pick them all up)
    O_CLAN,              // clan id (0 no clan): for its emblem
    O_LEGAL,             // alignment (name color)
    O_SONIDO,            // last animation frame drawn (index + 1; 0 = none): its sound plays once
    O_NOMBRE, O_TITULO,
    O_NIVEL,             // from S_CharPack (monsters; 0 on characters): name color
    O_MASCOTA,           // 1 if it is a player's pet or summon (carries the owner's name)
    O_ROSA,              // pink name (S_PinkName: attacked another player) until this moment (ms)
    O_ZANCADA,           // step parity: sprites with list.spz attribute 111 (stride) alternate walk actions 0 and 4
    O_DANO_RAPIDO,       // 1: this damage action came from an attack packet's hit, played at half length (exe [+0x11d])
    O_BRAVE,             // brave state (exe [+0x25]): S_CharPack state >> 4 & 7, or the S_SkillBrave type
    O_TERCERA,           // third accelerant (exe [+0x127]): S_CharPack speed 8 or S_Liquor 8
    O_RAFAGA,            // quick attacks remaining (exe [+0x120]): Triple Arrow 4, Foe Slayer 3; -1 on each attack
    O_COLA,              // actions, attacks and steps waiting for the current one to finish (exe busy queue)
    O_RITMO,             // factor of the current point action, fixed at start (num << 16 | den; 0 = unset): see fijar_ritmo
    O_MUERTE,            // ms of death (0 alive): the corpse sprite disappears after CADAVER_MS
};
using TablaObjetos = TablaSoa<u16, u16, double, double, u64, u16, u8, u16, u8, u8, u64, u8, u8, u8, u8, u32, u32, i16, u32,
                              TextoRef, TextoRef, u8, u8, u64, u8, u8, u8, u8, u8, ColaObjeto, u32, u64>;

// Timed effect on the own character (plan "Buffs" module): haste, brave, shields...
// EA_* class and type per the packet that reported it (see ICONO_EFECTO and VELOCIDAD in eventos.h).
// EA_FUERZA / EA_DESTREZA: S_Strup / S_Dexup (type 5 Enchant Mighty/Dexterity, 2 Dress, other: potion).
// EA_HECHIZO: registered by the client (type = spell id), for buffs on the weapon or
// armor, for which the server sends no icon.
// EA_TERCERA: third accelerant (S_Liquor 8); EA_EVA: Bless of Eva (breathe underwater).
enum ClaseEfecto : u8 { EA_HASTE, EA_BRAVE, EA_ESCUDO, EA_AURA, EA_ICONO, EA_FUERZA, EA_DESTREZA, EA_HECHIZO, EA_TERCERA, EA_EVA };
struct EfectoActivo {
    u8 clase, tipo;
    u64 fin;  // ms
};
constexpr u32 MAX_EFECTOS_ACTIVOS = 24;
// Effect-end chat message (buff table +0x10) waiting its turn: printed at `due` ms unless the server sends the same text.
struct FinEfectoPendiente {
    u16 msg;
    u64 due;
};
constexpr u32 MAX_FIN_PENDIENTES = 6;

// Own character state (plan "Player" module). Updated by S_OwnCharStatus and the
// partial packets (HP, MP, EXP, alignment, SP/MR, defense, attributes, weight, food).
struct EstadoJugador {
    ObjId id = 0;
    i32 rango_clan = 0xb;  // own character pack's clan rank (4 = prince, 0xb = none)
    i32 nivel = 0, exp = 0, fue = 0, int_ = 0, sab = 0, des = 0, con = 0, car = 0;
    i32 hp = 0, hp_max = 0, mp = 0, mp_max = 0, ca = 0, legal = 0;
    i32 comida = 0;  // 0–225 (225 = full)
    i32 peso = 0;    // 0–240 (240 = 100% of max load)
    i32 sp = 0, mr = 0;  // added by gear and magic (S_SpMr)
    bool muerto = false;  // received its death action; returns with C_Restart (reiniciar_jugador)
    i32 fuego = 0, agua = 0, viento = 0, tierra = 0;
    u8 hechizos[FILAS_HECHIZOS] = {};  // S_AddSkill: row = level, bit c = spell row*8+c+1
    u8 haste = 0;  // 0 normal, 1 fast, 2 slow (S_SkillHaste)
    u8 brave = 0;  // 0 none, 1 potion, 3 waffle, 4 fast walk, 6 bloodlust (S_SkillBrave)
    bool tercera = false;  // third accelerant (S_Liquor 8): all × 0.87, like the waffle
    bool borracho = false; // S_Liquor 1: the screen sways
    bool luz_hechizo = false;  // own S_Light 20 (LIGHT spell): radius 14 and 5 more ambient light levels
    u8 habilidad[6] = {};  // S_Ability values by index (3 = condition to see invisibles, 1..3)
    int clase = -1;        // character class byte (0 prince .. 6 illusionist), -1 unknown; set by the app
    u8 anillos = 0;        // S_Ability: bit 1 teleport control, bit 5 summon control
    u8 inmovil = 0;   // S_Paralysis: the one that started (PARALISIS_*), 0 = can move and act
    u8 ceguera = 0;   // S_CurseBlind: 0 sees, 1 blind, 2 blind with Floating Eye
    EfectoActivo efectos[MAX_EFECTOS_ACTIVOS];
    u32 n_efectos = 0;
    FinEfectoPendiente fin_pendientes[MAX_FIN_PENDIENTES] = {};
    u32 n_fin_pendientes = 0;

    bool sabe(u32 hechizo) const {
        return hechizo >= 1 && hechizo <= FILAS_HECHIZOS * 8u && ((hechizos[(hechizo - 1) / 8] >> ((hechizo - 1) % 8)) & 1);
    }
};

// S_Paralysis: subtypes that start each state (the next number ends it). 7 (end of the
// wait after a teleport) changes nothing here.
enum Paralisis : u8 {
    PARALISIS = 2, PARALISIS_2 = 4, SUENO = 10, CONGELADO = 12, ATURDIDO = 22, ATADO = 24,
};
// S_CharPack flags (and S_Poison): poison (green), invisible, frozen (gray).
// S_CharPack / S_OwnCharPack flags. Ghost: spectator mode (watch the Ultimate Battle or after
// losing there); exited with C_ExitGhost.
constexpr u8 FLAG_VENENO = 1, FLAG_INVISIBLE = 2, FLAG_CONGELADO = 8, FLAG_FANTASMA = 128;
// Door gfx type (attribute 102): its actions are open (28) and close (29).
// Castle structures (type 11): gates (28, 29 and damage 32–36, destroyed 37) and guard
// towers (cracks 32–34, destroyed 35). The siege crown (gfx 1482) has only action 3.
constexpr u8 TIPO_PUERTA = 8, TIPO_ESTRUCTURA = 11, ACC_ABRIR = 28, ACC_CERRAR = 29;
constexpr GfxId GFX_CORONA = 1482;
// Actions that leave a door or structure still on its last frame (open, damaged...).
inline bool accion_fija(u8 tipo, u8 accion) {
    return (tipo == TIPO_PUERTA || tipo == TIPO_ESTRUCTURA) && (accion == ACC_ABRIR || accion == ACC_CERRAR || (accion >= 32 && accion <= 37));
}

// A spell graphic in the world: over an object (follows it), on a cell, or a projectile that
// flies from (x0, y0) to (x1, y1) over vuelo_ms. The gfx's action 0 is drawn once (the
// projectile, loops while flying). Fixed-size ring: the oldest is overwritten.
struct EfectoVisual {
    GfxId gfx = 0;
    u8 dir = 0;
    ObjId objeto = 0;
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    u64 inicio = 0;
    u32 vuelo_ms = 0;
    u32 sonido = 0;  // last frame drawn (like O_SONIDO)
    u8 flash = 0;    // keeps light at max while alive from its frame N (1 = 3rd frame, S_UseAttackSkill type 2 sprites;
                     // 2 = 2nd frame, spawns with the flag): see luz_flash_ef and RE_ROUND4 section 4
};
// gfx whose spawns carry the flash flag in the original (Valakas meteor 762, "give fire" 214, fireworks / flares
// 2029-2055, Cube* effects 6712 / 6718 / 6724).
constexpr bool gfx_con_flash(GfxId g) { return g == 762 || g == 214 || (g >= 2029 && g <= 2055) || g == 6712 || g == 6718 || g == 6724; }
constexpr u32 MAX_EFECTOS_VISUALES = 128;
// Projectile speed (spells and arrows). Not in the data: estimated from the
// original in video (one cell every ~40 ms).
constexpr u32 MS_VUELO_CELDA = 40;

// Experience percentage within the current level (L1J ExpTable.java table).
float porcentaje_exp(i32 nivel, i32 exp);
// Integer experience ratio like the original HUD (0x4b0c80): (exp - base) * scale / (next - base), 0 below base.
i64 exp_escalada(i32 nivel, i32 exp, i64 escala);

// Normal character step (L1J spr_actions: 640 ms per cell); also for objects
// whose sprite is not in the sprite table.
constexpr u16 DURACION_PASO_MS = 640;
// Own step: the L1J anti-overspeed (AcceleratorChecker, CheckStrictness=102) multiplies the
// C_MoveChar interval by 0.97 and requires it not to drop below the sprite walk duration; with
// 10 consecutive steps below it disconnects ("Overspeed detected"). The original client walks ~5%
// slower than the theoretical value, and that is what we do here (640 ms -> 672).
constexpr u16 DURACION_PASO_PROPIO_MS = DURACION_PASO_MS * 105 / 100;
static_assert(DURACION_PASO_PROPIO_MS * 97 / 100 >= DURACION_PASO_MS, "the server would treat it as an accelerant");

// Attack range (cells) by weapon: the S_CharPack / S_CharVisualUpdate visual state,
// which is the L1J weapon type. Bow (20) and gauntlet (62) shoot anything "on
// screen" for the server (L1Attack.calcHit -> Point.isInScreen: 18 cells; it also requires line of
// sight, which the client does not check: with an obstacle the server counts it as a miss); the spear
// (24) reaches 2 cells (weapons range); the rest are melee.
constexpr u8 ARMA_ARCO = 20, ARMA_GUANTELETE = 62, ARMA_LANZA = 24;
constexpr int ALCANCE_DISTANCIA = 18;
constexpr int alcance_ataque(u8 arma) {
    return arma == ARMA_ARCO || arma == ARMA_GUANTELETE ? ALCANCE_DISTANCIA : arma == ARMA_LANZA ? 2 : 1;
}

// What the anti-overspeed measures, and the factor it applies by the own character's haste,
// slowness and brave (AcceleratorChecker.getRightInterval: × 0.75 haste, ÷ 0.75 slow, × 0.75
// brave potion, × 0.87 waffle; × 0.75 walking with Holy Walk and similar; × 0.65 attacking
// with Bloodlust).
enum class Intervalo : u8 { CAMINAR, ATACAR, HECHIZO };
double factor_intervalo(const EstadoJugador& j, Intervalo t);
// Duration of an own interval of `base` ms (the sprite animation length): with the
// factor above and the 5% margin. When walking, it also reaches to chain steps
// (MS_ENCADENAR_PASO in pantalla_juego.cpp) without going below the minimum.
u32 intervalo_propio(const EstadoJugador& j, Intervalo t, u32 base, u32 ms_encadenar = 0);

struct Mundo {
    TablaObjetos objetos;
    Inventario inventario;
    const TablaSprites* sprites = nullptr;  // for step durations (each sprite's walk)
    EstadoJugador jugador;
    MapId mapa = 0;
    bool submarino = false;  // S_MapID: the map is underwater (blue effect and wave)
    i32 hora = 0;
    u32 hora_n = 0;  // S_GameTime packets applied (the original re-arms the orb transition on every one)
    u8 nieve = 0, lluvia = 0;  // 0-3 intensity of each weather (S_Weather): they are independent
    bool en_juego = false;
    EfectoVisual efectos[MAX_EFECTOS_VISUALES];
    u32 siguiente_efecto = 0;

    // Loaded map segments (key: mapa << 32 | sx << 16 | sy). The index also marks those
    // that do not exist and those being loaded on the thread (loader, created on first use).
    std::vector<SegmentoMapa> segmentos;
    MapaHash indice_segmentos;
    std::unique_ptr<CargadorSegmentos> cargador;
    std::vector<CargadorSegmentos::Hecho> segmentos_hechos;  // reused by actualizar_segmentos
    // Closed door cells (S_Door; key x << 16 | y): not passable even if the map says so.
    MapaHash puertas_cerradas{64};

    // Object texts (names, titles): a growing arena that is compacted (compactar_textos).
    std::vector<char> textos;

    void limpiar();
};

TextoRef guardar_texto(Mundo& m, std::string_view t);
inline std::string_view texto(const Mundo& m, TextoRef r) { return {m.textos.data() + r.ofs, r.len}; }

// Dead object state: the one the server sends (ActionCodes.ACTION_Die) in S_CharPack and
// the one left after its death S_DoActionGFX. The last death frame (the corpse) is drawn
// until the server removes it.
constexpr u8 ESTADO_MUERTO = ACC_MORIR;

void aplicar_eventos(Mundo& m, std::span<const Evento> eventos, u64 ahora_ms);
void agregar_efecto(Mundo& m, const EfectoVisual& e);
// A monster's name color by its level relative to the player, like the original: white if
// much lower (gives almost no experience), green if close, yellow if somewhat higher and
// red if much higher. The thresholds are not in the data: they are approximate (DIF_*).
enum class NivelRelativo : u8 { FACIL, PAREJO, DIFICIL, PELIGROSO };
constexpr int DIF_FACIL = -10, DIF_DIFICIL = 5, DIF_PELIGROSO = 10;  // monster level − player level
constexpr NivelRelativo nivel_relativo(int monstruo, int jugador) {
    const int d = monstruo - jugador;
    return d <= DIF_FACIL ? NivelRelativo::FACIL
           : d >= DIF_PELIGROSO ? NivelRelativo::PELIGROSO
           : d >= DIF_DIFICIL   ? NivelRelativo::DIFICIL
                                : NivelRelativo::PAREJO;
}
static_assert(nivel_relativo(5, 30) == NivelRelativo::FACIL && nivel_relativo(28, 30) == NivelRelativo::PAREJO &&
              nivel_relativo(36, 30) == NivelRelativo::DIFICIL && nivel_relativo(45, 30) == NivelRelativo::PELIGROSO);

// Original client level range for a monster's name (S3EP1U 0x467856..0x4679e2, US config): outline color 0xAABBGGRR,
// or 0 if none. d = monster level - player level.
constexpr u32 color_nivel_original(int monstruo, int jugador) {
    const int d = monstruo - jugador;
    return d >= 10 ? 0xFF0000FFu : d >= 3 ? 0xFF008383u : d >= -1 ? 0xFFFF0000u : d >= -4 - (jugador >> 1) ? 0xFF00BD00u : 0u;
}
static_assert(color_nivel_original(40, 30) == 0xFF0000FFu && color_nivel_original(33, 30) == 0xFF008383u &&
              color_nivel_original(29, 30) == 0xFFFF0000u && color_nivel_original(12, 30) == 0xFF00BD00u &&
              color_nivel_original(5, 30) == 0u);

// Sets (or removes, with 0 seconds) an active effect on the own character.
void poner_efecto_activo(EstadoJugador& j, u8 clase, u8 tipo, i32 segundos, u64 ahora);

// S_PacketBox buff icons (subtypes 21, 35, 36, 56, 59, 74, 75) recovered from S3EP1U.bin: each is an EA_ICONO
// effect of type EFECTO_RANURA + slot, slot = row of the original's buff table at 0x6e1020 (field 0 = classic icon).
// `extra` = the subtype's extra bytes (see IE_CONTEXTO in eventos.h), `gfx_propio` = the own sprite (polymorph
// icon), `clase` = the character class byte (0 prince .. 6 illusionist).
constexpr u8 EFECTO_RANURA = 100;
// Starts (seconds > 0) or clears (<= 0) a buff slot of the original table as an EA_ICONO effect.
void poner_ranura(EstadoJugador& j, int ranura, i32 segundos, u64 ahora);
void icono_de_caja(EstadoJugador& j, int subtipo, int segundos, const i32 (&extra)[4], int gfx_propio, int clase, u64 ahora);
// Removes active effects that have already ended.
void vencer_efectos(EstadoJugador& j, u64 ahora);
// On restart request (C_Restart) the server relocates the character and resends what it sees:
// everything else and the death state are discarded.
void reiniciar_jugador(Mundo& m);

// Segment containing the cell; loaded the first time (on the spot: for game
// logic, as whether a cell is passable). nullptr if it does not exist on disk.
const SegmentoMapa* segmento(Mundo& m, const Recursos& rec, int x, int y);
// Same, without waiting (for the render): if absent, requests it from the load thread and returns nullptr.
const SegmentoMapa* segmento_cargado(Mundo& m, const Recursos& rec, int x, int y);
// Once per frame, before drawing: stores the segments the thread finished and frees those
// left more than `radio` segments away from (x, y). Segment pointers are valid until the next
// call.
void actualizar_segmentos(Mundo& m, int x, int y, int radio);
bool celda_pasable(Mundo& m, const Recursos& rec, int x, int y);
// Zone type (normal / safe / combat) of a cell; NORMAL if its segment does not exist.
TipoZona tipo_zona_celda(Mundo& m, const Recursos& rec, int x, int y);
// Is there a client map portal on the cell? (see PortalMapa)
bool es_portal(Mundo& m, const Recursos& rec, int x, int y);

// Isometric projection (l1j-client map_coord.cpp): cell -> world pixel. In double:
// coordinates are around 32,000 (≈1.5 million pixels) and in float the camera subtraction
// would lose ~0.2 px, more than the smooth camera step (1/pixel scale).
inline double mundo_px(double x, double y) { return (x + y) * 24.0; }
inline double mundo_py(double x, double y) { return (y - x) * 12.0; }

// The .spr walk frames already carry the offset: the body advances 0, ¼, ½, ¾ of a
// cell relative to the ORIGIN cell (verified on characters and monsters). Hence:
//  - the sprite is drawn at origen_paso() and the animation does the rest (like the original);
//  - posicion_interpolada() is the continuous position, for the smooth camera, names and order;
//  - fraccion_frame() is how far the visible walk frame has advanced.
//
// Interpolated (continuous) cell of the object at instant `ahora` (in double for the same reason).
void posicion_interpolada(const Mundo& m, Slot s, u64 ahora, double& x, double& y);
bool moviendose(const Mundo& m, Slot s, u64 ahora);
// Cell from which the sprite is drawn: the origin one while the step lasts, otherwise the current.
void origen_paso(const Mundo& m, Slot s, u64 ahora, i32& x, i32& y);
// Cell fraction the visible walk frame has advanced (frame start: 0, ¼, ½, ¾ with
// 4 equal frames); 0 if not moving. Without the action in the table, 4 equal frames.
double fraccion_frame(const Mundo& m, Slot s, u64 ahora);
// Where the body appears: step origin + what the visible frame advanced (in frame steps).
void posicion_visible(const Mundo& m, Slot s, u64 ahora, double& x, double& y);
// For the animation: it keeps "walking" a quarter step more, because the next S_MoveCharPacket
// usually arrives a few ms late and the rest pose would flicker between steps.
bool caminando(const Mundo& m, Slot s, u64 ahora);
// Step duration: the sprite's walk animation (with weapon), like the server
// (spr_actions); × 3/4 fast (haste), × 4/3 slow.
u16 duracion_paso(const Mundo& m, GfxId gfx, u8 arma, u8 velocidad);
// Object step duration: duracion_paso with brave, the third accelerant and the queue (0x4cda90).
u16 duracion_paso_objeto(const Mundo& m, Slot s);
// Frame-length factor of a non-walk action (exe 0x4cda90): frames last num / den of their length in the
// table. `accion` is the action with the weapon already added. For drawing, ritmo_de (which uses the factor fixed at start).
struct Ritmo {
    u32 num = 1, den = 1;
};
Ritmo ritmo_accion(const Mundo& m, Slot s, u8 accion);
// Fixes the factor of the point action that just started (O_ACCION / O_TACCION): the original recomputes each
// frame's length when it reaches it, so a factor change does not move what already played; with the total time scaled, fixing it at
// start prevents the animation from jumping. Call after setting O_ACCION, O_TACCION and O_DANO_RAPIDO.
void fijar_ritmo(Mundo& m, Slot s);
// Factor `accion` is drawn with: the fixed one if it is the current point action, otherwise the current one (loops).
Ritmo ritmo_de(const Mundo& m, Slot s, u8 accion);
// SetAction(1) spends one of Triple Arrow / Foe Slayer's quick attacks (0x4c96e3).
void gastar_rafaga(TablaObjetos& o, Slot s, i32 accion);
// Action with the weapon stance, as drawn (only attack and damage add it, SetAction 0x4c96c0).
u8 accion_con_arma(const Mundo& m, Slot s, u8 base);
// True while the object is doing an action or step, or has queued entries (exe IsBusy 0x4cb8a0).
bool ocupado(const Mundo& m, Slot s, u64 ahora);
// Starts the queued actions of objects no longer busy. Once per frame, after aplicar_eventos.
void avanzar_colas(Mundo& m, u64 ahora);

}  // namespace lin
