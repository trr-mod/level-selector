// What the mod knows of each game: addresses in its DLL (offsets from where it is loaded). For Steam build 25209630: tomb1.dll with
// SHA-256 979990f9...1687, tomb2.dll with c91e8fe7...3d1a, tomb3.dll with 067a1861...2e30; the loader starts no mod with any other.
#pragma once
#include <cstdint>
#include <initializer_list>

#include "../sdk/trml.h"

namespace tomb {

// The exe's table of callbacks and shared fields.
constexpr uint32_t IFACE_POLL       = 0x60;       // uint32 (void* block, int demo): the input poll, every loop of the game calls it
constexpr uint32_t IFACE_QUIT       = 0x98;       // int (): the game is to end
constexpr uint32_t IFACE_LEVEL      = 0x340;      // int32: the level loaded; the game asks it where New Game+ does not count
constexpr uint32_t IFACE_PLUS       = 0x354;      // uint8: New Game+, for the picture
constexpr uint32_t IFACE_SAVE       = 0x358;      // int32: the saved game to load, -1 none
constexpr uint32_t IFACE_FLAGS      = 0x854;      // uint8: bit 0 = the new graphics, where the bars and the ammo have other places
constexpr uint32_t IFACE_OUTFIT     = 0xA90;      // uint8: the outfit chosen for a challenge
constexpr uint32_t IFACE_CHALLENGE  = 0xA94;      // uint32: bit 0 a challenge is on, bit 4 another flag of it; the rest is not touched
constexpr uint32_t IFACE_COMPLETED  = 0xAA8;      // uint32[3], a game each: bit n = level n + 1 was completed. Challenge Mode's own
constexpr uint32_t IFACE_LOADED     = 0xAEC;      // int32: the game of the level loaded last, -1 none; then whether as a challenge, and in what outfit. With all of that
                                                  // and IFACE_LEVEL as they are now the game keeps the original graphics' textures it has, instead of loading the level's
constexpr uint32_t CHALLENGE_BITS   = 0x11;

constexpr uint32_t IN_BACK   = 0x200000;          // of the poll's result: out of a menu, past a film
constexpr int RING_TITLE     = 1;                 // the inventory's modes: on the title screen
constexpr int RING_DEAD      = 5;                 // and after Lara's death: the passport, which cannot be left with "back"
constexpr int PASSPORT_NEW   = 1;                 // the passport's page that starts a level
constexpr int START_NORMAL   = 1;
constexpr int TICKS          = 30;                // a second

// What Lara starts a level with: an entry per level. Ammo is uint16, shots and not boxes, also without the gun; the rest is uint8.
constexpr uint16_t GOT_LEVEL = 1, GOT_PISTOLS = 2;
constexpr int GUNS = 7;
struct Gun { uint16_t got; uint8_t ammo, box; };  // its flag, where its ammo is, how much a box (or the gun itself) brings
struct Kit {                                      // a new game's own start
    uint8_t guns;                                 // bit n = guns[n]
    uint16_t ammo[GUNS];
    uint8_t small_medi, large_medi, flares;
};

// What the game writes in the upper corners while one plays, in its lines (the screen has HUD_LINES), and the functions that do it.
constexpr int HUD_LINES = 240;
constexpr int ENEMY_LINE = 218, ENEMY_STEP = 14, ENEMIES = 4;   // the bars of the big enemies, at the bottom in the middle: where the first one begins, the others above it
struct Entry { uint32_t rva; uint8_t bytes[9], size; };         // a function, and its first instructions; 0: not in this game
enum { HEALTH, AIR, DASH, COLD, AMMO, BARS };
struct Bar {
    Entry   draw;                                 // called when it is drawn; that of the ammo always, int (): 1 = it is written
    uint8_t left[2], right[2];                    // where it ends, 0: not in this corner. [1]: with the new graphics
};

struct Chain { int first, last; };                // levels played one after the other from a start of their own

struct Game {
    uint32_t bit;
    int index;                                    // from 0
    uint32_t iface;                               // the exe's table
    uint32_t start_game;                          // int (int level, in II and III int type): plays it; returns what comes next: a level...
    uint8_t  start_bytes[6], start_size;
    int      level_done, level_mask;              // ...or, after one played to its end, this with its number in these bits
    uint32_t ring;                                // int (int mode): the inventory, and the title screen's
    uint8_t  ring_bytes[8], ring_size;
    uint32_t modify_start;                        // void (int level): the game's rules on what she starts it with
    uint32_t init_start;                          // void (): a new game: all the entries as they are at first
    uint32_t level_complete;                      // int32: not 0 = the level ends at the next tick
    uint32_t ring_choice;                         // int16: the object chosen in the ring
    int16_t  passport;                            // and the one that starts games
    uint32_t passport_page, passport_level;       // int32: its page; the level to start, from 0
    uint32_t ring_close;                          // int32: not 0 = the ring ends, as when the game is closed
    uint32_t title_again;                         // int32: not 0 = back to the title when the ring ends
    uint32_t level;                               // int32: the level being played
    uint32_t plus;                                // uint8: New Game+
    uint32_t level_timer;                         // int32: ticks played in this level; saved with the game
    // The entries.
    uint32_t start_info, start_stride, start_flags;
    uint32_t restart_info;                        // III: where Restart Level takes the entry of a region's first level from
    Gun      guns[GUNS];                          // in the order of items.h
    uint8_t  small_medi, large_medi, flares, flare_box, gun_status, gun_type;   // places in the entry; flares 0: none in this game
    Kit      kit, kit_plus;
    int      levels;
    Chain    chains[3];
    int      no_plus_first, no_plus_last;         // the levels where New Game+ does not count
    Chain    again[2];                            // started again with the entry of the level before; the others keep theirs
    uint32_t again_region;                        // bit n: level n, with the one at restart_info
    Bar      bars[BARS];
    Entry    enemy_bar;                           // void (int value, int index, int)
    int      ammo_room;                           // how far from the right edge the ammo can reach, in lines: 9999 A, in III 120/4
};

constexpr uint8_t MODIFY_BYTES[5] = {0x48, 0x89, 0x5C, 0x24, 0x08};   // how modify_start begins, in each

inline constexpr Game TR1 = {
    TRML_GAME_TR1, 0, 0x420D70, 0x17180, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20}, 6, 0x140, 0x3F, 0x1D690, {0x40, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x30}, 8, 0x3C0A0, 0x3C010,
    0x126284, 0x106B28, 0x47, 0x120D90, 0x120D94, 0x4FB55C, 0x120D08, 0x105AB8, 0x4F4BEA, 0x4F4BD0, 0x4F45CC, 0x30, 0x2C, 0,
    {{0x10, 6, 12}, {4, 2, 50}, {8, 4, 100}}, 8, 9, 0, 0, 0xB, 0xC,                        // shotgun, magnums, uzis
    {0, {}, 0, 0, 0}, {7, {60, 50, 100}, 0, 0, 0}, 19, {{1, 15}, {16, 17}, {18, 19}}, 16, 19,
    {{2, 15}, {17, 19}}, 0,
    {{{0x70BA0, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {}, {17, 17}}, {{0x71300, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {0, 17}, {31, 0}}, {}, {},
     {{0x1B5C0, {0x48, 0x81, 0xEC, 0x88}, 7}, {}, {40, 40}}},
    {0x70810, {0x4C, 0x8B, 0xDC, 0x55, 0x48, 0x83, 0xEC, 0x60}, 8}, 56};

inline constexpr Game TR2 = {
    TRML_GAME_TR2, 1, 0x434EB0, 0x25580, {0x48, 0x89, 0x5C, 0x24, 0x08}, 5, 0x600, 0xFF, 0x38810, {0x48, 0x89, 0x6C, 0x24, 0x18}, 5, 0x67AF0, 0x67A60,
    0x164C24, 0x13FF14, 0x78, 0x15F2A8, 0x15F2AC, 0x53969C, 0x15F1EC, 0x15F208, 0x532D46, 0x532D2C, 0x53272C, 0x30, 0x2C, 0,
    {{0x10, 6, 12}, {4, 2, 40}, {8, 4, 80}, {0x80, 0xC, 3}, {0x20, 8, 40}, {0x40, 0xA, 2}},   // shotgun, automatics, uzis, harpoon, M16, grenades
    0xE, 0xF, 0x11, 6, 0x12, 0x13,
    {1, {12}, 1, 1, 2}, {0x3F, {24, 80, 160, 12, 80, 4}, 0, 0, 2}, 23, {{1, 18}, {19, 23}}, 19, 23,
    {{2, 18}, {20, 22}}, 0,
    {{{0xA1E00, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {}, {17, 17}}, {{0xA2560, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {0, 17}, {31, 0}}, {}, {},
     {{0x365F0, {0x48, 0x81, 0xEC, 0x88}, 7}, {}, {54, 40}}},
    {0xA1A70, {0x4C, 0x8B, 0xDC, 0x55, 0x48, 0x83, 0xEC, 0x60}, 8}, 56};

inline constexpr Game TR3 = {
    TRML_GAME_TR3, 2, 0x496C58, 0x3CE00, {0x48, 0x89, 0x5C, 0x24, 0x18}, 5, 0x600, 0xFF, 0x4CBF0, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5, 0xA3A10, 0xA3920,
    0x1BE22C, 0x194D98, 0x91, 0x1B88E0, 0x1B88E4, 0x59B7E8, 0x1B8804, 0x1B882C, 0x594E54, 0x594E28, 0x5945E0, 0x40, 0x3C, 0x594DE0,
    {{0x10, 6, 12}, {4, 2, 10}, {8, 4, 40}, {0x100, 0xC, 3}, {0x20, 8, 60}, {0x40, 0xA, 1}, {0x80, 0xE, 2}},   // shotgun, Desert Eagle, uzis,
    0x10, 0x11, 0x13, 8, 0x19, 0x1A,                                                                           // harpoon, MP5, rockets, grenades
    {0, {}, 1, 1, 2}, {0x7F, {12, 10, 40, 3, 60, 1, 2}, 0, 0, 2}, 26, {{1, 20}, {21, 26}}, 20, 26,
    {{2, 20}, {22, 26}}, 1u << 5 | 1u << 9 | 1u << 13 | 1u << 16,
    {{{0xEEDF0, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {}, {17, 17}}, {{0xEF750, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {0, 17}, {31, 0}},
     {{0xEFC50, {0x40, 0x55, 0x48, 0x81, 0xEC, 0xA0}, 9}, {}, {45, 31}}, {{0xEFF10, {0x40, 0x55, 0x48, 0x81, 0xEC, 0xA0}, 9}, {0, 31}, {59, 0}},
     {{0x49FE0, {0x48, 0x81, 0xEC, 0x88}, 7}, {}, {0, 54}}},   // (with the old graphics the ammo is at the bottom right, above the clock)
    {0xEEA60, {0x4C, 0x8B, 0xDC, 0x55, 0x48, 0x83, 0xEC, 0x60}, 8}, 66};

constexpr const Game& game(uint32_t bit) { return bit == TRML_GAME_TR3 ? TR3 : bit == TRML_GAME_TR2 ? TR2 : TR1; }

inline const Game* now = &TR1;                    // the one that runs, and where its DLL is: set once, as the mod starts
inline uint8_t* base = nullptr;
template <class T> T& at(uint32_t rva) { return *reinterpret_cast<T*>(base + rva); }

inline bool has_plus(int level) { return level < now->no_plus_first || level > now->no_plus_last; }
inline bool is_plus(int level) { return at<volatile uint8_t>(now->plus) && has_plus(level); }   // of the one being played. Any thread

}  // namespace tomb
