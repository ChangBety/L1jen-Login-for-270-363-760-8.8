// Spells and skills, with the original client's data (Text.pak):
//  - spelldesc-e.tbl: "<index> <Name> (<MP>/<HP>[/<material>])", the displayed name;
//  - spellexdesc-e.tbl: the card ("\fHTargets: \f>PC/NPC^..."), where the target comes from;
//  - spells: "<name> <index> <Class> mpCost=.. range=.. graphic=.. useDelay=.. ...;";
//  - spellicon.idx (in Sprite.pak): u16 per index, the spell icon (N.tbt, 32×32).
// The spell at index i is the server skill id i + 1 (C_UseSkill: row = i / 8, bit = i % 8).
//
// Against the L1J-JP skills table (183 spells):
//  - target: matches in 175. The other 8 are special cases the server resolves
//    on its own (an inventory weapon, the fire wall per cell, "Caster" that attacks the current
//    target...);
//  - launch action: "attack" classes (CLASES_ATAQUE in hechizos.cpp) use
//    18 (SkillAttack) and the rest 19 (SkillBuff), like the server action_id except for 1.
#pragma once
#include <string_view>
#include <vector>
#include "recursos/pak.h"

namespace lin {

constexpr u32 CANTIDAD_HECHIZOS = 28 * 8;  // 28 rows (levels) of 8 in S_AddSkill
// Original spellbook layout (2009 exe, slot tables around 0x4424xx). Class ids: 0 prince, 1 knight, 2 elf, 3 wizard,
// 4 dark elf, 5 dragon knight, 6 illusionist. A slot is row * 4 + column; skill id = idx + 1. Returns 0 for an empty slot.
constexpr u32 spellbook_skill_id(int cls, int slot) {
    if (slot < 0) return 0;
    auto in = [&](int lo, int hi) { return slot >= lo && slot <= hi; };
    int idx = -1;
    switch (cls) {
    case 0:  // prince
        if (in(0, 47)) idx = slot;
        else if (in(48, 55)) idx = slot - 48 + 112;
        break;
    case 2:  // elf
        if (in(0, 47)) idx = slot;
        else if (in(48, 98)) idx = slot - 48 + 128;
        break;
    case 4:  // dark elf
        if (in(0, 15)) idx = slot;
        else if (in(16, 19)) idx = slot - 16 + 96;
        else if (slot == 20) idx = 108;
        else if (in(24, 27)) idx = slot - 24 + 100;
        else if (slot == 28) idx = 109;
        else if (in(32, 35)) idx = slot - 32 + 104;
        else if (slot == 36) idx = 110;
        break;
    case 5:  // dragon knight
        if (in(0, 14)) idx = slot + 180;
        break;
    case 6:  // illusionist
        if (in(0, 19)) idx = slot + 200;
        break;
    case 1:  // knight: tab 2 holds the knight skills
        if (in(0, 79)) {
            switch (slot) {
            case 8: idx = 86; break;
            case 9: idx = 88; break;
            case 10: idx = 87; break;
            case 13: idx = 89; break;
            case 14: idx = 90; break;
            default: idx = slot;
            }
        }
        break;
    default:  // wizard and unknown
        if (in(0, 79)) idx = slot;
    }
    return idx < 0 ? 0 : static_cast<u32>(idx + 1);
}
// First topmost grid row of the scroll bar (limits at 0x47e9d0) and number of tabs in the strip image.
constexpr int spellbook_max_scroll(int cls) { return cls == 0 ? 13 : cls == 2 ? 21 : cls == 4 ? 9 : 19; }

constexpr u8 ACC_HECHIZO_ATAQUE = 18, ACC_HECHIZO = 19;  // ActionCodes.ACTION_SkillAttack / SkillBuff

struct Hechizo {
    std::string_view nombre;  // empty if the index does not exist
    std::string_view ficha;   // spellexdesc-e.tbl, with the color codes (\f) and breaks (^)
    u16 mp = 0, hp = 0;
    u16 demora_ms = 0;        // useDelay: until the next spell (the server ignores earlier ones)
    u16 gfx = 0;
    u16 icono = 0;            // N.tbt; 0 if it has none
    u8 alcance = 0;           // in cells; 0 = no own limit
    u16 duracion_s = 0;       // duration= of spells (buffs)
    // Enchants an item the client indicates in C_UseSkill (SpellEnchantWeapon: a weapon;
    // SpellBlessedArmor: armor); SpellEnchantCurrentWeapon uses the equipped one without indicating it.
    enum : u8 { SIN_ITEM, SOBRE_ARMA, SOBRE_ARMADURA } sobre_item = SIN_ITEM;
    bool sobre_arma_actual = false;  // SpellEnchantCurrentWeapon (Bless Weapon, Holy Weapon)
    // Area around the caster (S_RangeSkill type 0): how the graphic is spread. SpellTornado
    // (Tornado, Fire Storm): 4 copies around; SpellBlizzard (Blizzard, Freezing Blizzard): over
    // the whole area. `area` = areaEffect (cells).
    enum : u8 { AREA_UNA, AREA_CUATRO, AREA_LLENA } reparto = AREA_UNA;
    u8 area = 0;
    bool con_objetivo = false;  // a character or monster is chosen; otherwise it is cast instantly
    bool de_ataque = false;     // cast with action 18; otherwise with 19
    bool existe() const { return !nombre.empty(); }
};

class TablaHechizos {
public:
    bool cargar(const Recursos& r);
    // By skill id (1..CANTIDAD_HECHIZOS); an empty one if it does not exist.
    const Hechizo& operator[](u32 id) const;

private:
    std::vector<u8> desc_, ficha_, spells_;
    std::vector<Hechizo> hechizos_;
};

// Target classification from the card's "Targets:" text and whether the spell has
// range (separated for tests).
bool hechizo_con_objetivo(std::string_view objetivos, bool tiene_alcance);

}  // namespace lin
