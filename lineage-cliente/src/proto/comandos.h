// Client -> server packets. Built in a reusable buffer and enqueued to the network thread.
#pragma once
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>
#include "proto/opcodes.h"
#include "recursos/big5.h"

namespace lin {

class Escritor {
public:
    Escritor(const TablaOpcodes& t, Cli op) : definido_(t.tiene(op)), big5_(t.perfil.texto_big5) { buf_.push_back(t.cli(op)); }
    // false if the command does not exist in this protocol version: enviar() won't send it (it would go with
    // another packet's number, 0).
    bool definido() const { return definido_; }
    Escritor& c(u8 v) { buf_.push_back(v); return *this; }
    Escritor& h(u16 v) { c(static_cast<u8>(v)); return c(static_cast<u8>(v >> 8)); }
    Escritor& d(u32 v) { h(static_cast<u16>(v)); return h(static_cast<u16>(v >> 16)); }
    // Null-terminated string. With the Taiwan 3.80C server the text is Big5: what arrived was converted to UTF-8
    // on read (decodificar.cpp), so it goes back to Big5 on send (whisper names, trade, clan...).
    Escritor& s(std::string_view t) {
        if (big5_) {
            utf8_a_big5(t, buf_);
            return c(0);
        }
        buf_.insert(buf_.end(), t.begin(), t.end());
        return c(0);
    }
    // Body padded to a multiple of 4 (like mySend in the original client; the cipher needs 4).
    Bytes cuerpo() {
        while (buf_.size() < 4 || buf_.size() % 4) buf_.push_back(0);
        return buf_;
    }

private:
    std::vector<u8> buf_;
    bool definido_ = true;
    bool big5_ = false;
};

// C_Result types: 0 buy (item = shop list index), 1 sell, 2 deposit to the
// warehouse, 3 withdraw. The warehouse types are the window types of the original client: 4 / 5 clan warehouse,
// 8 / 9 elf warehouse (S3EP1U 0x4d1000; the L1J server reads them in C_Result).
enum TipoResultado : u8 { RESULTADO_COMPRA = 0, RESULTADO_VENTA = 1, RESULTADO_DEPOSITO = 2, RESULTADO_RETIRO = 3 };
struct LineaResultado {
    u32 item, cantidad;
};

namespace cmd {
// Formats: C_*.java of L1J-JP 3.63c.
inline Escritor version(const TablaOpcodes& t) { return Escritor(t, Cli::CLIENTVERSION); }
inline Escritor login(const TablaOpcodes& t, std::string_view usuario, std::string_view clave) {
    Escritor e(t, Cli::LOGINPACKET);
    e.s(usuario).s(clave);
    return e;
}
inline Escritor lista_personajes(const TablaOpcodes& t) { return Escritor(t, Cli::COMMONCLICK); }
// C_CreateChar: s name, c class, c sex, c str, c dex, c con, c wis, c cha, c int
Escritor crear_personaje(const TablaOpcodes& t, std::string_view nombre, u8 clase, u8 sexo, const u8 stats[6]);
inline Escritor borrar_personaje(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::DELETECHAR);
    e.s(nombre);
    return e;
}
inline Escritor entrar(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::LOGINTOSERVER);
    e.s(nombre);
    return e;
}
// C_MoveChar: h x, h y (position it moves from), c direction
inline Escritor mover(const TablaOpcodes& t, u16 x, u16 y, u8 dir) {
    Escritor e(t, Cli::MOVECHAR);
    e.h(x).h(y).c(dir);
    return e;
}
inline Escritor girar(const TablaOpcodes& t, u8 dir) {
    Escritor e(t, Cli::CHANGEHEADING);
    e.c(dir);
    return e;
}
inline Escritor mantener_vivo(const TablaOpcodes& t) { return Escritor(t, Cli::KEEPALIVE); }
// C_Chat: c type (TipoChat), s text. The server assembles "Name: text" and echoes it back to
// the speaker too, so the client does not show a local echo.
inline Escritor chat(const TablaOpcodes& t, u8 tipo, std::string_view texto) {
    Escritor e(t, Cli::CHAT);
    e.c(tipo).s(texto);
    return e;
}
// C_Attack: d target, h x, h y (target cell; 0 to swing at air)
inline Escritor atacar(const TablaOpcodes& t, u32 objetivo, u16 x, u16 y) {
    Escritor e(t, Cli::ATTACK);
    e.d(objetivo).h(x).h(y);
    return e;
}
// C_Restart: no body. The server returns the character to the respawn point with HP = level.
inline Escritor reiniciar(const TablaOpcodes& t) { return Escritor(t, Cli::RESTART); }
// C_UseItem: d item and, for potions, weapons and armor, c 0. Other uses (teleport
// scrolls, wands...) carry other fields: they come with their deliverables.
inline Escritor usar_item(const TablaOpcodes& t, u32 item) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).c(0);
    return e;
}
// C_UseItem from a cookbook with a chosen recipe (S3EP1U 0x4d3900, "cdcc"): d object, c 1 (cookStatus), c recipe.
inline Escritor cocinar(const TablaOpcodes& t, u32 item, u8 receta) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).c(1).c(receta);
    return e;
}
// C_PickUpItem / C_DropItem: h x, h y, d item, d count (pick up: within 3 cells)
inline Escritor recoger(const TablaOpcodes& t, u16 x, u16 y, u32 item, u32 cantidad) {
    Escritor e(t, Cli::PICKUPITEM);
    e.h(x).h(y).d(item).d(cantidad);
    return e;
}
inline Escritor soltar(const TablaOpcodes& t, u16 x, u16 y, u32 item, u32 cantidad) {
    Escritor e(t, Cli::DROPITEM);
    e.h(x).h(y).d(item).d(cantidad);
    return e;
}
// C_UseSkill: c row, c column (skill id = row * 8 + column + 1) and, if it has a target,
// d target, h x, h y. Without a target the packet is 4 bytes and the server reads no more.
// (Teleport, fire wall and clan call carry other fields: not used yet.)
inline Escritor usar_hechizo(const TablaOpcodes& t, u32 id, u32 objetivo, u16 x, u16 y) {
    Escritor e(t, Cli::USESKILL);
    e.c(static_cast<u8>((id - 1) / 8)).c(static_cast<u8>((id - 1) % 8));
    if (objetivo) e.d(objetivo).h(x).h(y);
    return e;
}
// C_UseItem from a polymorph scroll (use 16): d item, s monster (as in the server's
// PolyTable; "none" returns to normal shape).
// C_UseItem from an item used on another (identify, enchant weapon or armor): d item, d target.
inline Escritor usar_item_sobre(const TablaOpcodes& t, u32 item, u32 objetivo) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).d(objetivo);
    return e;
}
// C_UseItem from an object aimed at an object or a cell (useType 5, 17, 39: wands, spell scrolls): d object, d target, h x, h y.
inline Escritor usar_item_apuntado(const TablaOpcodes& t, u32 item, u32 objetivo, u16 x, u16 y) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).d(objetivo).h(x).h(y);
    return e;
}
inline Escritor usar_item_texto(const TablaOpcodes& t, u32 item, std::string_view texto) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).s(texto);
    return e;
}
// C_NPCAction: d object, s action. Shape Change answers the "monlist" list this way (with its own id).
// The auction board also carries the house: "select", "map" and "apply" + s number.
inline Escritor accion_npc(const TablaOpcodes& t, u32 objeto, std::string_view accion, std::string_view casa = {}) {
    Escritor e(t, Cli::NPCACTION);
    e.d(objeto).s(accion);
    if (!casa.empty()) e.s(casa);
    return e;
}
// C_NPCTalk: d NPC. The server answers with its page (S_NPCTalkReturn).
inline Escritor hablar_npc(const TablaOpcodes& t, u32 npc) {
    Escritor e(t, Cli::NPCTALK);
    e.d(npc);
    return e;
}
// C_Result: d NPC, c type, c count, c 0, count × (d item, d count).
inline Escritor resultado(const TablaOpcodes& t, u32 npc, TipoResultado tipo, std::span<const LineaResultado> lineas) {
    Escritor e(t, Cli::RESULT);
    e.d(npc).c(tipo).c(static_cast<u8>(lineas.size())).c(0);
    for (const LineaResultado& l : lineas) e.d(l.item).d(l.cantidad);
    return e;
}
// C_Attr with code 479 (S_BonusStats, the "RaiseAttr" page from level 51): c 1 (yes) and the
// attribute to raise ("str", "dex", "con", "int", "wis", "cha"). That page's links are
// "raise-str"...: the client translates them to this packet (C_NPCAction does not understand them).
constexpr u16 ATTR_SUBIR_ATRIBUTO = 479;
inline Escritor subir_atributo(const TablaOpcodes& t, std::string_view atributo) {
    Escritor e(t, Cli::ATTR);
    e.h(ATTR_SUBIR_ATRIBUTO).c(1).s(atributo);
    return e;
}
// C_Attr as the reply to S_MessageYN: h type, d number, h type, h 1 yes / 0 no. The type goes
// twice: C_Attr looks at the second to pick the question, but the war ones (217 accept, 221
// surrender, 222 end) compare against the first; with 0 there, accepting a war did nothing.
inline Escritor responder(const TablaOpcodes& t, u32 numero, u16 tipo, bool si) {
    Escritor e(t, Cli::ATTR);
    e.h(tipo);
    // Long form (3.63/3.80): repeats number and type and replies in 2 bytes. Short (US 2009, no
    // number in the profile): the reply in 1 byte; the type alone is enough to pick the question.
    if (t.perfil.bytes_numero_pregunta && !t.perfil.respuesta_corta) e.d(numero).h(tipo).h(si ? 1 : 0);
    else e.c(si ? 1 : 0);
    return e;
}
// C_Attr with text (S_MessageYN asking for a name: 512 the house name): h type, d number, h type,
// h 1, s text.
inline Escritor responder_texto(const TablaOpcodes& t, u32 numero, u16 tipo, std::string_view texto) {
    Escritor e(t, Cli::ATTR);
    e.h(tipo).d(numero).h(tipo).h(1).s(texto);
    return e;
}
// Castles. C_War: c type (0 declare, 2 surrender, 3 end), s clan.
enum TipoGuerra : u8 { GUERRA_DECLARAR = 0, GUERRA_RENDIRSE = 2, GUERRA_TERMINAR = 3 };
inline Escritor guerra(const TablaOpcodes& t, TipoGuerra tipo, std::string_view clan) {
    Escritor e(t, Cli::WAR);
    e.c(tipo).s(clan);
    return e;
}
// C_Ship (s3ep1): h destination map, h x, h y. The original (0x4a6750..0x4a6bc8) sends it from the boat scene clock.
inline Escritor barco(const TablaOpcodes& t, u16 mapa, u16 x, u16 y) {
    Escritor e(t, Cli::SHIP);
    e.h(mapa).h(x).h(y);
    return e;
}
// C_Rank sub 2 / 3 / 4: alliance list / join / leave (Whale reads c sub, c rank, s name; s3ep1 only c sub).
inline Escritor alianza(const TablaOpcodes& t, u8 sub, std::string_view clan = {}) {
    Escritor e(t, Cli::RANK);
    e.c(sub);
    if (t.perfil.bytes_numero_pregunta) e.c(0).s(clan);  // the US 2009 client sends only `cc` (join = face to face)
    return e;
}
// C_Rank sub 1 (/rank): c 1, c rank, s name.
inline Escritor rango_clan(const TablaOpcodes& t, u8 rango, std::string_view nombre) {
    Escritor e(t, Cli::RANK);
    e.c(1).c(rango).s(nombre);
    return e;
}
// C_ExtraCommand (s3ep1): c action id (Alt+1 / 2 / 3 send 0x44 / 0x45 / 0x43).
inline Escritor emote(const TablaOpcodes& t, u8 accion) {
    Escritor e(t, Cli::EXTCOMMAND);
    e.c(accion);
    return e;
}
// C_Propose: c 0 proposes to the character in front of you, c 1 divorces.
inline Escritor proponer(const TablaOpcodes& t, bool divorcio) {
    Escritor e(t, Cli::PROPOSE);
    e.c(divorcio ? 1 : 0);
    return e;
}
// C_Fight (/duel, the character in front of you) and C_CheckPK (/checkpk): opcode only.
inline Escritor duelo(const TablaOpcodes& t) { return Escritor(t, Cli::FIGHT); }
inline Escritor ver_pk(const TablaOpcodes& t) { return Escritor(t, Cli::CHECKPK); }
// C_CreateParty type 2 (/chatinvite): s name (invites to the chat party).
inline Escritor invitar_chat(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::CREATEPARTY);
    e.c(2).s(nombre);
    return e;
}
// C_TaxRate: d character, c rate (10–50).
inline Escritor tasa_castillo(const TablaOpcodes& t, u32 personaje, u8 tasa) {
    Escritor e(t, Cli::TAXRATE);
    e.d(personaje).c(tasa);
    return e;
}
// C_Deposit / C_Drawal: d character, d amount (put into or take from castle funds).
inline Escritor fondos_castillo(const TablaOpcodes& t, bool depositar, u32 personaje, u32 cantidad) {
    Escritor e(t, depositar ? Cli::DEPOSIT : Cli::DRAWAL);
    e.d(personaje).d(cantidad);
    return e;
}
// C_ChangeWarTime: no data; the server answers S_WarTime with the next siege date.
inline Escritor fecha_asedio(const TablaOpcodes& t) { return Escritor(t, Cli::CHANGEWARTIME); }
// Party. C_CreateParty: c 0 (normal share; 1 automatic), d invited character.
inline Escritor invitar_grupo(const TablaOpcodes& t, u32 personaje, u8 tipo = 0) {
    Escritor e(t, Cli::CREATEPARTY);
    e.c(tipo).d(personaje);
    return e;
}
// C_LoginToServerOK: c what (0 world chat, 2 whisper, 6 trade chat), c 1 accept / 0 reject (chat options on the Options page).
inline Escritor opcion_chat(const TablaOpcodes& t, u8 que, bool recibir) {
    Escritor e(t, Cli::LOGINTOSERVEROK);
    e.c(que).c(recibir ? 1 : 0);
    return e;
}
inline Escritor ver_grupo(const TablaOpcodes& t) { return Escritor(t, Cli::PARTYLIST); }  // S_Party "party"
inline Escritor dejar_grupo(const TablaOpcodes& t) { return Escritor(t, Cli::LEAVEPARTY); }
inline Escritor echar_del_grupo(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::BANPARTY);
    e.s(nombre);
    return e;
}
// Trade. C_Trade carries no target: the server takes the character in front (one cell in
// our own direction, facing each other; FaceToFace). Then C_TradeAddItem (d item, d count),
// C_TradeOK and C_TradeCancel.
inline Escritor pedir_intercambio(const TablaOpcodes& t) { return Escritor(t, Cli::TRADE); }
inline Escritor ofrecer_item(const TablaOpcodes& t, u32 item, u32 cantidad) {
    Escritor e(t, Cli::TRADEADDITEM);
    e.d(item).d(cantidad);
    return e;
}
inline Escritor aceptar_intercambio(const TablaOpcodes& t) { return Escritor(t, Cli::TRADEADDOK); }
inline Escritor cancelar_intercambio(const TablaOpcodes& t) { return Escritor(t, Cli::TRADEADDCANCEL); }
// Clan. Create (s name; princes only, 30 000 adena), join (face to face with its prince,
// no body), leave, ban someone (s name), view members (S_Pledge "pledge") and request a
// clan's emblem (d clan -> S_Emblem).
inline Escritor crear_clan(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::CREATECLAN);
    e.s(nombre);
    return e;
}
inline Escritor entrar_clan(const TablaOpcodes& t) { return Escritor(t, Cli::JOINCLAN); }
inline Escritor dejar_clan(const TablaOpcodes& t) { return Escritor(t, Cli::LEAVECLAN); }
inline Escritor echar_del_clan(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::BANCLAN);
    e.s(nombre);
    return e;
}
inline Escritor ver_clan(const TablaOpcodes& t) { return Escritor(t, Cli::PLEDGE); }
inline Escritor pedir_emblema(const TablaOpcodes& t, u32 clan) {
    Escritor e(t, Cli::CLAN);
    e.d(clan);
    return e;
}
// C_Emblem: 384 bytes (16 × 12 RGB555 pixels): our own clan's emblem (its prince only).
inline Escritor subir_emblema(const TablaOpcodes& t, std::span<const u8> datos) {
    Escritor e(t, Cli::EMBLEM);
    for (u8 b : datos) e.c(b);
    return e;
}
// Magic master. C_SkillBuy: d NPC (its page's "buyspell" link); the server
// answers with S_SkillBuy. C_SkillBuyOK: h n, n × d index (skill id - 1).
inline Escritor pedir_magia(const TablaOpcodes& t, u32 npc) {
    Escritor e(t, Cli::SKILLBUY);
    e.d(npc);
    return e;
}
inline Escritor aprender_magia(const TablaOpcodes& t, std::span<const u32> indices) {
    Escritor e(t, Cli::SKILLBUYOK);
    e.h(static_cast<u16>(indices.size()));
    for (u32 i : indices) e.d(i);
    return e;
}
// C_Door: h x, h y, d door (open or close; key doors consume the key).
inline Escritor puerta(const TablaOpcodes& t, u16 x, u16 y, u32 id) {
    Escritor e(t, Cli::DOOR);
    e.h(x);
    e.h(y);
    e.d(id);
    return e;
}
// C_DeleteInventoryItem: d item, d count (inventory trash; 0 would be the whole stack).
inline Escritor borrar_item(const TablaOpcodes& t, u32 item, u32 cantidad) {
    Escritor e(t, Cli::DELETEINVENTORYITEM);
    e.d(item).d(cantidad);
    return e;
}
// C_EnterPortal: h x, h y of the portal cell (the server looks it up in its map's DungeonTable).
// C_FishClick: c 1 when the bobber showed a bite (exe 0x469220).
inline Escritor click_pesca(const TablaOpcodes& t, bool picada) {
    Escritor e(t, Cli::FISHCLICK);
    e.c(picada ? 1 : 0);
    return e;
}
inline Escritor entrar_portal(const TablaOpcodes& t, u16 x, u16 y) {
    Escritor e(t, Cli::ENTERPORTAL);
    e.h(x).h(y);
    return e;
}
// C_CharReset (reset attributes): 1 + the 6 initial (str, int, wis, dex, con, cha); 2 + step
// (0 level up, 7 ten, 1–6 a level and a point in that attribute, 8 + attribute ends);
// 3 + the 6 final (after distributing the elixir points).
inline Escritor reinicio(const TablaOpcodes& t, u8 etapa, std::initializer_list<u8> datos) {
    Escritor e(t, Cli::CHARRESET);
    e.c(etapa);
    for (u8 v : datos) e.c(v);
    return e;
}
// C_Exclude: s name (block or unblock: the server answers S_PacketBox 18 or 19).
inline Escritor bloquear(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::EXCLUDE);
    e.s(nombre);
    return e;
}
// C_Buddy (friends list: S_Buddy, the "buddy" page), C_AddBuddy / C_DeleteBuddy: s name.
inline Escritor amigos(const TablaOpcodes& t) { return Escritor(t, Cli::BUDDYLIST); }
inline Escritor amigo(const TablaOpcodes& t, bool agregar, std::string_view nombre) {
    Escritor e(t, agregar ? Cli::ADDBUDDY : Cli::DELETEBUDDY);
    e.s(nombre);
    return e;
}
// C_ChatParty (chat party): 0 + s name kicks, 1 leaves, 2 shows the list.
inline Escritor grupo_chat(const TablaOpcodes& t, u8 tipo, std::string_view nombre = {}) {
    Escritor e(t, Cli::CHATPARTY);
    e.c(tipo);
    if (tipo == 0) e.s(nombre);
    return e;
}
// Player shop. C_Shop: c 0, h n sale, n × (d item, d price, d count), h n buy
// (same), and the title (the following bytes: echoed to others in S_DoActionShop); c 1 closes it.
struct LineaTienda {
    u32 item, precio, cantidad;
};
inline Escritor abrir_tienda(const TablaOpcodes& t, std::span<const LineaTienda> venta, std::string_view titulo,
                             std::span<const LineaTienda> compra = {}) {
    Escritor e(t, Cli::SHOP);
    e.c(0).h(static_cast<u16>(venta.size()));
    for (const LineaTienda& l : venta) e.d(l.item).d(l.precio).d(l.cantidad);
    e.h(static_cast<u16>(compra.size()));
    for (const LineaTienda& l : compra) e.d(l.item).d(l.precio).d(l.cantidad);
    e.s(titulo);
    return e;
}
inline Escritor cerrar_tienda(const TablaOpcodes& t) {
    Escritor e(t, Cli::SHOP);
    e.c(1);
    return e;
}
// C_ShopList: c type (0 what they sell, 1 what they buy), d seller. Answers S_PrivateShop.
inline Escritor ver_tienda(const TablaOpcodes& t, u8 tipo, u32 vendedor) {
    Escritor e(t, Cli::SHOPLIST);
    e.c(tipo).d(vendedor);
    return e;
}
// Selling to the shop (C_Result type 1): d seller, c 1, c 1, c 0, d own item, 3 bytes of
// count (readCH), c order. Buying from it is C_Result type 0 with (order, count) per line.
inline Escritor vender_a_tienda(const TablaOpcodes& t, u32 vendedor, u32 item, u32 cantidad, u8 orden) {
    Escritor e(t, Cli::RESULT);
    e.d(vendedor).c(RESULTADO_VENTA).c(1).c(0).d(item);
    e.c(static_cast<u8>(cantidad)).c(static_cast<u8>(cantidad >> 8)).c(static_cast<u8>(cantidad >> 16)).c(orden);
    return e;
}
// Village board. C_Board: d board (answers S_Board, the first page). C_BoardBack: d
// board, d last thread seen (the next page). C_BoardRead: d board, d thread (S_BoardRead).
// C_BoardWrite: d board, s title, s text (costs 300 adena). C_BoardDelete: d board, d thread.
inline Escritor tablon(const TablaOpcodes& t, Cli c, u32 tablon_id, u32 tema = 0) {
    Escritor e(t, c);
    e.d(tablon_id);
    if (c != Cli::BOARD) e.d(tema);
    return e;
}
inline Escritor escribir_tablon(const TablaOpcodes& t, u32 tablon_id, std::string_view titulo, std::string_view texto) {
    Escritor e(t, Cli::BOARDWRITE);
    e.d(tablon_id).s(titulo).s(texto);
    return e;
}
// Mail. C_Mail: c type; 0–2 opens that tray; 0x10–0x12 + d letter reads it; 0x30–0x32 + d deletes it;
// 0x40 + d saves it; 0x20 (50 adena) or 0x21 (to clan, 1000 adena) + h 0 + s recipient (or clan)
// + subject and text in UTF-16LE, each terminated with 0 0.
inline Escritor correo(const TablaOpcodes& t, u8 tipo, u32 carta = 0) {
    Escritor e(t, Cli::MAIL);
    e.c(tipo);
    if (tipo >= 0x10) e.d(carta);
    return e;
}
inline Escritor escribir_correo(const TablaOpcodes& t, bool al_clan, std::string_view a_quien, std::string_view asunto,
                                std::string_view texto) {
    Escritor e(t, Cli::MAIL);
    e.c(al_clan ? 0x21 : 0x20).h(0).s(a_quien);
    for (std::string_view parte : {asunto, texto}) {
        for (char ch : parte) e.c(static_cast<u8>(ch)).c(0);
        e.c(0).c(0);
    }
    return e;
}
// C_GiveItem: d to whom (NPC or pet), h x, h y (unused), d item, d count.
inline Escritor dar_item(const TablaOpcodes& t, u32 objetivo, u16 x, u16 y, u32 item, u32 cantidad) {
    Escritor e(t, Cli::GIVEITEM);
    e.d(objetivo);
    e.h(x);
    e.h(y);
    e.d(item);
    e.d(cantidad);
    return e;
}
// C_Amount: d object (the S_InputAmount one), d count, c 0, s action.
inline Escritor cantidad(const TablaOpcodes& t, u32 objeto, u32 n, std::string_view accion) {
    Escritor e(t, Cli::AMOUNT);
    e.d(objeto);
    e.d(n);
    e.c(0);
    e.s(accion);
    return e;
}
// C_PetMenu: d pet (answers S_PetInventory).
inline Escritor inventario_mascota(const TablaOpcodes& t, u32 mascota) {
    Escritor e(t, Cli::PETMENU);
    e.d(mascota);
    return e;
}
// C_UsePetItem: c ? (returned in S_PetEquipment), d pet, c row of its inventory.
inline Escritor usar_item_mascota(const TablaOpcodes& t, u32 mascota, u8 fila) {
    Escritor e(t, Cli::USEPETITEM);
    e.c(0);
    e.d(mascota);
    e.c(fila);
    return e;
}
// C_SelectTarget: d pet, c 0, d target (reply to S_SelectTarget).
inline Escritor objetivo_mascota(const TablaOpcodes& t, u32 mascota, u32 objetivo) {
    Escritor e(t, Cli::SELECTTARGET);
    e.d(mascota);
    e.c(0);
    e.d(objetivo);
    return e;
}
// C_ChangeChar: no data. Leaves the character and returns to the character list.
inline Escritor cambiar_personaje(const TablaOpcodes& t) { return Escritor(t, Cli::CHANGECHAR); }
// C_FixWeaponList: no data (blacksmith's "fix" link; answers S_FixWeaponList).
inline Escritor armas_a_reparar(const TablaOpcodes& t) { return Escritor(t, Cli::FIXWEAPONLIST); }
// C_SelectList: d weapon, d blacksmith (within 3 cells; costs 200 adena per damage point).
inline Escritor reparar_arma(const TablaOpcodes& t, u32 arma, u32 npc) {
    Escritor e(t, Cli::SELECTLIST);
    e.d(arma);
    e.d(npc);
    return e;
}
// C_AddBookmark / C_DeleteBookmark: s name.
inline Escritor marcar_lugar(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::BOOKMARK);
    e.s(nombre);
    return e;
}
inline Escritor borrar_marcador(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::BOOKMARKDELETE);
    e.s(nombre);
    return e;
}
// C_UseItem from a teleport scroll (uses 6 and 29): d item, h map, d bookmark (0 = random).
inline Escritor usar_teleport(const TablaOpcodes& t, u32 item, u16 mapa, u32 marcador) {
    Escritor e(t, Cli::USEITEM);
    e.d(item).h(mapa).d(marcador);
    return e;
}
// C_UseSkill of Teleport / Mass Teleport: c row, c column, h map, d bookmark.
inline Escritor hechizo_teleport(const TablaOpcodes& t, u32 id, u16 mapa, u32 marcador) {
    Escritor e(t, Cli::USESKILL);
    e.c(static_cast<u8>((id - 1) / 8)).c(static_cast<u8>((id - 1) % 8));
    e.h(mapa).d(marcador);
    return e;
}
// C_Title: s character, s title (own from level 40; prince for clan members).
inline Escritor poner_titulo(const TablaOpcodes& t, std::string_view personaje, std::string_view titulo) {
    Escritor e(t, Cli::TITLE);
    e.s(personaje).s(titulo);
    return e;
}
// C_Who: s name (empty: how many are online).
inline Escritor quien(const TablaOpcodes& t, std::string_view nombre) {
    Escritor e(t, Cli::WHO);
    e.s(nombre);
    return e;
}
// C_Teleport: no body. Reply to S_Teleport: only then the server moves the character.
inline Escritor teletransporte(const TablaOpcodes& t) { return Escritor(t, Cli::TELEPORT); }
// C_ChatWhisper: s recipient, s text
inline Escritor susurrar(const TablaOpcodes& t, std::string_view destino, std::string_view texto) {
    Escritor e(t, Cli::CHATWHISPER);
    e.s(destino).s(texto);
    return e;
}
}  // namespace cmd

}  // namespace lin
