// Opcodes: the code works with internal ids; the wire number depends on the protocol version and is translated via a table (PLAN_CLIENTE.md §4.2).
#pragma once
#include <string_view>
#include "core/tipos.h"

namespace lin {

// Server -> client (L1J names).
enum class Srv : u8 {
    DESCONOCIDO = 0,
    INITPACKET, SERVERVERSION, LOGINRESULT, COMMONNEWS, CHARAMOUNT, CHARLIST, NEWCHARPACK,
    NEWCHARWRONG, DETELECHAROK, LOGINTOGAME, DISCONNECT, OWNCHARSTATUS, MAPID, CHARPACK,
    MOVEOBJECT, REMOVE_OBJECT, CHANGEHEADING, LIGHT, GAMETIME, WEATHER, SERVERMSG, HPUPDATE,
    MPUPDATE, NORMALCHAT, GLOBALCHAT, CHARVISUALUPDATE, TELEPORT, DOACTIONGFX, SPMR,
    OWNCHARATTRDEF, CHARTITLE, EXP, LAWFUL, WHISPERCHAT, NPCSHOUT, OWNCHARSTATUS2, PACKETBOX,
    BLUEMESSAGE, ATTACKPACKET, HPMETER, INVLIST, ADDITEM, DELETEINVENTORYITEM, ITEMNAME, ITEMAMOUNT,
    ITEMCOLOR, ADDSKILL, DELSKILL, SKILLSOUNDGFX, EFFECTLOCATION, SKILLHASTE, SKILLBRAVE, SKILLICONSHIELD,
    RANGESKILLS, POLY, SHOWHTML, SHOWSHOPBUYLIST, SHOWSHOPSELLLIST, SHOWRETRIEVELIST,
    YES_NO, TRADE, TRADEADDITEM, TRADESTATUS, EMBLEM, SKILLBUY,
    DOOR, PARALYSIS, POISON, CURSEBLIND, INPUTAMOUNT, PETCTRL, SELECTTARGET, TRUETARGET,
    BOOKMARKS, SELECTLIST, IDENTIFYDESC, INVIS, RESURRECTION, STRUP, DEXUP, PINKNAME, LIQUOR, BLESSOFEVA, ABILITY, SOUND, PRIVATESHOPLIST, BOARD, BOARDREAD, MAIL,
    HOUSELIST, HOUSEMAP, WAR, CASTLEMASTER, TAXRATE, DEPOSIT, DRAWAL, USEMAP,
    REDMESSAGE, CLANNAME, CLANATTENTION, CHANGENAME,
    WARTIME,
    CANTIDAD
};

// Client -> server.
enum class Cli : u8 {
    CLIENTVERSION, LOGINPACKET, COMMONCLICK, NEWCHAR, DELETECHAR, LOGINTOSERVER, MOVECHAR,
    CHANGEHEADING, KEEPALIVE, QUITGAME, CHAT, CHATWHISPER, ATTACK, RESTART, USEITEM, PICKUPITEM,
    DROPITEM, USESKILL, NPCACTION, NPCTALK, RESULT, TELEPORT, ATTR,
    CREATEPARTY, PARTYLIST, LEAVEPARTY, BANPARTY, TRADE, TRADEADDITEM, TRADEADDOK, TRADEADDCANCEL,
    CREATECLAN, JOINCLAN, LEAVECLAN, BANCLAN, TITLE, PLEDGE, WHO, CLAN, EMBLEM, SKILLBUY, SKILLBUYOK,
    DOOR, GIVEITEM, AMOUNT, PETMENU, USEPETITEM, SELECTTARGET,
    CHANGECHAR, FIXWEAPONLIST, SELECTLIST, BOOKMARK, BOOKMARKDELETE, DELETEINVENTORYITEM,
    EXITGHOST, RETURNTOLOGIN, ENTERPORTAL, CHARRESET, EXCLUDE, BUDDYLIST, ADDBUDDY, DELETEBUDDY, CHATPARTY, SHOP, SHOPLIST,
    BOARD, BOARDREAD, BOARDNEXT, BOARDWRITE, BOARDDELETE, MAIL,
    WAR, TAXRATE, DEPOSIT, DRAWAL, CHANGEWARTIME,
    LOGINTOSERVEROK,  // C_LoginToServerOK (chat options): c type, c flag
    SHIP,             // C_Ship (s3ep1 33): h target map, h x, h y, sent by the client when a boat trip ends
    PROPOSE,          // C_Propose: c 0 propose, c 1 divorce
    FIGHT,            // C_Fight (/duel): no body
    CHECKPK,          // C_CheckPK (/checkpk): no body
    EXTCOMMAND,       // C_ExtraCommand (s3ep1 38): c action, a gesture the server relays back as S_DoActionGFX
    RANK,             // C_Rank: c sub (1 rank, 2 alliance list, 3 join alliance, 4 leave alliance), c rank, s name
    FISHCLICK,        // C_FishClick: bite flag (the server ignores it and judges the timing itself)
    CANTIDAD
};

// Body-format parameters that vary between versions (opcode numbers live in the table). Every version difference is expressed as a field here, not as an `if` in the
// decoders (see docs/analisis/PLAN_MULTIVERSION.md). Each field starts at the 3.63c value, which is the base case.
struct PerfilProtocolo {
    u8 bytes_vida = 2;  // life/mana width (S_OwnCharStatus, S_HPUpdate, S_MPUpdate); 4 in 3.80C
    // Item body (S_AddItem, S_InvList): 3.63/3.80 put an h magic catalyst field before the type (2 bytes) and close with a fixed tail (c 10, d 0, d 0, h 0 = 11 bytes); the
    // US 2009 has neither.
    u8 bytes_catalizador_item = 2;
    u8 bytes_cola_item = 11;
    // Yes/no question (S_MessageYN) and its answer (C_Attr). 3.63/3.80 prepend an h 0 and a d with the question number, and answer with number+type+answer in 2 bytes; US 2009 sends only
    // the type and answers with the answer in 1 byte (the type is enough to pick the question). See
    // `pregunta` and `responder`: with number = long form; no number (0) = short form.
    u8 bytes_pre_pregunta = 2;
    u8 bytes_numero_pregunta = 4;
    // Width of the hit/miss field in attack packets (S_AttackPacket and variants): 3.0c/US 2009 send it in 1 byte (`writeC`), 3.3c onward in 2 (`writeH`; see the comment
    // of S_AttackPacket.java in jp363, which keeps both forms). Reading the wrong width misaligns
    // the direction and confuses a miss with a hit.
    u8 bytes_golpe_ataque = 2;
    // Server text encoding: Big5 (Taiwan 3.80C) converted to UTF-8 on decode; false = CP949 as received.
    bool texto_big5 = false;
    u8 rango_principe = 4;        // prince's own clan rank nibble (10 in 3.80C); 0xb = no clan
    u8 marcadores_ranuras = 104;  // S_BookmarkLoad slot bytes (127 in 3.80C)
    // L1JGO-Whale (tw380) reads the C_Attr answer as [h type][c answer] even though S_MessageYN carries the long form: with this on, `responder` sends the short answer (the long one made every answer read as "no").
    bool respuesta_corta = false;
    // S_Mail list rows: l1j-en classic (US 2009) sends `d id, c read, c aa, c mm, c dd, s sender, subject` (every row is a
    // received letter); L1J-JP / Whale send `d id, c read, d unix time, c own copy, s other, subject`.
    bool correo_ymd = false;
};

struct TablaOpcodes {
    Srv srv_de_cable[256];                          // wire number -> internal
    u8 cable_de_cli[static_cast<int>(Cli::CANTIDAD)];  // internal -> wire number
    // The command has a number in this version. Cable != 0 is not enough: 0 is valid (BOOKMARK of s3ep1).
    bool cli_definido[static_cast<int>(Cli::CANTIDAD)];
    u8 cable_init;                                  // initial packet opcode (unencrypted)
    PerfilProtocolo perfil;                         // body format for this version

    Srv srv(u8 cable) const { return srv_de_cable[cable]; }
    u8 cli(Cli c) const { return cable_de_cli[static_cast<int>(c)]; }
    bool tiene(Cli c) const { return cli_definido[static_cast<int>(c)]; }
};

// Available versions: "jp363" (L1J-JP 3.63c), "tw380" (Taiwan 3.80C, L1JGO-Whale),
// "s3ep1" (3.0 English / US 2009, l1j-en/classic) and "jp270" (Taiwan 2.70C, servidor_270/).
// PENDING: load the rest from the opcodes.txt in docs/analisis/opcodes (s3ep1, kr380...).
bool tabla_opcodes(std::string_view version, TablaOpcodes& salida);

const char* nombre_srv(Srv s);

}  // namespace lin
