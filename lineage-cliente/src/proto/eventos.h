// Events: each server packet is converted into a fixed-size POD Event applied in a batch
// at frame start. Texts are views into the frame arena (valid until its reset).
#pragma once
#include <string_view>
#include <vector>
#include "core/arena.h"
#include "proto/opcodes.h"

namespace lin {

enum class Ev : u8 {
    DESCONECTADO,
    VERSION_SERVIDOR, RESULTADO_LOGIN, NOTICIAS, CANTIDAD_PERSONAJES, PERSONAJE, RESULTADO_CREAR,
    PERSONAJE_NUEVO, PERSONAJE_BORRADO, ENTRAR_JUEGO,
    ESTADO_PROPIO, MAPA, PONER_OBJETO, MOVER_OBJETO, QUITAR_OBJETO, CAMBIAR_DIRECCION, LUZ,
    HORA_JUEGO, CLIMA, HP, MP, MENSAJE_SERVIDOR, CHAT, ACCION_OBJETO, CAMBIO_VISUAL,
    EXPERIENCIA, LEGAL, SP_MR, DEFENSA, ATRIBUTOS, PESO, COMIDA, ATAQUE, HP_OBJETO,
    INVENTARIO_VACIAR, ITEM, ITEM_QUITAR, ITEM_NOMBRE, ITEM_CANTIDAD, ITEM_BENDICION,
    HECHIZOS, EFECTO, VELOCIDAD, ICONO_EFECTO, CAMBIO_FORMA, HTML, TELETRANSPORTE, LISTA_TIENDA, ITEM_TIENDA,
    PREGUNTA, INTERCAMBIO_ABRIR, INTERCAMBIO_ITEM, INTERCAMBIO_FIN, TITULO, EMBLEMA, MAGIA_EN_VENTA,
    PUERTA, PARALISIS, VENENO, CEGUERA, PEDIR_CANTIDAD, MASCOTA, ELEGIR_OBJETIVO_MASCOTA, MARCA_OBJETIVO,
    MARCADOR, INVISIBLE, RESUCITAR, NOMBRE_ROSA, LICOR, ANILLO, REINICIO, GRUPO, BLOQUEADO, SONIDO, TIENDA, TIENDA_LINEA, TABLON, TABLON_TEMA, TABLON_LEER, CORREO,
    CASAS, CASA, CASA_MAPA, GUERRA, ASEDIO, SENOR_CASTILLO, CASTILLO_FONDOS, FECHA_ASEDIO,
    USAR_MAPA, CLAN_EMBLEMA_OBJETO,
    DUELO, VOLVER_PERSONAJES,  // S_PacketBox 5 (id = the opponent) and 42
    CAMBIO_NOMBRE,             // S_ChangeName: id = object, s[0] = the new name
    COCINA,                    // S_PacketBox 52 (COOK_WINDOW): v[0] = sub (1 = open), v[1] = cookbook stage - 1
    PESCA_PICADA,              // S_PacketBox 55 (FISHING): our own bobber shows a bite
    IGNORADO,
};

// Indices in Evento::v by type (documented next to each packet in decodificar.cpp).
struct Evento {
    Ev tipo;
    Srv origen;
    u16 extra;
    u32 id;
    i32 v[16];
    std::string_view s[2];
};
static_assert(sizeof(Evento) <= 112, "Evento must stay small and POD");

// Fields of PERSONAJE / PERSONAJE_NUEVO (character list).
enum : int { PJ_CLASE, PJ_SEXO, PJ_LEGAL, PJ_HP, PJ_MP, PJ_CA, PJ_NIVEL, PJ_FUE, PJ_DES, PJ_CON, PJ_SAB, PJ_CAR, PJ_INT, PJ_GM };
// Campos de PONER_OBJETO.
// OB_CANTIDAD: the "exp" field of S_CharPack, which for ground items (S_DropItem) is the count.
// OB_CLAN: clan id (0 = no clan; used to request its emblem).
// OB_RANGO: clan rank (high nibble of the byte after the owner string; 4 = prince, 0xb = no clan).
// OB_NIVEL: the monster level (0 for characters).
// OB_MASCOTA: 1 if it carries the owner's name (S_PetPack, S_SummonPack): a pet or a
// player's summon. Our own character and an NPC leave it empty.
enum : int { OB_X, OB_Y, OB_GFX, OB_ESTADO, OB_DIR, OB_LUZ, OB_VEL, OB_LEGAL, OB_FLAGS, OB_HP, OB_CANTIDAD, OB_CLAN, OB_NIVEL,
             OB_MASCOTA, OB_RANGO };
// Fields of ESTADO_PROPIO.
enum : int { EP_NIVEL, EP_EXP, EP_FUE, EP_INT, EP_SAB, EP_DES, EP_CON, EP_CAR, EP_HP, EP_HPMAX, EP_MP, EP_MPMAX,
             EP_CA, EP_COMIDA, EP_PESO, EP_LEGAL };
// Fields of DEFENSA (S_OwnCharAttrDef): AC and elemental resistances.
enum : int { DF_CA, DF_FUEGO, DF_AGUA, DF_VIENTO, DF_TIERRA };
// Fields of MENSAJE_SERVIDOR: id in string-e.tbl, argument count (s[0], s[1]) and whether it is
// a blue message (S_BlueMessage, same format).
enum : int { MS_ID, MS_NARGS, MS_AZUL };
// Fields of ITEM (id = item id, s[0] = visible name, with "$N" and suffixes such as " ($9)").
// ITEM_CANTIDAD uses IT_CANTIDAD and s[0]; ITEM_BENDICION uses IT_BENDICION.
// ITEM and ITEM_CANTIDAD: s[0] the name, s[1] the attribute bytes (empty if unidentified).
enum : int { IT_USO, IT_CARGAS, IT_GFX, IT_BENDICION, IT_CANTIDAD, IT_IDENTIFICADO };
// Fields of ATAQUE (id = attacker): target, attacker action, hit/miss and its direction.
// Attack spells (S_UseAttackSkill) and arrows (S_UseArrowSkill) also carry the projectile
// graphic (AT_GFX, 0 if none) and the source and destination cells.
enum : int { AT_OBJETIVO, AT_ACCION, AT_GOLPE, AT_DIR, AT_GFX, AT_X0, AT_Y0, AT_X1, AT_Y1 };
// HECHIZOS (S_AddSkill / S_DelSkill): HZ_AGREGAR (1) or remove (0) and, from HZ_FILAS, the
// FILAS_HECHIZOS bit rows packed 4 bytes per integer (row r, bit c = spell r*8+c+1).
constexpr int FILAS_HECHIZOS = 28;
enum : int { HZ_AGREGAR, HZ_FILAS };
// EFECTO (S_SkillSound, S_EffectLocation, S_RangeSkill): graphic over an object (id) or at a
// cell (id = 0).
// EF_AREA: graphic of an area spell around the caster (S_RangeSkill type 0), at their cell
// (EF_X, EF_Y); the client distributes it by spell (dibujar_area in hechizos_ui.cpp).
enum : int { EF_GFX, EF_X, EF_Y, EF_AREA };
// VELOCIDAD (S_SkillHaste / S_SkillBrave; id = object): class (VE_HASTE or VE_BRAVE), type
// (haste: 0 normal, 1 fast, 2 slow; brave: 0 none, 1 potion, 3 elf waffle, 4 fast walk,
// 6 bloodlust) and duration in seconds (0 in what is sent to others).
enum : int { VE_CLASE, VE_TIPO, VE_SEG };
enum : int { VE_HASTE, VE_BRAVE };
// ICONO_EFECTO (S_SkillIconShield, S_SkillIconAura, S_SkillIconGFX): class, type and seconds
// (0 = expired).
// IE_CONTEXTO (S_PacketBox icon subtypes that need our own sprite or class to pick the slot, see
// icono_de_caja in mundo.h): IE_TIPO = subtype (21, 35, 36, 56, 59, 74, 75), IE_SEG = seconds,
// IE_EXTRA... = the extra bytes (21: b0..b3; 56: the second h; 75: n).
enum : int { IE_CLASE, IE_TIPO, IE_SEG, IE_EXTRA };
// GRUPO (S_PacketBox 104–110): GR_TIPO, GR_VACIAR (whole list arrives), GR_MIEMBRO (e.id, s[0]
// name, GR_HP in % or 0xFF, GR_LIDER), GR_LIDER_NUEVO (e.id). BLOQUEADO (S_PacketBox 17–19): s[0]
// the name, v[0] 1 added / 0 removed. SONIDO (S_Sound): v[0] the sound.
enum : int { GR_TIPO, GR_HP, GR_LIDER };
// TIENDA (S_PrivateShop): e.id the seller, TP_TIPO 0 what they sell / 1 what they buy; then one
// TIENDA_LINEA per line: TP_ORDEN, TP_CANTIDAD, TP_PRECIO, and for sales TP_GFX, TP_BENDICION and
// s[0] the name; for purchases TP_ITEM, the own item that can be sold to them.
// ACCION_OBJETO with action 70 (shop opened): s[0] the title.
// TABLON (S_Board): e.id the board; one TABLON_TEMA per thread: e.id the thread, s[0] "author date",
// s[1] the title. TABLON_LEER (S_BoardRead): e.id the thread, s[0] "author  date  title", s[1] the text.
// CORREO (S_Mail): CO_TIPO the packet subtype (0–2 list: one CORREO per letter with CO_LISTA = 1;
// 0x10–0x12 the text; 0x20/0x21 send result in CO_OK; 0x30–0x32 and 0x40 deleted or
// saved; 0x50 new-letter notice, CO_ENVIADA = our own copy). e.id the letter, CO_LEIDA,
// CO_FECHA (seconds), CO_ENVIADA, s[0] the other party (sender or recipient), s[1] the subject or text.
// CASAS (S_HouseList): e.id the auction board; one CASA per house: e.id the house, s[0] the name,
// CS_AREA, CS_MES and CS_DIA (auction close) and CS_PRECIO (current bid).
// CASA_MAPA (S_HouseMap): e.id the board, v[0] the house.
// USAR_MAPA (S_UseMap): e.id the map item, v[0] the map number (1..18).
enum : int { CS_AREA, CS_MES, CS_DIA, CS_PRECIO };
// GUERRA (S_War): GU_TIPO (1 declare, 2 surrender, 3 end, 4 win, 6/7 alliance, 8 "at war
// with"), s[0] and s[1] the clans. ASEDIO (S_PacketBox 0–4): GU_TIPO (0 start, 1 end, 2 continue,
// 3 initiative, 4 occupied) and GU_CASTILLO (1–8; 0 in 3 and 4).
enum : int { GU_TIPO, GU_CASTILLO };
// SENOR_CASTILLO (S_CastleMaster): e.id the character, v[0] the castle (0 = no longer lord).
// CASTILLO_FONDOS: e.id the character; CF_TIPO CF_TASA (S_TaxRate: CF_A min, CF_B max),
// CF_DEPOSITAR (S_Deposit) or CF_RETIRAR (S_Drawal: CF_B the funds).
enum : int { CF_TIPO, CF_A, CF_B };
enum : int { CF_TASA, CF_DEPOSITAR, CF_RETIRAR };
// FECHA_ASEDIO (S_WarTime): FA_N schedules from FA_MINUTOS, in minutes since the Unix epoch (server
// local time); s[0] the time zone.
enum : int { FA_N, FA_MINUTOS };
enum : int { CO_TIPO, CO_LISTA, CO_LEIDA, CO_FECHA, CO_ENVIADA, CO_OK };
enum : int { TP_TIPO, TP_ORDEN, TP_CANTIDAD, TP_PRECIO, TP_GFX, TP_BENDICION, TP_ITEM };
enum : int { GR_VACIAR, GR_MIEMBRO, GR_LIDER_NUEVO };
// REINICIO (S_CharReset, reset attributes with the Candle of Reminiscence): RE_TIPO 1 start
// (RE_HP, RE_MP, RE_AC, RE_MAX), 2 state after each step (RE_NIVEL, RE_MAX, RE_HP, RE_MP, RE_AC and the
// 6 attributes from RE_FUE: str, int, wis, dex, con, cha), 3 elixir points left (RE_PUNTOS).
enum : int { RE_TIPO, RE_NIVEL, RE_MAX, RE_HP, RE_MP, RE_AC, RE_FUE, RE_PUNTOS = RE_FUE + 6 };
enum : int { IE_ESCUDO, IE_AURA, IE_ICONO, IE_FUERZA, IE_DESTREZA, IE_EVA, IE_CONTEXTO };
// CAMBIO_FORMA (S_ChangeShape; id = object): new gfx and whether it keeps the weapon (0 = dropped it).
enum : int { CF_GFX, CF_ARMA };
// HTML (S_NPCTalkReturn / S_ShowHTML; id = object showing it): s[0] = page id
// ("<id>-e.html" in Text.pak; "monlist": Shape Change forms list), s[1] = the data that
// replace <var src="#N">, separated by SEPARADOR_DATOS; HT_DATOS = how many.
// "agsel" (S_AuctionBoardRead, a house from the auction board) also carries the house: HT_CASA.
constexpr char SEPARADOR_DATOS = '\x01';
enum : int { HT_DATOS, HT_CASA };
// TELETRANSPORTE (S_Teleport; id = character): the server waits for C_Teleport to move it.
// LISTA_TIENDA (id = NPC) opens a list: LT_TIPO (TipoLista) and LT_CANTIDAD; followed by that many
// ITEM_TIENDA (id = shop index or item id, IT_GFX, TI_PRECIO, IT_CANTIDAD,
// IT_BENDICION, s[0] = name).
// LT_ALMACEN: the warehouse byte of S_Retrieve*List (3 personal, 5 clan, 9 elf; 0x0b pet bag), 0 for shops.
enum : int { LT_TIPO, LT_CANTIDAD, LT_ALMACEN };
// LISTA_REPARAR (S_SelectList / S_FixWeaponList): the damaged weapons; IT_CANTIDAD = the damage and
// TI_PRECIO = the repair cost (200 adena per point).
enum TipoLista : u8 { LISTA_COMPRA, LISTA_VENTA, LISTA_RETIRO, LISTA_MASCOTA, LISTA_REPARAR };
constexpr int TI_PRECIO = 6;  // in Evento::v, after the IT_* fields
// PREGUNTA (S_MessageYN): a yes/no question. PR_NUMERO and PR_TIPO (id in string-e.tbl: 252
// trade, 953/954 party, 97 join clan...) are returned in the reply (C_Attr);
// s[0], s[1] = the message arguments.
enum : int { PR_NUMERO, PR_TIPO };
// INTERCAMBIO_ABRIR (S_Trade; s[0] = with whom), INTERCAMBIO_ITEM (S_TradeAddItem: IN_LADO 0 our
// own, 1 the other's; IN_GFX, IN_BENDICION, s[0] = name with count) and
// INTERCAMBIO_FIN (S_TradeStatus: IN_CANCELADO).
enum : int { IN_LADO, IN_GFX, IN_BENDICION };
// MAGIA_EN_VENTA (S_SkillBuy): the spells the magic master can teach, as an index
// mask (index i = skill id i + 1): bits 0–31 in MV_MASCARA and 32–63 in MV_MASCARA + 1.
enum : int { MV_MASCARA };
enum : int { IN_CANCELADO };
// TITULO (S_CharTitle; id = character, s[0] = title). EMBLEMA (S_Emblem; id = clan, s[0] = the
// 384 bytes: 16 × 12 RGB555 pixels).
constexpr size_t BYTES_EMBLEMA = 384;
// PUERTA (S_Door): whether the door's cell (PU_X, PU_Y) can be passed (PU_BLOQUEADA).
enum : int { PU_X, PU_Y, PU_BLOQUEADA };
// PARALISIS (S_Paralysis): v[0] = subtype (see Paralisis in mundo.h). VENENO (S_Poison; id =
// object): VE_VERDE (poison) and VE_GRIS (frozen). CEGUERA (S_CurseBlind): v[0] 0 sees, 1 blind,
// 2 blind with Floating Eye.
enum : int { VE_VERDE, VE_GRIS };
// PEDIR_CANTIDAD (S_InputAmount; id = NPC or object): PC_PRECIO, PC_INICIAL, PC_MIN, PC_MAX and
// s[0] = the action returned with the amount (C_Amount), s[1] = the NPC name if present.
enum : int { PC_PRECIO, PC_INICIAL, PC_MIN, PC_MAX };
// MASCOTA (S_PetCtrlMenu; id = pet): MA_AGREGAR (1 enters the list, 0 leaves), s[0] = name.
// ELEGIR_OBJETIVO_MASCOTA (S_SelectTarget; id = pet): the server asks to pick who it attacks.
// MARCA_OBJETIVO (S_TrueTarget; id = marked target, s[0] = message).
enum : int { MA_AGREGAR };
// MARCADOR (S_Bookmarks; id = bookmark, s[0] = name): a remembered spot to teleport to.
enum : int { MK_MAPA, MK_X, MK_Y };
// CHAT: v[0] = server chat type (TipoChat), id = speaker (0 if unknown),
// s[0] = text already assembled by the server ("Name: hello"), s[1] = sender (whispers only).
// Shouts (type 2) also carry the speaker's tile: CH_CON_POS = 1 when CH_X / CH_Y are set.
enum : int { CH_X = 1, CH_Y, CH_CON_POS };
enum TipoChat : u8 {
    CHAT_NORMAL = 0, CHAT_GRITO = 2, CHAT_GLOBAL = 3, CHAT_CLAN = 4, CHAT_SISTEMA = 9,  // 9 is also the echo of the whisper sent
    CHAT_GRUPO = 11, CHAT_COMERCIO = 12, CHAT_ALIANZA = 13, CHAT_GRUPO_CHAT = 14, CHAT_SUSURRO = 16,
};

}  // namespace lin
