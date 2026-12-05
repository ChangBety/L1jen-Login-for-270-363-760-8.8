// Player inventory (plan "Inventory" module): columnar table by item id.
//
// S_InvList fills it on entry; S_AddItem, S_DeleteInventoryItem, S_ItemName, S_ItemAmount and
// S_ItemColor update it. The name arrives assembled by the server ("$N", count, enchantment
// and whether equipped: " ($9)" weapon, " ($117)" armor).
#pragma once
#include <string_view>
#include <vector>
#include "core/tabla_soa.h"
#include "proto/eventos.h"
#include "recursos/textos.h"

namespace lin {

struct TextoRef {
    u32 ofs = 0;
    u16 len = 0;
};

// Text arenas only grow (each new or changed name is appended at the end): past this
// size they are compacted, copying only what is still in use.
constexpr size_t MAX_ARENA_TEXTOS = 256 * 1024;

// `cada(f)` calls f(TextoRef&) with each live reference; they keep pointing to the new arena.
template <class F>
void compactar_textos(std::vector<char>& textos, F&& cada) {
    std::vector<char> nueva;
    nueva.reserve(textos.size() / 4);
    cada([&](TextoRef& r) {
        const u32 ofs = static_cast<u32>(nueva.size());
        nueva.insert(nueva.end(), textos.begin() + r.ofs, textos.begin() + r.ofs + r.len);
        r.ofs = ofs;
    });
    textos.swap(nueva);
}

enum ColItem : size_t {
    I_GFX,          // inventory icon (N.tbt)
    I_USO,          // use type (L1J ItemTable: 1 weapon, 2 armor, 59 healing...)
    I_BENDICION,    // S_AddItem protocol value: 0 blessed, 1 normal, 2 cursed, 3 unidentified, +128 sealed
    I_CANTIDAD,
    I_IDENTIFICADO,
    I_NOMBRE,
    I_ATRIBUTOS,    // getStatusBytes bytes (in `textos`); empty if unidentified
};
using TablaItems = TablaSoa<u16, u8, u8, u32, u8, TextoRef, TextoRef>;

constexpr u8 USO_ARMA = 1, USO_ARMADURA = 2;

// Blessing byte of S_AddItem / S_InvList / S_ItemColor / S_Trade*: L1ItemInstance.getStatusForPacket (the original
// client reads it the same; FUN_004458f0 at 0x4458f0 stores it in item+0x6c). 128 is added if sealed.
enum : u8 { BLESS_BLESSED = 0, BLESS_NORMAL = 1, BLESS_CURSED = 2, BLESS_UNIDENTIFIED = 3, BLESS_SEALED_FLAG = 128 };
constexpr u8 bless_kind(u8 wire) { return static_cast<u8>(wire & ~BLESS_SEALED_FLAG); }

struct Inventario {
    TablaItems items;
    std::vector<char> textos;  // names and attributes; cleared with each S_InvList
    bool recien_cargado = false;  // S_InvList arrived: the app applies the saved order and drops it
    void limpiar() {
        items.limpiar();
        textos.clear();
    }
};

// itemquest.tbl entry: object gfx and the desc-e.tbl line with its name (original interface "Quest" tab).
struct ItemMision { u16 gfx; u32 desc; };
std::string_view nombre_item(const Inventario& inv, Slot s);
std::string_view atributos_item(const Inventario& inv, Slot s);
// An identified item's attributes as text, one line per attribute ("Damage 6/8", "AC 3",
// "STR +1", "Usable by: Knight, Elf"...), separated by '\n'. Returns the written length.
size_t describir_atributos(std::string_view bytes, char* salida, size_t capacidad);
// Original inventory hover box text (0x446490 / 0x446520 / draw 0x44e45b): the name, wrapped to 23 columns
// (a second line only if longer), then the attribute text wrapped to 22 columns ('\n' forces a break). The first
// `nombre` lines are the name's.
struct LineasTip {
    static constexpr size_t MAX_LINEAS = 22, ANCHO = 32;
    char texto[MAX_LINEAS][ANCHO]{};
    u8 n = 0, nombre = 0;
};
void armar_tooltip_item(std::string_view nombre, std::string_view detalles, LineasTip& salida);
// Equipped according to the suffix the server appends to the name.
bool item_equipado(std::string_view nombre);
// Inventory grid order (original client): objects placed first, the rest keep the server order
// (stable). Writes the slots of the first `cap` positions into `salida` and returns how many it
// wrote; positions after `cap` keep their natural slot.
size_t orden_inventario(const Inventario& inv, Slot* salida, size_t cap);
// Moves `mover` (in the order they are in the table) next to `destino`: ahead if `destino` is
// before the first of them, behind otherwise. This is how the inventory is sorted manually.
void mover_items(Inventario& inv, std::span<const ObjId> mover, ObjId destino);
// Puts the `ids` items first, in that order (those no longer present are ignored); the rest stays
// behind, in its previous order. This restores the saved order.
void ordenar_por_ids(Inventario& inv, std::span<const ObjId> ids);
// Applies the item events (the rest are ignored).
void aplicar_inventario(Inventario& inv, std::span<const Evento> eventos);

void cargar_item_quest(const TablaTexto& tabla, std::vector<ItemMision>& salida);
bool item_de_mision(const std::vector<ItemMision>& quest, const TablaTexto& desc, u16 gfx, std::string_view name);

}  // namespace lin
