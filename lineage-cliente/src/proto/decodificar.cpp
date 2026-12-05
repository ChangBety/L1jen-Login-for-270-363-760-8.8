// Formats taken from the S_*.java classes of L1J-JP 3.63c and verified against the local server
// con herramientas/prueba_login.py.
#include "proto/decodificar.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include "recursos/big5.h"

namespace lin {

namespace {

struct Lector : LectorBinario {
    Arena* arena;
    PerfilProtocolo perfil;
    u8 c() { return u8_(); }
    u16 h() { return u16_(); }
    u32 d() { return u32_(); }
    // N little-endian bytes to i32: the width comes from the profile, not the version.
    i32 leer(u8 n) {
        u32 v = 0;
        for (u8 i = 0; i < n; ++i) v |= static_cast<u32>(c()) << (8 * i);
        return static_cast<i32>(v);
    }
    // Life and mana: width given by the profile (2 bytes up to 3.63, 4 in 3.80C).
    i32 vida() { return leer(perfil.bytes_vida); }
    // CP949 string terminated with \0, copied into the frame arena.
    std::string_view s() {
        size_t ini = pos;
        while (pos < datos.size() && datos[pos] != 0) ++pos;
        std::string_view v(reinterpret_cast<const char*>(datos.data() + ini), pos - ini);
        if (pos < datos.size()) ++pos;
        else error = true;
        if (perfil.texto_big5) {
            static thread_local std::string utf8;
            big5_a_utf8(v, utf8);
            return arena->copiar(utf8);
        }
        return arena->copiar(v);
    }
};

using Decodificador = bool (*)(Lector&, Evento&);

// Our own character's AC as the original shows it (0x4b0c16, 0x4b4ce2, 0x4b3b09): the byte [0x8f07df] is sign-extended and then
// everything >= 0x28 has 0x100 subtracted, so a protocol byte 0x28..0x7f reads as -216..-129 instead of +40..+127.
int ca_original(u8 b) { return b >= 0x28 ? static_cast<int>(b) - 256 : b; }

bool ignorar(Lector&, Evento& e) { e.tipo = Ev::IGNORADO; return true; }

// S_ServerVersion: c c d d d d d c c c d d h
bool version(Lector& l, Evento& e) { e.tipo = Ev::VERSION_SERVIDOR; l.c(); e.v[0] = l.c(); return true; }
// S_LoginResult: c reason (0 ok, 8 user/password, 22 account in use, 7 already exists)
bool login(Lector& l, Evento& e) { e.tipo = Ev::RESULTADO_LOGIN; e.v[0] = l.c(); return true; }
bool noticias(Lector& l, Evento& e) { e.tipo = Ev::NOTICIAS; e.s[0] = l.s(); return true; }
// S_CharAmount: c count, c max
bool cantidad(Lector& l, Evento& e) { e.tipo = Ev::CANTIDAD_PERSONAJES; e.v[0] = l.c(); e.v[1] = l.c(); return true; }
// S_CharPacks / S_NewCharPacket: s nombre, s clan, c clase, c sexo, h legal, h hp, h mp, c ca,
// c level, c str, c dex, c con, c wis, c cha, c int, c 0, d birthday, c checksum
bool personaje(Lector& l, Evento& e) {
    e.tipo = (e.origen == Srv::NEWCHARPACK) ? Ev::PERSONAJE_NUEVO : Ev::PERSONAJE;
    e.s[0] = l.s();
    e.s[1] = l.s();
    e.v[PJ_CLASE] = l.c();
    e.v[PJ_SEXO] = l.c();
    e.v[PJ_LEGAL] = static_cast<i16>(l.h());
    e.v[PJ_HP] = l.h();
    e.v[PJ_MP] = l.h();
    e.v[PJ_CA] = ca_original(l.c());
    e.v[PJ_NIVEL] = l.c();
    e.v[PJ_FUE] = l.c();
    e.v[PJ_DES] = l.c();
    e.v[PJ_CON] = l.c();
    e.v[PJ_SAB] = l.c();
    e.v[PJ_CAR] = l.c();
    e.v[PJ_INT] = l.c();
    e.v[PJ_GM] = l.quedan(1) ? l.c() : 0;  // "is Administrator" byte (S_CharPacks): enables GM shortcuts
    return true;
}
// S_CharCreateStatus: c reason (2 ok, 6 already exists, 9 invalid name, 21 allocation/count)
bool crear(Lector& l, Evento& e) { e.tipo = Ev::RESULTADO_CREAR; e.v[0] = l.c(); return true; }
bool borrado(Lector& l, Evento& e) { e.tipo = Ev::PERSONAJE_BORRADO; e.v[0] = l.c(); return true; }
bool entrar(Lector&, Evento& e) { e.tipo = Ev::ENTRAR_JUEGO; return true; }
bool desconexion(Lector&, Evento& e) { e.tipo = Ev::DESCONECTADO; return true; }
// S_OwnCharStatus: d id, c nivel, d exp, c fue int sab des con car, h hp hpmax mp mpmax, c ca,
// d hora, c comida, c peso, h legal, c fuego agua viento tierra, d muertes
bool estado(Lector& l, Evento& e) {
    e.tipo = Ev::ESTADO_PROPIO;
    e.id = l.d();
    e.v[EP_NIVEL] = l.c();
    e.v[EP_EXP] = static_cast<i32>(l.d());
    for (int i = EP_FUE; i <= EP_CAR; ++i) e.v[i] = l.c();
    e.v[EP_HP] = l.vida();
    e.v[EP_HPMAX] = l.vida();
    e.v[EP_MP] = l.vida();
    e.v[EP_MPMAX] = l.vida();
    e.v[EP_CA] = ca_original(l.c());
    l.d();
    e.v[EP_COMIDA] = l.c();
    e.v[EP_PESO] = l.c();
    e.v[EP_LEGAL] = static_cast<i16>(l.h());
    return true;
}
// S_MapID: h map, c underwater (and 8 zero bytes).
// S_WarTime uses the same opcode (150): h 6, s time zone, c c c, 6 × (d time, c 0). Told apart by
// length (S_MapID brings 11 bytes). The time: minutes since 1997-01-01 17:00 (local time), minus
// 1200, divided by 182 (S_WarTime.java); returned in minutes since 1970-01-01 00:00.
constexpr i32 MINUTOS_1997 = 9862 * 1440 + 17 * 60;  // 1997-01-01 17:00 since 1970
// S_WarTime: h count (max 6), s time zone, c c c, count x (d hour, c 0). Own opcode in s3ep1 / tw380.
bool tiempo_guerra(Lector& l, Evento& e) {
    e.tipo = Ev::FECHA_ASEDIO;
    const int n = std::min<int>(l.h(), 6);
    e.s[0] = l.s();
    l.c();
    l.c();
    l.c();
    int validas = 0;
    for (int i = 0; i < n && !l.error; ++i) {
        // In i64; a date that does not fit i32 (an absurd server value) is discarded rather than
        // truncated to any other date.
        const i64 m = MINUTOS_1997 + 1200 + static_cast<i64>(static_cast<i32>(l.d())) * 182;
        l.c();
        if (m >= INT32_MIN && m <= INT32_MAX) e.v[FA_MINUTOS + validas++] = static_cast<i32>(m);
    }
    e.v[FA_N] = validas;
    return !l.error;
}
bool mapa(Lector& l, Evento& e) {
    if (l.quedan(30)) return tiempo_guerra(l, e);  // jp363 shares the opcode: told apart by length
    e.tipo = Ev::MAPA;
    e.v[0] = l.h();
    e.v[1] = l.c();
    return true;
}
// S_*Pack (characters, NPCs, doors...): h x, h y, d id, h gfx, c state/weapon, c direction,
// c light, c speed, d exp, h legal, s name, s title, c flags, d clan, s clan, s ?, c ?, c hp%
bool poner(Lector& l, Evento& e) {
    e.tipo = Ev::PONER_OBJETO;
    e.v[OB_X] = l.h();
    e.v[OB_Y] = l.h();
    e.id = l.d();
    e.v[OB_GFX] = l.h();
    e.v[OB_ESTADO] = l.c();
    e.v[OB_DIR] = l.c() & 7;
    e.v[OB_LUZ] = l.c();
    e.v[OB_VEL] = l.c();
    e.v[OB_CANTIDAD] = static_cast<i32>(l.d());
    e.v[OB_LEGAL] = static_cast<i16>(l.h());
    e.s[0] = l.s();
    e.s[1] = l.s();
    e.v[OB_FLAGS] = l.c();
    e.v[OB_CLAN] = static_cast<i32>(l.d());
    l.s();
    const std::string_view dueno = l.s();  // the pet or summon's (empty for the others)
    e.v[OB_MASCOTA] = dueno.empty() ? 0 : 1;
    if (!dueno.empty()) {  // like the original: "Andromeda's" over the name
        char* p = l.arena->reservar_arreglo<char>(dueno.size() + 2);
        if (!p) return false;  // arena del frame llena
        std::memcpy(p, dueno.data(), dueno.size());
        std::memcpy(p + dueno.size(), "'s", 2);
        e.s[1] = {p, dueno.size() + 2};
    }
    e.v[OB_RANGO] = l.c() >> 4;
    e.v[OB_HP] = l.c();
    l.c();
    e.v[OB_NIVEL] = l.c();  // S_NPCPack: the level; S_OtherCharPacks: 0
    l.error = false;  // the variants (door, pet...) differ at the end; what was read is enough
    return true;
}
// S_MoveCharPacket: d id, h x, h y (PREVIOUS position), c direction
bool mover(Lector& l, Evento& e) {
    e.tipo = Ev::MOVER_OBJETO;
    e.id = l.d();
    int x = l.h(), y = l.h(), dir = l.c() & 7;
    e.v[0] = x + DIR_DX[dir];
    e.v[1] = y + DIR_DY[dir];
    e.v[2] = dir;
    return true;
}
bool quitar(Lector& l, Evento& e) { e.tipo = Ev::QUITAR_OBJETO; e.id = l.d(); return true; }
bool direccion(Lector& l, Evento& e) { e.tipo = Ev::CAMBIAR_DIRECCION; e.id = l.d(); e.v[0] = l.c() & 7; return true; }
bool luz(Lector& l, Evento& e) { e.tipo = Ev::LUZ; e.id = l.d(); e.v[0] = l.c(); return true; }
bool hora(Lector& l, Evento& e) { e.tipo = Ev::HORA_JUEGO; e.v[0] = static_cast<i32>(l.d()); return true; }
bool clima(Lector& l, Evento& e) { e.tipo = Ev::CLIMA; e.v[0] = l.c(); return true; }
bool hp(Lector& l, Evento& e) { e.tipo = Ev::HP; e.v[0] = l.vida(); e.v[1] = l.vida(); return true; }
bool mp(Lector& l, Evento& e) { e.tipo = Ev::MP; e.v[0] = l.vida(); e.v[1] = l.vida(); return true; }
// S_ServerMessage / S_BlueMessage: h id del mensaje (string-e.tbl), c n, n × s argumentos
// (2 are kept; no L1J message uses more).
bool mensaje(Lector& l, Evento& e) {
    e.tipo = Ev::MENSAJE_SERVIDOR;
    e.v[MS_ID] = l.h();
    int n = l.c();
    e.v[MS_NARGS] = n < 2 ? n : 2;
    e.v[MS_AZUL] = e.origen == Srv::BLUEMESSAGE;
    for (int i = 0; i < n && !l.error; ++i) {
        std::string_view a = l.s();
        if (i < 2) e.s[i] = a;
    }
    return true;
}
// S_ChatPacket / S_NpcChatPacket (NORMALCHAT, NPCSHOUT): c type, d id, s text (the shout adds
// h x, h y). S_ChatPacket / S_SystemMessage (GLOBALCHAT): c tipo, s texto.
// S_ChatPacket type 16 (WHISPERCHAT): s sender, s text.
bool chat(Lector& l, Evento& e) {
    e.tipo = Ev::CHAT;
    if (e.origen == Srv::WHISPERCHAT) {
        e.v[0] = CHAT_SUSURRO;
        e.s[1] = l.s();
        e.s[0] = l.s();
        return true;
    }
    e.v[0] = l.c();
    if (e.origen != Srv::GLOBALCHAT) e.id = l.d();
    e.s[0] = l.s();
    if (e.v[0] == CHAT_GRITO && e.origen != Srv::GLOBALCHAT && l.quedan(4)) {  // the shout carries the speaker's cell
        e.v[CH_X] = l.h();
        e.v[CH_Y] = l.h();
        e.v[CH_CON_POS] = 1;
    }
    return true;
}
// S_Exp: c nivel, d experiencia acumulada
bool experiencia(Lector& l, Evento& e) { e.tipo = Ev::EXPERIENCIA; e.v[0] = l.c(); e.v[1] = static_cast<i32>(l.d()); return true; }
// S_Lawful: d id, h alineamiento, d 0
bool legal(Lector& l, Evento& e) { e.tipo = Ev::LEGAL; e.id = l.d(); e.v[0] = static_cast<i16>(l.h()); return true; }
// S_SpMr: c SP agregado por equipo, c MR agregada
bool sp_mr(Lector& l, Evento& e) { e.tipo = Ev::SP_MR; e.v[0] = static_cast<i8>(l.c()); e.v[1] = static_cast<i8>(l.c()); return true; }
// S_OwnCharAttrDef: c CA, c fuego, c agua, c viento, c tierra
bool defensa(Lector& l, Evento& e) {
    e.tipo = Ev::DEFENSA;
    e.v[DF_CA] = ca_original(l.c());
    for (int i = DF_FUEGO; i <= DF_TIERRA; ++i) e.v[i] = static_cast<i8>(l.c());
    return true;
}
// S_OwnCharStatus2: c str int wis dex con cha, c weight (0–240). Same indices as ESTADO_PROPIO.
bool atributos(Lector& l, Evento& e) {
    e.tipo = Ev::ATRIBUTOS;
    for (int i = EP_FUE; i <= EP_CAR; ++i) e.v[i] = l.c();
    e.v[EP_PESO] = l.c();
    return true;
}
// S_PacketBox: c subtype and data by subtype. For now:
//  - peso (10, escala de 240) y comida (11, 0–225);
//  - effect icons: S_SkillIconAura (0x16: c spell index, h seconds) and those of
//    S_SkillIconGFX that L1J sends for effects with a duration (34 blue potion, 40 Immune to Harm:
//    h segundos) y S_SkillIconWisdomPotion (0x39: c 0x2c, h segundos / 4).
//  - siege (0–4): see below.
constexpr int AURA_MALDICION = 221;
constexpr int CAJA_AURA = 0x16, CAJA_POCION_AZUL = 34, CAJA_INMUNE = 40, CAJA_SABIDURIA = 0x39;
constexpr int CAJA_PESCA = 55;  // FISHING: the bite (exe 0x49184c -> 0x4918fb)
constexpr int CAJA_CLASES = 21, CAJA_POLIMORFO = 35, CAJA_SIN_CHAT = 36, CAJA_56 = 56, CAJA_QUITA_87 = 59, CAJA_74 = 74, CAJA_75 = 75;
constexpr int CAJA_DUELO = 5, CAJA_NIVEL = 12, CAJA_ELFO = 15, CAJA_ALCALDE = 23, CAJA_LOGOUT = 42,
              CAJA_SIN_REINICIO = 43, CAJA_COLISEO = 49, CAJA_COCINA = 52;
// S_PacketBox subtypes that are only a string-e.tbl message, converted to MENSAJE_SERVIDOR (ids checked
// against the text table: 130 "cannot restart while in combat", 672/673 object level limits, 678-683 spirit
// elf, 764 new mayor, 1045-1047 Battle Coliseum).
//  - 12: c min, c max (l1j-en sends 0 and the max level): over max -> 673 with the number;
//  - 15: c n: 1 spirit dissolved (678); 2..5 fire / water / wind / earth force (679 + element);
//  - 23: s nombre; 43: sin cuerpo; 49: c id: 1 empieza, 2 cancelado, 3 terminado.
void caja_mensaje(Lector& l, Evento& e, int sub) {
    static constexpr const char* ELEMENTOS[] = {"fire", "water", "wind", "earth"};  // string-e.tbl 680-683
    e.tipo = Ev::MENSAJE_SERVIDOR;
    e.v[MS_NARGS] = 0;
    if (sub == CAJA_SIN_REINICIO) {
        e.v[MS_ID] = 130;
    } else if (sub == CAJA_ALCALDE) {
        e.v[MS_ID] = 764;
        e.s[0] = l.s();
        e.v[MS_NARGS] = 1;
    } else if (sub == CAJA_NIVEL) {
        l.c();  // min level: l1j-en only sends the "over max" case; the min needs our own level
        const int maximo = l.c();
        char* p = l.arena->reservar_arreglo<char>(4);
        if (maximo == 0 || !p) { e.tipo = Ev::IGNORADO; return; }
        const int n = std::snprintf(p, 4, "%d", maximo);
        e.v[MS_ID] = 673;
        e.s[0] = {p, static_cast<size_t>(n)};
        e.v[MS_NARGS] = 1;
    } else if (sub == CAJA_ELFO) {
        const int n = l.c();
        if (n == 1) {
            e.v[MS_ID] = 678;
        } else if (n >= 2 && n <= 5) {
            e.v[MS_ID] = 679;
            e.s[0] = ELEMENTOS[n - 2];
            e.v[MS_NARGS] = 1;
        } else {
            e.tipo = Ev::IGNORADO;
        }
    } else {  // CAJA_COLISEO
        const int id = l.c();
        if (id < 1 || id > 3) e.tipo = Ev::IGNORADO;
        else e.v[MS_ID] = id == 1 ? 1045 : id == 2 ? 1047 : 1046;
    }
}
bool caja(Lector& l, Evento& e) {
    int sub = l.c();
    if (sub == 10 || sub == 11) {
        e.tipo = sub == 10 ? Ev::PESO : Ev::COMIDA;
        e.v[0] = l.c();
    } else if (sub == CAJA_AURA) {
        e.tipo = Ev::ICONO_EFECTO;
        e.v[IE_CLASE] = IE_AURA;
        e.v[IE_TIPO] = l.c();
        e.v[IE_SEG] = l.h();
        // Aura 221 carries a byte that picks the slot (S3EP1U 0x4904b8): 2 Yahee curse, 1 Barlog curse,
        // 6 a third slot; any other value shows nothing. Folded into the type as 221 / 222 / 223.
        if (e.v[IE_TIPO] == AURA_MALDICION) {
            const int extra = l.quedan(1) ? l.c() : 0;
            if (extra == 2) e.v[IE_TIPO] = AURA_MALDICION;
            else if (extra == 1) e.v[IE_TIPO] = AURA_MALDICION + 1;
            else if (extra == 6) e.v[IE_TIPO] = AURA_MALDICION + 2;
            else e.tipo = Ev::IGNORADO;
        }
    } else if (sub == CAJA_PESCA) {
        e.tipo = Ev::PESCA_PICADA;
    } else if (sub == CAJA_POCION_AZUL || sub == CAJA_INMUNE) {
        e.tipo = Ev::ICONO_EFECTO;
        e.v[IE_CLASE] = IE_ICONO;
        e.v[IE_TIPO] = sub;
        e.v[IE_SEG] = l.h();
    } else if (sub == CAJA_SABIDURIA) {
        e.tipo = Ev::ICONO_EFECTO;
        e.v[IE_CLASE] = IE_ICONO;
        e.v[IE_TIPO] = sub;
        l.c();
        e.v[IE_SEG] = l.h() * 4;
    } else if (sub == CAJA_DUELO) {
        // d opponent id (0 = duel ended), d own id
        const u32 id = l.d();
        e.tipo = id ? Ev::DUELO : Ev::IGNORADO;
        e.id = id;
    } else if (sub == CAJA_NIVEL || sub == CAJA_ELFO || sub == CAJA_ALCALDE || sub == CAJA_SIN_REINICIO || sub == CAJA_COLISEO) {
        caja_mensaje(l, e, sub);
    } else if (sub == CAJA_CLASES || sub == CAJA_POLIMORFO || sub == CAJA_SIN_CHAT || sub == CAJA_56 || sub == CAJA_QUITA_87 ||
               sub == CAJA_74 || sub == CAJA_75) {
        // Buff icons whose slot depends on our own sprite or class: resolved in icono_de_caja (mundo.cpp).
        //  - 21: c b0..b3 (duration b*16-8 s each); 35 polymorph, 36 chat ban, 74: h seconds;
        //  - 56: h segundos, [h]; 59: h 0 (quita); 75: c n (0 quita).
        e.tipo = Ev::ICONO_EFECTO;
        e.v[IE_CLASE] = IE_CONTEXTO;
        e.v[IE_TIPO] = sub;
        if (sub == CAJA_CLASES) {
            for (int i = 0; i < 4; ++i) e.v[IE_EXTRA + i] = l.c();
        } else if (sub == CAJA_75) {
            e.v[IE_EXTRA] = l.c();
        } else {
            e.v[IE_SEG] = static_cast<i16>(l.h());
            if (sub == CAJA_56 && l.quedan(2)) e.v[IE_EXTRA] = l.h();
        }
    } else if (sub == CAJA_COCINA) {
        // COOK_WINDOW (S3EP1U 0x49135f): d constant, c 1 (0: the exe replies with C_ItemUse, never sent), c stage - 1.
        l.d();
        e.tipo = Ev::COCINA;
        e.v[0] = l.c();
        e.v[1] = l.c();
    } else if (sub == CAJA_LOGOUT) {
        e.tipo = Ev::VOLVER_PERSONAJES;  // back to character selection with the saved list
    } else if (sub <= 4) {
        // Siege: 0 start, 1 end, 2 continue (c castle, h 0); 3 initiative and 4 occupied (nothing else).
        e.tipo = Ev::ASEDIO;
        e.v[GU_TIPO] = sub;
        if (sub <= 2) e.v[GU_CASTILLO] = l.c();
    } else {
        e.tipo = Ev::IGNORADO;
    }
    return true;
}
// S_DoActionGFX: d id, c action. S_DoActionShop (action 70, shop opened): and the title.
constexpr int ACC_TIENDA = 70;
constexpr int ACC_PESCA = 71;  // S_Fishing (ActionCodes.ACTION_Fishing)
bool accion(Lector& l, Evento& e) {
    e.tipo = Ev::ACCION_OBJETO;
    e.id = l.d();
    e.v[0] = l.c();
    if (e.v[0] == ACC_TIENDA && l.quedan(1)) e.s[0] = l.s();
    if (e.v[0] == ACC_PESCA && l.quedan(4)) {  // S_Fishing: h x, h y of the bobber (then d 0, h 0)
        e.v[1] = l.h();
        e.v[2] = l.h();
    }
    l.error = false;  // the title may arrive without \0
    return true;
}
// S_CharVisualUpdate: d id, c arma/estado
bool visual(Lector& l, Evento& e) { e.tipo = Ev::CAMBIO_VISUAL; e.id = l.d(); e.v[0] = l.c(); return true; }

// S_AttackPacket / S_AttackMissPacket / S_AttackPacketForNpc / S_UseAttackSkill / S_UseArrowSkill:
// c action, d attacker, d target, hit (0 = missed; profile width: 2 bytes up to 3.3c, 1 in
// US 2009), c direction, and a remainder by variant:
//  - melee hit or miss: 5 bytes (target position and marks);
//  - spell or arrow: d sequence number, h projectile graphic, c use type (6 spell,
//    127 flecha), h x, h y del atacante, h x, h y del objetivo y 5 bytes en 0.
// The attacker gets their own, but not the target's damage S_DoActionGFX: the client
// deduce del golpe.
bool ataque(Lector& l, Evento& e) {
    e.tipo = Ev::ATAQUE;
    e.v[AT_ACCION] = l.c();
    e.id = l.d();
    e.v[AT_OBJETIVO] = static_cast<i32>(l.d());
    e.v[AT_GOLPE] = l.leer(l.perfil.bytes_golpe_ataque) != 0;
    e.v[AT_DIR] = l.c() & 7;
    if (l.quedan(4 + 2 + 1 + 8)) {
        l.d();
        e.v[AT_GFX] = l.h();
        l.c();
        e.v[AT_X0] = l.h();
        e.v[AT_Y0] = l.h();
        e.v[AT_X1] = l.h();
        e.v[AT_Y1] = l.h();
    }
    return true;
}

// S_AddSkill / S_DelSkill: c header (32, 50 or 100 by the levels present), 28 rows of
// bits (fila = nivel del hechizo; bit c = hechizo fila*8+c+1) y relleno.
bool hechizos(Lector& l, Evento& e) {
    e.tipo = Ev::HECHIZOS;
    e.v[HZ_AGREGAR] = e.origen == Srv::ADDSKILL;
    l.c();
    for (int i = 0; i < FILAS_HECHIZOS; ++i)
        e.v[HZ_FILAS + i / 4] |= static_cast<i32>(static_cast<u32>(l.c()) << (8 * (i % 4)));
    l.error = false;  // the final padding varies between versions
    return true;
}
// S_SkillSound: d object, h graphic (and padding)
bool efecto_objeto(Lector& l, Evento& e) {
    e.tipo = Ev::EFECTO;
    e.id = l.d();
    e.v[EF_GFX] = l.h();
    return true;
}
// S_EffectLocation: h x, h y, h graphic
bool efecto_celda(Lector& l, Evento& e) {
    e.tipo = Ev::EFECTO;
    e.v[EF_X] = l.h();
    e.v[EF_Y] = l.h();
    e.v[EF_GFX] = l.h();
    return true;
}
// S_SkillHaste / S_SkillBrave: d objeto, c tipo, h segundos
bool velocidad(Lector& l, Evento& e) {
    e.tipo = Ev::VELOCIDAD;
    e.id = l.d();
    e.v[VE_CLASE] = e.origen == Srv::SKILLHASTE ? VE_HASTE : VE_BRAVE;
    e.v[VE_TIPO] = l.c();
    e.v[VE_SEG] = l.h();
    return true;
}
// S_ChangeShape: d object, h gfx, h 29 (or 0 if the weapon was dropped)
bool forma(Lector& l, Evento& e) {
    e.tipo = Ev::CAMBIO_FORMA;
    e.id = l.d();
    e.v[CF_GFX] = l.h();
    e.v[CF_ARMA] = l.h() != 0;
    return true;
}
// S_ShowHTML (S_NPCTalkReturn, S_ShowPolyList, S_NoSell...): d object, s page id and, if
// it has data, h 1, h n, n × s (the page's <var src="#N">). The data are joined in s[1].
bool html(Lector& l, Evento& e) {
    e.tipo = Ev::HTML;
    e.id = l.d();
    e.s[0] = l.s();
    // S_Party / S_Pledge send h 1 or 2 and the data count; with no data, h 0, h 0.
    // S_AuctionBoardRead ("agsel"): s house, h 9 and the data, without the h 1.
    int n = -1;
    if (e.s[0] == "agsel" && l.quedan(3)) {
        const std::string_view casa = l.s();
        // Digits only, up to 9 (fits i32). Otherwise 0 = no house: a similar number would be another house
        // and "map"/"apply" would send the wrong one.
        const bool numero = !casa.empty() && casa.size() <= 9 &&
                            std::all_of(casa.begin(), casa.end(), [](char c) { return c >= '0' && c <= '9'; });
        for (char c : numero ? casa : std::string_view{}) e.v[HT_CASA] = e.v[HT_CASA] * 10 + (c - '0');
        n = l.h();
    } else if (l.quedan(4) && l.h() != 0) {
        n = l.h();
    }
    if (n >= 0) {
        n = std::min(n, 16);
        std::string_view datos[16];
        size_t total = 0;
        for (int i = 0; i < n; ++i) {
            const size_t ini = l.pos;
            while (l.pos < l.datos.size() && l.datos[l.pos] != 0) ++l.pos;
            datos[i] = {reinterpret_cast<const char*>(l.datos.data()) + ini, l.pos - ini};
            total += datos[i].size();
            ++l.pos;
        }
        // S_Pledge sends 3 data (clan, online, all; names separated by spaces) but
        // the "pledge"/"pledgeM" pages read 5: #0 clan, #1 count and #2 names of the
        // online, #3 and #4 the all list. The counts are tallied by the client.
        char cuentas[2][8] = {};
        if (n == 3 && e.s[0].starts_with("pledge")) {
            for (int j = 0; j < 2; ++j) {
                int c = 0;
                for (size_t i = 0; i < datos[j + 1].size(); ++i)
                    c += datos[j + 1][i] != ' ' && (i == 0 || datos[j + 1][i - 1] == ' ');
                int m = std::snprintf(cuentas[j], sizeof cuentas[j], "%d", c);
                total += static_cast<size_t>(m);
            }
            datos[4] = datos[2];
            datos[3] = {cuentas[1], std::strlen(cuentas[1])};
            datos[2] = datos[1];
            datos[1] = {cuentas[0], std::strlen(cuentas[0])};
            n = 5;
        }
        char* p = l.arena->reservar_arreglo<char>(total + static_cast<size_t>(n));
        if (!p) return false;
        size_t k = 0;
        for (int i = 0; i < n; ++i) {
            if (i) p[k++] = SEPARADOR_DATOS;
            for (char c : datos[i]) p[k++] = c;
        }
        e.s[1] = {p, k};
        e.v[HT_DATOS] = n;
    }
    l.error = false;  // S_NoSell y otras variantes terminan distinto
    return true;
}
// S_MessageYN: [h 0][d question number] h type (string-e.tbl), 1 to 3 × s arguments. The US 2009
// carries neither the h 0 nor the number (the profile sets them to 0, and the number goes unused: its reply
// short sends only the type); the type goes first.
bool pregunta(Lector& l, Evento& e) {
    e.tipo = Ev::PREGUNTA;
    l.saltar(l.perfil.bytes_pre_pregunta);
    e.v[PR_NUMERO] = l.leer(l.perfil.bytes_numero_pregunta);
    e.v[PR_TIPO] = l.h();
    if (l.quedan(1)) e.s[0] = l.s();
    if (l.quedan(1)) e.s[1] = l.s();
    l.error = false;
    return true;
}
// S_Trade: s with whom
bool intercambio_abrir(Lector& l, Evento& e) {
    e.tipo = Ev::INTERCAMBIO_ABRIR;
    e.s[0] = l.s();
    return true;
}
// S_TradeAddItem: c side (0 our own, 1 the other's), h gfx, s name, c blessing, c 0
bool intercambio_item(Lector& l, Evento& e) {
    e.tipo = Ev::INTERCAMBIO_ITEM;
    e.v[IN_LADO] = l.c();
    e.v[IN_GFX] = l.h();
    e.s[0] = l.s();
    e.v[IN_BENDICION] = l.c();
    l.error = false;
    return true;
}
// S_TradeStatus: c 0 terminado, 1 cancelado
bool intercambio_fin(Lector& l, Evento& e) {
    e.tipo = Ev::INTERCAMBIO_FIN;
    e.v[IN_CANCELADO] = l.c();
    return true;
}
// S_CharTitle: d character, s title
// S_ChangeName: d object id, s name (may be "$nnnn", resolved on draw like any object name)
bool cambio_nombre(Lector& l, Evento& e) {
    e.tipo = Ev::CAMBIO_NOMBRE;
    e.id = l.d();
    e.s[0] = l.s();
    return true;
}
bool titulo(Lector& l, Evento& e) {
    e.tipo = Ev::TITULO;
    e.id = l.d();
    e.s[0] = l.s();
    return true;
}
// S_Emblem: d clan, 384 bytes (16 × 12 RGB555 pixels), c 0, h 0
bool emblema(Lector& l, Evento& e) {
    e.tipo = Ev::EMBLEMA;
    e.id = l.d();
    if (!l.quedan(BYTES_EMBLEMA)) return false;
    char* p = l.arena->reservar_arreglo<char>(BYTES_EMBLEMA);
    if (!p) return false;
    std::memcpy(p, l.datos.data() + l.pos, BYTES_EMBLEMA);
    l.saltar(BYTES_EMBLEMA);
    e.s[0] = {p, BYTES_EMBLEMA};
    l.error = false;
    return true;
}
// S_SkillBuy: d 100, h n, n × d spell index (skill id - 1) not yet known
bool magia_en_venta(Lector& l, Evento& e) {
    e.tipo = Ev::MAGIA_EN_VENTA;
    l.d();
    int n = l.h();
    for (int i = 0; i < n && !l.error; ++i) {
        u32 k = l.d();
        if (k < 64) e.v[MV_MASCARA + k / 32] |= static_cast<i32>(1u << (k % 32));
    }
    return true;
}
// S_Door: h x, h y, c direction (0 ／, 1 ＼), c 0 passable / 1 not
bool puerta(Lector& l, Evento& e) {
    e.tipo = Ev::PUERTA;
    e.v[PU_X] = l.h();
    e.v[PU_Y] = l.h();
    l.c();
    e.v[PU_BLOQUEADA] = l.c() != 0;
    return true;
}
// S_Paralysis: c subtype (2/3 paralysis, 4/5 paralysis 2, 7 teleport wait end, 10/11
// sleep, 12/13 frozen, 22/23 stunned, 24/25 bound; each pair starts and ends)
bool paralisis(Lector& l, Evento& e) { e.tipo = Ev::PARALISIS; e.v[0] = l.c(); return true; }
// S_Poison: d objeto, c verde (veneno), c gris (congelado)
bool veneno(Lector& l, Evento& e) {
    e.tipo = Ev::VENENO;
    e.id = l.d();
    e.v[VE_VERDE] = l.c();
    e.v[VE_GRIS] = l.c();
    return true;
}
// S_CurseBlind: h 0 ve, 1 ciego, 2 ciego con Floating Eye
bool ceguera(Lector& l, Evento& e) { e.tipo = Ev::CEGUERA; e.v[0] = l.h(); return true; }
// S_InputAmount: d object, d price, d initial, d min, d max, h ?, and texts by who sends it:
// S_HowManyMake "request", action; S_ApplyAuction/S_SellHouse "agapply", "agapply N";
// S_HowManyKey (inn): page, h 1, h 2, s NPC, s price. The action is returned: the second
// text if the first is "request" or its prefix; otherwise the first.
bool pedir_cantidad(Lector& l, Evento& e) {
    e.tipo = Ev::PEDIR_CANTIDAD;
    e.id = l.d();
    e.v[PC_PRECIO] = static_cast<i32>(l.d());
    e.v[PC_INICIAL] = static_cast<i32>(l.d());
    e.v[PC_MIN] = static_cast<i32>(l.d());
    e.v[PC_MAX] = static_cast<i32>(l.d());
    l.h();
    std::string_view s1 = l.s();
    if (l.error) return false;
    std::string_view s2 = l.quedan(1) ? l.s() : std::string_view{};
    const bool segundo = s1 == "request" || (s2.size() > s1.size() && s2.substr(0, s1.size()) == s1 && s2[s1.size()] == ' ');
    e.s[0] = segundo ? s2 : s1;
    if (!segundo && l.quedan(4)) {  // inn: h 1 (read as the second text), h 2, s NPC
        l.h();
        e.s[1] = l.s();
    }
    l.error = false;
    return true;
}
// S_PetCtrlMenu: c 0x0c, h ?, d 0 entra / 1 sale, d mascota y, si entra: h mapa, h 0, h x, h y,
// s name. With another first byte it is S_CharReset (same number), which is ignored.
bool mascota(Lector& l, Evento& e) {
    const u8 sub = l.c();
    if (sub >= 1 && sub <= 3) {
        // S_CharReset (same opcode): 1 h hp, h mp, c ac, c max level; 2 c level, c max, h hp,
        // h mp, h ac, 6 × c atributo; 3 c puntos de elixir.
        e.tipo = Ev::REINICIO;
        e.v[RE_TIPO] = sub;
        if (sub == 1) {
            e.v[RE_HP] = l.vida();
            e.v[RE_MP] = l.vida();
            e.v[RE_AC] = l.c();
            e.v[RE_MAX] = l.c();
            e.v[RE_NIVEL] = 1;
        } else if (sub == 2) {
            e.v[RE_NIVEL] = l.c();
            e.v[RE_MAX] = l.c();
            e.v[RE_HP] = l.vida();
            e.v[RE_MP] = l.vida();
            e.v[RE_AC] = l.h();
            for (int i = 0; i < 6; ++i) e.v[RE_FUE + i] = l.c();
        } else {
            e.v[RE_PUNTOS] = l.c();
        }
        return true;
    }
    if (sub == 0x3c && l.perfil.texto_big5) {  // 3.80C S_CharSynAck emblem sync: d object, d emblem id
        e.tipo = Ev::CLAN_EMBLEMA_OBJETO;
        e.id = l.d();
        e.v[0] = static_cast<i32>(l.d());
        return true;
    }
    if (sub != 0x0c) {
        e.tipo = Ev::IGNORADO;
        return true;
    }
    e.tipo = Ev::MASCOTA;
    l.h();
    e.v[MA_AGREGAR] = l.d() == 0;
    e.id = l.d();
    if (e.v[MA_AGREGAR]) {
        l.h();
        l.h();
        l.h();
        l.h();
        e.s[0] = l.s();
    }
    return true;
}
// S_SelectTarget: d mascota, c 0, c 0, c 2
bool elegir_objetivo_mascota(Lector& l, Evento& e) { e.tipo = Ev::ELEGIR_OBJETIVO_MASCOTA; e.id = l.d(); return true; }
// S_TrueTarget: d target, d who marked it, s message
bool marca_objetivo(Lector& l, Evento& e) {
    e.tipo = Ev::MARCA_OBJETIVO;
    e.id = l.d();
    l.d();
    e.s[0] = l.s();
    return true;
}
// S_Bookmarks: s name, h map, d id (+ h x, h y in L1J-JP; in l1j-en/s3ep1 it ends after the id).
// One per bookmark; all at login.
bool marcador(Lector& l, Evento& e) {
    e.tipo = Ev::MARCADOR;
    e.s[0] = l.s();
    e.v[MK_MAPA] = l.h();
    e.id = l.d();
    if (l.quedan(4)) {
        e.v[MK_X] = l.h();
        e.v[MK_Y] = l.h();
    }
    return true;
}
// S_Teleport: c 0, c 0x40, d personaje
bool teletransporte(Lector& l, Evento& e) {
    e.tipo = Ev::TELETRANSPORTE;
    l.c();
    l.c();
    e.id = l.d();
    return true;
}
// S_SkillIconShield: h segundos, c tipo (5 Shield, 3 Shadow Armor, 7 Earth Bless, 10 Iron Skin,
// 6 Earth Skin)
bool icono_escudo(Lector& l, Evento& e) {
    e.tipo = Ev::ICONO_EFECTO;
    e.v[IE_CLASE] = IE_ESCUDO;
    e.v[IE_SEG] = l.h();
    e.v[IE_TIPO] = l.c();
    return true;
}
// S_Strup: h seconds (0 = ended), c STR, c weight (/240), c type, d 0. S_Dexup: same without the
// weight. Type 5 Enchant Mighty/Dexterity, 2 Dress Mighty/Dexterity, and potions (others).
bool fuerza_destreza(Lector& l, Evento& e) {
    e.tipo = Ev::ICONO_EFECTO;
    e.v[IE_CLASE] = e.origen == Srv::STRUP ? IE_FUERZA : IE_DESTREZA;
    e.v[IE_SEG] = l.h();
    l.c();
    if (e.origen == Srv::STRUP) l.c();
    e.v[IE_TIPO] = l.c();
    return true;
}
// S_PinkName: d id, d seconds (180 when attacking another player; 0 = ended).
bool nombre_rosa(Lector& l, Evento& e) { e.tipo = Ev::NOMBRE_ROSA; e.id = l.d(); e.v[0] = static_cast<i32>(l.d()); return true; }
// S_Liquor: d id, c type (1 drunk: screen sways; 8 third accelerator, 600 s; 0 ended).
bool licor(Lector& l, Evento& e) { e.tipo = Ev::LICOR; e.id = l.d(); e.v[0] = l.c(); return true; }
// S_SkillIconBlessOfEva: d id, h seconds (breathe underwater).
bool bendicion_eva(Lector& l, Evento& e) {
    e.tipo = Ev::ICONO_EFECTO;
    e.v[IE_CLASE] = IE_EVA;
    e.v[IE_TIPO] = 0;
    e.id = l.d();
    e.v[IE_SEG] = l.h();
    return true;
}
// S_Ability: c type (1 teleport control ring, 5 summon control), c slot.
bool anillo(Lector& l, Evento& e) { e.tipo = Ev::ANILLO; e.v[0] = l.c(); e.v[1] = l.c(); return true; }
// S_Sound: c repetir, h sonido (sound/<n>.wav).
bool sonido(Lector& l, Evento& e) { e.tipo = Ev::SONIDO; l.c(); e.v[0] = l.h(); return true; }
// UTF-16LE text terminated with 0 0 (mail) into the arena, in ASCII: the rest becomes '?'.
std::string_view texto_utf16(Lector& l) {
    char buf[1024];
    size_t n = 0;
    while (l.quedan(2)) {
        const u16 c = l.h();
        if (c == 0) break;
        if (n < sizeof buf) buf[n++] = c == '\r' ? ' ' : c < 0x80 ? static_cast<char>(c) : '?';
    }
    return l.arena->copiar({buf, n});
}
// S_BoardRead: d thread, s author, s title, s date, s text.
bool tablon_leer(Lector& l, Evento& e) {
    e.tipo = Ev::TABLON_LEER;
    e.id = l.d();
    const std::string_view autor = l.s(), titulo = l.s(), fecha = l.s();
    e.s[1] = l.s();
    char buf[256];
    const int m = std::snprintf(buf, sizeof buf, "%.*s  %.*s  %.*s", static_cast<int>(autor.size()), autor.data(),
                                static_cast<int>(fecha.size()), fecha.data(), static_cast<int>(titulo.size()), titulo.data());
    e.s[0] = l.arena->copiar({buf, static_cast<size_t>(std::clamp(m, 0, static_cast<int>(sizeof buf) - 1))});
    return true;
}
// S_Mail (except lists, in decodificar): c type and by type: 0x10–0x12 d letter + text
// UTF-16; 0x20/0x21 c delivered; 0x30–0x32 and 0x40 d letter, c 1; 0x50 d letter, c own copy, s
// sender, UTF-16 subject.
bool correo(Lector& l, Evento& e) {
    e.tipo = Ev::CORREO;
    const int t = l.c();
    e.v[CO_TIPO] = t;
    if (t >= 0x10 && t <= 0x12) {
        e.id = l.d();
        e.s[1] = texto_utf16(l);
    } else if (t == 0x20 || t == 0x21) {
        e.v[CO_OK] = l.quedan(1) ? l.c() : 0;  // l1j-en sends the type only, and only when the mailbox is full
    } else if ((t >= 0x30 && t <= 0x32) || t == 0x40 || t == 0x41) {
        e.id = l.d();
    } else if (t == 0x50) {
        e.id = l.d();
        e.v[CO_ENVIADA] = l.c();
        e.s[0] = l.s();
        e.s[1] = texto_utf16(l);
    } else {
        e.tipo = Ev::IGNORADO;
    }
    return true;
}
// S_HpMeter: d id, c HP in % (0xFF = hide the bar). In L1J-JP it is sent only for the party and
// pets; the others' % arrives in S_CharPack.
bool hp_objeto(Lector& l, Evento& e) { e.tipo = Ev::HP_OBJETO; e.id = l.d(); e.v[0] = l.c(); return true; }

// Item of S_InvList and S_AddItem: d id, h catalyst, c use, c charges, h inventory gfx,
// c blessing (0 blessed, 1 normal, 2 cursed, 3 unidentified; +128 sealed), d count, c identified, s visible name,
// c n + n attribute bytes, c 10, d 0, d 0, h 0.
// c n + n attribute bytes (L1ItemInstance.getStatusBytes; 0 if unidentified), into the arena.
std::string_view atributos_item(Lector& l) {
    const Bytes b = l.tomar(l.c());
    return l.arena->copiar({reinterpret_cast<const char*>(b.data()), b.size()});
}
bool leer_item(Lector& l, Evento& e) {
    e.tipo = Ev::ITEM;
    e.id = l.d();
    l.saltar(l.perfil.bytes_catalizador_item);
    e.v[IT_USO] = l.c();
    e.v[IT_CARGAS] = l.c();
    e.v[IT_GFX] = l.h();
    e.v[IT_BENDICION] = l.c();
    e.v[IT_CANTIDAD] = static_cast<i32>(l.d());
    e.v[IT_IDENTIFICADO] = l.c();
    e.s[0] = l.s();
    e.s[1] = atributos_item(l);
    l.saltar(l.perfil.bytes_cola_item);
    return true;
}
bool item_nombre(Lector& l, Evento& e) { e.tipo = Ev::ITEM_NOMBRE; e.id = l.d(); e.s[0] = l.s(); return true; }
// S_ItemAmount / S_ItemStatus: d id, s name, d count, c n + n attribute bytes
bool item_cantidad(Lector& l, Evento& e) {
    e.tipo = Ev::ITEM_CANTIDAD;
    e.id = l.d();
    e.s[0] = l.s();
    e.v[IT_CANTIDAD] = static_cast<i32>(l.d());
    e.s[1] = atributos_item(l);
    return true;
}
// S_IdentifyDesc (when using an identify scroll): h item desc and then the same as
// S_ServerMessage (h message 134–138, c n, n texts: name, damage or defense, weight...).
bool identificado(Lector& l, Evento& e) {
    l.h();
    return mensaje(l, e);
}
// S_Invis: d id (our own character), c 1 invisible / 0 visible. Others get an S_RemoveObject.
bool invisible(Lector& l, Evento& e) { e.tipo = Ev::INVISIBLE; e.id = l.d(); e.v[0] = l.c(); return true; }
// S_Resurrection: d who revives, c type, d who revived it, d class. Goes to them and those who see them.
bool resucitar(Lector& l, Evento& e) { e.tipo = Ev::RESUCITAR; e.id = l.d(); return true; }
bool item_quitar(Lector& l, Evento& e) { e.tipo = Ev::ITEM_QUITAR; e.id = l.d(); return true; }
bool item_bendicion(Lector& l, Evento& e) { e.tipo = Ev::ITEM_BENDICION; e.id = l.d(); e.v[IT_BENDICION] = l.c(); return true; }

// S_HouseMap: d board, d house.
bool casa_mapa(Lector& l, Evento& e) { e.tipo = Ev::CASA_MAPA; e.id = l.d(); e.v[0] = static_cast<i32>(l.d()); return true; }
// S_UseMap: d object objid, d map number (1..18; the original client reads it as a byte).
bool usar_mapa(Lector& l, Evento& e) { e.tipo = Ev::USAR_MAPA; e.id = l.d(); e.v[0] = static_cast<i32>(l.d()); return true; }
// S_War: c type, s clan 1, s clan 2.
bool guerra(Lector& l, Evento& e) {
    e.tipo = Ev::GUERRA;
    e.v[GU_TIPO] = l.c();
    e.s[0] = l.s();
    e.s[1] = l.s();
    return true;
}
// S_CastleMaster: c castle (0 = no longer), d character.
bool senor_castillo(Lector& l, Evento& e) {
    e.tipo = Ev::SENOR_CASTILLO;
    e.v[0] = l.c();
    e.id = l.d();
    return true;
}
// S_TaxRate: d character, c min (10), c max (50). S_Deposit: d character. S_Drawal: d
// personaje, d fondos del castillo.
bool fondos_castillo(Lector& l, Evento& e) {
    e.tipo = Ev::CASTILLO_FONDOS;
    e.id = l.d();
    if (e.origen == Srv::TAXRATE) {
        e.v[CF_TIPO] = CF_TASA;
        e.v[CF_A] = l.c();
        e.v[CF_B] = l.c();
    } else if (e.origen == Srv::DRAWAL) {
        e.v[CF_TIPO] = CF_RETIRAR;
        e.v[CF_B] = static_cast<i32>(l.d());
    } else {
        e.v[CF_TIPO] = CF_DEPOSITAR;
    }
    return true;
}

constexpr Decodificador TABLA[] = {
    ignorar,     // DESCONOCIDO
    ignorar,     // INITPACKET (handled by the network thread)
    version, login, noticias, cantidad, personaje, personaje, crear, borrado, entrar, desconexion,
    estado, mapa, poner, mover, quitar, direccion, luz, hora, clima, mensaje, hp, mp,
    chat,        // NORMALCHAT
    chat,        // GLOBALCHAT
    visual,
    teletransporte,  // TELEPORT
    accion,
    sp_mr,
    defensa,     // OWNCHARATTRDEF
    titulo,      // CHARTITLE
    experiencia, // EXP
    legal,       // LAWFUL
    chat,        // WHISPERCHAT
    chat,        // NPCSHOUT
    atributos,   // OWNCHARSTATUS2
    caja,        // PACKETBOX
    mensaje,     // BLUEMESSAGE
    ataque,      // ATTACKPACKET
    hp_objeto,   // HPMETER
    ignorar,     // INVLIST (several events: see decodificar)
    leer_item,   // ADDITEM
    item_quitar, // DELETEINVENTORYITEM
    item_nombre, // ITEMNAME
    item_cantidad,  // ITEMAMOUNT / ITEMSTATUS
    item_bendicion, // ITEMCOLOR
    hechizos,       // ADDSKILL
    hechizos,       // DELSKILL
    efecto_objeto,  // SKILLSOUNDGFX
    efecto_celda,   // EFFECTLOCATION
    velocidad,      // SKILLHASTE
    velocidad,      // SKILLBRAVE
    icono_escudo,   // SKILLICONSHIELD
    ignorar,        // RANGESKILLS (several events: see decodificar)
    forma,          // POLY
    html,           // SHOWHTML
    ignorar,        // SHOWSHOPBUYLIST (several events: see decodificar)
    ignorar,        // SHOWSHOPSELLLIST
    ignorar,        // SHOWRETRIEVELIST
    pregunta,       // YES_NO
    intercambio_abrir,  // TRADE
    intercambio_item,   // TRADEADDITEM
    intercambio_fin,    // TRADESTATUS
    emblema,        // EMBLEM
    magia_en_venta, // SKILLBUY
    puerta,         // DOOR
    paralisis,      // PARALYSIS
    veneno,         // POISON
    ceguera,        // CURSEBLIND
    pedir_cantidad, // INPUTAMOUNT
    mascota,        // PETCTRL
    elegir_objetivo_mascota,  // SELECTTARGET
    marca_objetivo, // TRUETARGET
    marcador,       // BOOKMARKS
    ignorar,        // SELECTLIST: several events (decodificar)
    identificado,   // IDENTIFYDESC
    invisible,      // INVIS
    resucitar,      // RESURRECTION
    fuerza_destreza,  // STRUP
    fuerza_destreza,  // DEXUP
    nombre_rosa,    // PINKNAME
    licor,          // LIQUOR
    bendicion_eva,  // BLESSOFEVA
    anillo,         // ABILITY
    sonido,         // SOUND
    ignorar,        // PRIVATESHOPLIST (several events: see decodificar)
    ignorar,        // BOARD (several events: see decodificar)
    tablon_leer,    // BOARDREAD
    correo,         // MAIL (the lists, in decodificar)
    ignorar,        // HOUSELIST (several events: see decodificar)
    casa_mapa,      // HOUSEMAP
    guerra,         // WAR
    senor_castillo, // CASTLEMASTER
    fondos_castillo,  // TAXRATE
    fondos_castillo,  // DEPOSIT
    fondos_castillo,  // DRAWAL
    usar_mapa,      // USEMAP
    mensaje,        // REDMESSAGE
    ignorar,        // CLANNAME
    ignorar,        // CLANATTENTION
    cambio_nombre,  // CHANGENAME
    tiempo_guerra,  // WARTIME
};
static_assert(sizeof(TABLA) / sizeof(TABLA[0]) == static_cast<size_t>(Srv::CANTIDAD));

}  // namespace

bool decodificar(Bytes cuerpo, const TablaOpcodes& tabla, Arena& arena, std::vector<Evento>& salida) {
    if (cuerpo.empty()) return false;
    Evento e{};
    e.origen = tabla.srv(cuerpo[0]);
    e.extra = cuerpo[0];
    Lector l;
    l.datos = cuerpo.subspan(1);
    l.arena = &arena;
    l.perfil = tabla.perfil;
    if (e.origen == Srv::PETCTRL && cuerpo.size() > 1 && cuerpo[1] == 42) {
        // S_BookmarkLoad (same opcode as S_CharReset, subtype 42): on entry, all bookmarks.
        // c 42, c 105, c 0, c 2, 104 × c (indices or 0xff), c 100, c 0, c n, c 0; and n × (h x, h y, s name,
        // h map, d id). One event per bookmark, like S_Bookmarks.
        l.c();
        for (int i = 0; i < 3 + l.perfil.marcadores_ranuras + 2; ++i) l.c();
        const int n = l.c();
        l.c();
        for (int i = 0; i < n && !l.error; ++i) {
            Evento m = e;
            m.tipo = Ev::MARCADOR;
            m.v[MK_X] = l.h();
            m.v[MK_Y] = l.h();
            m.s[0] = l.s();
            m.v[MK_MAPA] = l.h();
            m.id = l.d();
            if (!l.error) salida.push_back(m);
        }
        return !l.error;
    }
    if (e.origen == Srv::INVLIST) {
        // S_InvList: c n + n items. Empties the inventory and refills it.
        int n = l.c();
        Evento vaciar = e;
        vaciar.tipo = Ev::INVENTARIO_VACIAR;
        salida.push_back(vaciar);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento it = e;
            leer_item(l, it);
            if (!l.error) salida.push_back(it);
        }
        return !l.error;
    }
    if (e.origen == Srv::SELECTLIST) {
        // S_FixWeaponList: d price per point (200), h n, n × (d weapon, c damage). A shop list
        // (of the NPC spoken to) with the damaged weapons.
        Evento lista = e;
        lista.tipo = Ev::LISTA_TIENDA;
        const u32 precio = l.d();
        const int n = l.h();
        lista.v[LT_TIPO] = LISTA_REPARAR;
        lista.v[LT_CANTIDAD] = n;
        if (l.error) return false;
        salida.push_back(lista);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento it = e;
            it.tipo = Ev::ITEM_TIENDA;
            it.id = l.d();
            it.v[IT_CANTIDAD] = l.c();
            it.v[TI_PRECIO] = static_cast<i32>(precio * static_cast<u32>(it.v[IT_CANTIDAD]));
            if (!l.error) salida.push_back(it);
        }
        return !l.error;
    }
    if (e.origen == Srv::SHOWSHOPBUYLIST || e.origen == Srv::SHOWSHOPSELLLIST || e.origen == Srv::SHOWRETRIEVELIST) {
        // Shop and warehouse lists: one LISTA_TIENDA and one ITEM_TIENDA per item.
        //  - S_ShopSellList (what the NPC sells): d npc, h n, n × (d index, h gfx, d price, s name,
        //    c length + attributes), h currency;
        //  - S_ShopBuyList (what it buys): d npc, h n, n × (d item id, d price), h currency;
        //  - S_RetrieveList (warehouse): d npc, h n, c 3, n × (d id, c 0, h gfx, c blessing, d count,
        //    c identified, s name), d 30 (price per item) ...
        Evento lista = e;
        lista.tipo = Ev::LISTA_TIENDA;
        lista.id = l.d();
        int n = l.h();
        lista.v[LT_TIPO] = e.origen == Srv::SHOWSHOPBUYLIST ? LISTA_COMPRA
                           : e.origen == Srv::SHOWSHOPSELLLIST ? LISTA_VENTA : LISTA_RETIRO;
        lista.v[LT_CANTIDAD] = n;
        // Warehouse: c 3; a pet's inventory (S_PetInventory, same item format): c 0x0b.
        if (e.origen == Srv::SHOWRETRIEVELIST) {
            lista.v[LT_ALMACEN] = l.c();
            if (lista.v[LT_ALMACEN] == 0x0b) lista.v[LT_TIPO] = LISTA_MASCOTA;
        }
        if (l.error) return false;
        salida.push_back(lista);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento it = e;
            it.tipo = Ev::ITEM_TIENDA;
            it.id = l.d();
            it.v[IT_CANTIDAD] = 1;
            if (e.origen == Srv::SHOWSHOPBUYLIST) {
                it.v[IT_GFX] = l.h();
                it.v[TI_PRECIO] = static_cast<i32>(l.d());
                it.v[IT_BENDICION] = 1;  // the shop does not send it: normal (0 would be blessed)
                it.s[0] = l.s();
                it.s[1] = atributos_item(l);  // the status bytes: the tooltip property lines
            } else if (e.origen == Srv::SHOWSHOPSELLLIST) {
                it.v[TI_PRECIO] = static_cast<i32>(l.d());
            } else {
                l.c();
                it.v[IT_GFX] = l.h();
                it.v[IT_BENDICION] = l.c();
                it.v[IT_CANTIDAD] = static_cast<i32>(l.d());
                it.v[IT_IDENTIFICADO] = l.c();
                it.s[0] = l.s();
            }
            if (!l.error) salida.push_back(it);
        }
        return !l.error;
    }
    if (e.origen == Srv::PACKETBOX && l.quedan(1) &&
        (l.datos[0] == 104 || l.datos[0] == 105 || l.datos[0] == 106 || l.datos[0] == 110 || (l.datos[0] >= 17 && l.datos[0] <= 19))) {
        // Party (S_Party) and blocked-list S_PacketBox, with several events:
        //  - 104: c n, the leader (d id, s name, c hp, d map, h x, h y) and n more members, c 0;
        //  - 105: a new member (d id, s name, d map, h x, h y);
        //  - 106: new leader (d id, h 0) followed by a 110 (the server does not cut the switch);
        //  - 110: c n, n × (d id, d map, h x, h y), c 0: positions, which the client does not use;
        //  - 17: c n, n × s (the blocked list); 18 / 19: s added / removed.
        const int sub = l.c();
        auto miembro = [&](bool con_hp, bool lider) {
            Evento m = e;
            m.tipo = Ev::GRUPO;
            m.v[GR_TIPO] = GR_MIEMBRO;
            m.id = l.d();
            m.s[0] = l.s();
            m.v[GR_HP] = con_hp ? l.c() : 0xFF;
            m.v[GR_LIDER] = lider;
            l.d();
            l.h();
            l.h();
            if (!l.error) salida.push_back(m);
        };
        if (sub == 104) {
            const int n = l.c();
            Evento v = e;
            v.tipo = Ev::GRUPO;
            v.v[GR_TIPO] = GR_VACIAR;
            salida.push_back(v);
            for (int i = 0; i <= n && !l.error; ++i) miembro(true, i == 0);
        } else if (sub == 105) {
            miembro(false, false);
        } else if (sub == 106) {
            Evento m = e;
            m.tipo = Ev::GRUPO;
            m.v[GR_TIPO] = GR_LIDER_NUEVO;
            m.id = l.d();
            salida.push_back(m);
        } else if (sub == 17) {
            const int n = l.c();
            for (int i = 0; i < n && !l.error; ++i) {
                Evento b = e;
                b.tipo = Ev::BLOQUEADO;
                b.v[0] = 1;
                b.s[0] = l.s();
                if (!l.error) salida.push_back(b);
            }
        } else if (sub == 18 || sub == 19) {
            Evento b = e;
            b.tipo = Ev::BLOQUEADO;
            b.v[0] = sub == 18;
            b.s[0] = l.s();
            salida.push_back(b);
        }
        l.error = false;  // 110 and the rest of 106: unused positions
        return true;
    }
    if (e.origen == Srv::BOARD) {
        // S_Board: c 0, d board, d number (0x7FFFFFFF on the first page, which also brings c 0,
        // h 300: the write cost), c n, n × (d thread, s author, s date, s title).
        l.c();
        Evento cab = e;
        cab.tipo = Ev::TABLON;
        cab.id = l.d();
        const u32 numero = l.d();
        const int n = l.c();
        if (numero == 0x7FFFFFFF) {
            l.c();
            l.h();
        }
        if (l.error) return false;
        salida.push_back(cab);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento t = e;
            t.tipo = Ev::TABLON_TEMA;
            t.id = l.d();
            const std::string_view autor = l.s(), fecha = l.s();
            t.s[1] = l.s();
            char buf[160];
            const int m = std::snprintf(buf, sizeof buf, "%.*s  %.*s", static_cast<int>(autor.size()), autor.data(),
                                        static_cast<int>(fecha.size()), fecha.data());
            t.s[0] = arena.copiar({buf, static_cast<size_t>(std::clamp(m, 0, static_cast<int>(sizeof buf) - 1))});
            if (!l.error) salida.push_back(t);
        }
        return true;
    }
    if (e.origen == Srv::HOUSELIST) {
        // S_HouseList: d board, h n, n × (d house, s name, h area, c month, c day, d price).
        Evento cab = e;
        cab.tipo = Ev::CASAS;
        cab.id = l.d();
        const int n = l.h();
        if (l.error) return false;
        salida.push_back(cab);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento c = e;
            c.tipo = Ev::CASA;
            c.id = l.d();
            c.s[0] = l.s();
            c.v[CS_AREA] = l.h();
            c.v[CS_MES] = l.c();
            c.v[CS_DIA] = l.c();
            c.v[CS_PRECIO] = static_cast<i32>(l.d());
            if (!l.error) salida.push_back(c);
        }
        return !l.error;
    }
    if (e.origen == Srv::MAIL && l.quedan(1) && l.datos[0] <= 2) {
        // S_Mail list (type 0 normal, 1 clan, 2 saved): c type, h n, n × (d letter, c read,
        // d date, c 1 if one sent it, s the other party, subject in UTF-16 terminated with 0 0).
        Evento cab = e;
        cab.tipo = Ev::CORREO;
        cab.v[CO_TIPO] = l.c();
        const int n = l.h();
        if (l.error) return false;
        salida.push_back(cab);
        for (int i = 0; i < n && !l.error; ++i) {
            Evento c = cab;
            c.v[CO_LISTA] = 1;
            c.id = l.d();
            c.v[CO_LEIDA] = l.c();
            if (l.perfil.correo_ymd) {
                // aa mm dd bytes -> seconds at 12:00 UTC of that day (the list shows the date only)
                int y = 2000 + l.c();
                const int mo = l.c(), d = l.c();
                if (mo <= 2) --y;  // days_from_civil: the year starts in March
                const int era = y / 400, yoe = y - era * 400;
                const int doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
                const int days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
                c.v[CO_FECHA] = days * 86400 + 43200;
            } else {
                c.v[CO_FECHA] = static_cast<i32>(l.d());
                c.v[CO_ENVIADA] = l.c();
            }
            c.s[0] = l.s();
            c.s[1] = texto_utf16(l);
            if (!l.error) salida.push_back(c);
        }
        return true;
    }
    if (e.origen == Srv::PRIVATESHOPLIST) {
        // S_PrivateShop: c type, d seller, h n. Type 0 (sell): n × (c order, c blessing, h gfx,
        // d count, d price, s name, c 0). Type 1 (buy): for each own item it serves,
        // c order, d own item, d count, d price.
        Evento cab = e;
        cab.tipo = Ev::TIENDA;
        cab.v[TP_TIPO] = l.c();
        cab.id = l.d();
        const int n = l.h();
        if (l.error) return false;
        salida.push_back(cab);
        for (int i = 0; l.quedan(1) && !l.error && (cab.v[TP_TIPO] == 1 || i < n); ++i) {
            Evento li = e;
            li.tipo = Ev::TIENDA_LINEA;
            li.id = cab.id;
            li.v[TP_ORDEN] = l.c();
            if (cab.v[TP_TIPO] == 0) {
                li.v[TP_BENDICION] = l.c();
                li.v[TP_GFX] = l.h();
                li.v[TP_CANTIDAD] = static_cast<i32>(l.d());
                li.v[TP_PRECIO] = static_cast<i32>(l.d());
                li.s[0] = l.s();
                l.c();
            } else {
                li.v[TP_ITEM] = static_cast<i32>(l.d());
                li.v[TP_CANTIDAD] = static_cast<i32>(l.d());
                li.v[TP_PRECIO] = static_cast<i32>(l.d());
            }
            if (!l.error) salida.push_back(li);
        }
        return true;
    }
    if (e.origen == Srv::RANGESKILLS) {
        // S_RangeSkill: c action, d caster, h x, h y, c direction, d sequence, h graphic, c type,
        // h 0, h n, n × (d target, c mark). The caster performs the action. The graphic: with type 0
        // (area around the caster: Tornado, Fire Storm, Blizzard, Freezing Blizzard) a single
        // time, over the caster (the sprite already carries the 4 tornadoes, or the blizzard that
        // covers the screen); otherwise over each target.
        Evento acc = e;
        acc.tipo = Ev::ACCION_OBJETO;
        acc.v[0] = l.c();
        acc.id = l.d();
        const int cx = l.h(), cy = l.h();
        Evento dir = e;
        dir.tipo = Ev::CAMBIAR_DIRECCION;
        dir.id = acc.id;
        dir.v[0] = l.c() & 7;
        l.d();
        int gfx = l.h();
        const int tipo = l.c();
        l.h();
        int n = l.h();
        if (l.error) return false;
        salida.push_back(dir);
        salida.push_back(acc);
        if (tipo == 0) {
            Evento ef = e;
            ef.tipo = Ev::EFECTO;
            ef.id = acc.id;
            ef.v[EF_GFX] = gfx;
            ef.v[EF_X] = cx;
            ef.v[EF_Y] = cy;
            ef.v[EF_AREA] = 1;
            salida.push_back(ef);
            l.saltar(static_cast<size_t>(n) * 5);
            return !l.error;
        }
        for (int i = 0; i < n && !l.error; ++i) {
            Evento ef = e;
            ef.tipo = Ev::EFECTO;
            ef.id = l.d();
            ef.v[EF_GFX] = gfx;
            l.c();
            if (!l.error) salida.push_back(ef);
        }
        return !l.error;
    }
    bool ok = TABLA[static_cast<int>(e.origen)](l, e) && !l.error;
    if (ok && e.tipo != Ev::IGNORADO) salida.push_back(e);
    return ok;
}

}  // namespace lin
