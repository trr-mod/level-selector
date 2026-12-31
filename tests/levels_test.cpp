// The mod on the code of a game's own DLL (a copy, not started): levels_test <the game: 1, 2, 3> <its DLL>, in an empty folder.
// The game's functions for the title screen, for starting a level and for what Lara starts it with are the real ones; the ring
// of the inventory, the loading and the playing of a level and the exe's part are played by the test.
// Without arguments: only what needs no game.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../src/games.h"
#include "../src/items.h"
#include "../src/kit.h"
#include "../src/names.h"
#include "../src/start.h"
#include "build.h"
#include "check.h"
#include "hook.h"

extern "C" int trml_mod_init(const TrmlHost*, TrmlMod*);

// ---- a loader of our own ----

struct Row { TrmlRow row; double value; std::string text; bool enabled; std::string desc; };
static std::map<std::string, Row> g_rows;
static std::map<std::string, TrmlView> g_views;
static std::map<std::string, int> g_shows;           // how often a screen was asked for
static TrmlTickFn g_tick = nullptr;
static uint8_t* g_base = nullptr;
static int g_number = 1;
static uint32_t g_build = TRML_BUILD_STEAM;          // Steam's game or GOG's: that of the DLL build.ps1 has found
static std::string g_log, g_page;                    // the page's text under its title
static const char* g_language = "en";
static const TrmlHost kHost = {
    sizeof(TrmlHost), TRML_API,
    [](TrmlMod*, const char* t) { g_log += std::string(t) + "\n"; },
    [](TrmlMod*, const char*, const char* t, int32_t) { g_page = t; return 1; },
    [](TrmlMod*, const TrmlRow* r) {
        if (r->id) g_rows[r->id] = {*r, r->value, r->unit ? r->unit : "", true, r->desc ? r->desc : ""};
        return 1;
    },
    [](TrmlMod*, const char* id) { return g_rows.at(id).value; },
    [](TrmlMod*, const char* id, double v) { g_rows.at(id).value = v; return 1; },
    [](TrmlMod*, const char* id, const char* t) { g_rows.at(id).text = t; return 1; },
    [](TrmlMod*, const char* id, int on) { g_rows.at(id).enabled = on != 0; return 1; },
    [](TrmlMod*, TrmlTickFn f, void*) { g_tick = f; return 1; },
    [] { return 1; },
    [] { return uint32_t(1) << (g_number - 1); },
    [] { return g_base; },
    [] { return g_language; },
    [](TrmlMod*, const TrmlView* v) { g_views[v->id] = *v; return 1; },
    [](TrmlMod*, const char* id, int on) { g_shows[id] += on; return 1; },
    [](TrmlMod*, const char*, char*, int) { return 0; },
    nullptr,                                         // (the mod's hooks are ordinary functions: hook_kept)
    [](TrmlMod*, const char* en) { return strcmp(g_language, "it") || strcmp(en, "Levels completed:") ? en : "Livelli completati:"; },
    [](TrmlMod*, const char* id, const char* t) { (*id ? g_rows.at(id).desc : g_page) = t; return 1; },
    nullptr, nullptr, nullptr,
    [] { return g_build; },
    [](TrmlMod*, uint32_t rva, const uint8_t* expect, int32_t size, const void* fn, void** original, int32_t result) {
        return patch_entry(g_base + rva, expect, static_cast<size_t>(size), fn, original, result) ? 1 : 0;
    }};

static void press(int level, const char* key = nullptr) {   // or the key of this row
    if (key) return g_rows.at(key).row.on_press(g_rows.at(key).row.user, key);
    const Row& r = g_rows.at("level_" + std::to_string(level));
    r.row.on_press(r.row.user, r.row.id);
}

// ---- the game, and the exe's part ----

// Only for this test: the title screen; what is not run: some of the title's preparations, the statistics, the loading of a
// level, the playing of it; that the title's level is loaded; adding to the inventory, how many things
// are in it; the objects; what Lara has; the mode of the ring.
struct Places {
    uint32_t title;
    uint32_t skipped[2];
    uint32_t stats, load, play, title_loaded, inv_add, inv_count, objects, lara, ring_mode;
    int count, gun, ammo;                            // objects; the first gun after the pistols, its ammo: the others follow
    uint32_t read, read_end, same;                   // the reading of a level's file; its last instructions; whether it takes the level for the one loaded already
    uint32_t level_timer;                            // int32: ticks played in this level
    int completed;                                   // how it says that a level was played to its end, with its number
};
static constexpr Places PLACES[2][3] = {             // Steam's, GOG's
    {{0x42FB0, {0x8B2C0, 0x55230}, 0x487A0, 0x40F70, 0x174C0, 0x120DC0, 0x1F7D0, 0, 0x420DA0, 0x33E8E0, 0x108908, 191, 85, 89, 0x97900, 0x97DF8, 0x1C4540, 0x4F4BD0, 0x140},
     {0x75060, {0xBDB10, 0x86750}, 0x7DAF0, 0x6D9E0, 0x25840, 0x15F760, 0x3A650, 0x13FEDC, 0x45EF00, 0x37CA00, 0x142DA8, 265, 136, 143, 0xD3100, 0xD35F8, 0x2024A0, 0x532D2C, 0x600},
     {0xB1150, {0x10E290, 0xD0580}, 0xC4A50, 0xAEEE0, 0x3D170, 0x1B8D54, 0x4F2C0, 0x1933F8, 0x4C0D40, 0x3D6920, 0x196738, 376, 161, 169, 0x11A190, 0x11A638, 0x25C580, 0x594E28, 0x600}},
    {{0x430F0, {0x8B240, 0x55240}, 0x488B0, 0x410A0, 0x17470, 0x11FE80, 0x1F6A0, 0, 0x41FE60, 0x33D9A0, 0x107908, 191, 85, 89, 0x97750, 0x97C48, 0x1C3600, 0x4F3C90, 0x140},
     {0x75600, {0xBDF40, 0x86C10}, 0x7DFF0, 0x6DFF0, 0x25770, 0x15E820, 0x3A690, 0x13EEDC, 0x45DFC0, 0x37BAC0, 0x141DA8, 265, 136, 143, 0xD2E60, 0xD3358, 0x201560, 0x531DEC, 0x600},
     {0xAF7B0, {0x10C5E0, 0xCE990}, 0xC2FD0, 0xAD550, 0x3D010, 0x1B5E14, 0x4EFF0, 0x1903F8, 0x4BDE00, 0x3D39E0, 0x193738, 376, 161, 169, 0x1183F0, 0x118898, 0x259640, 0x591EE8, 0x600}}};
// Into the reading of a level's file: it has decided that, and nothing is read yet. In Steam's, in GOG's.
static uint32_t read_decided() { return g_build == TRML_BUILD_GOG ? 0x9A : 0x9C; }
static constexpr uint32_t START_TYPE = 0x344;       // of the exe's table
static const Places* P;
static const tomb::Game* G;
static uint8_t g_table[0x1000];
template <class T> static T& mem(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
template <class T> static T& field(uint32_t at) { return *reinterpret_cast<T*>(g_table + at); }

static int g_quit = 0, g_polls = 0, g_backs = 0;
static uint32_t exe_poll(void*, int) { ++g_polls; return 0; }

// As the loader does it (tr-mod-loader, core/game.cpp): it wraps the poll whenever it finds another there.
using PollFn = uint32_t (*)(void*, int);
static PollFn g_loader_poll, g_loader_first;
static uint32_t loader_poll(void* b, int d) {
    static int depth = 0;
    if (depth) return g_loader_first(b, d);
    ++depth;
    const uint32_t f = g_loader_poll(b, d);
    --depth;
    return f;
}
static void loader_wraps() {
    PollFn& slot = field<PollFn>(tomb::IFACE_POLL);
    if (slot == loader_poll) return;
    if (!g_loader_first) g_loader_first = slot;
    g_loader_poll = slot;
    slot = loader_poll;
}
// The player goes to another of the three games and comes back: its loader wraps the same entry, and this one's finds that one there.
// Meanwhile what this game had put there is called too, through it.
static PollFn g_other_poll;
static uint32_t other_loader(void* b, int d) { return g_other_poll(b, d); }
static void another_game_and_back() {
    PollFn& slot = field<PollFn>(tomb::IFACE_POLL);
    loader_wraps();
    g_other_poll = slot;
    slot = other_loader;
    for (int i = 0; i < 3; ++i) slot(nullptr, 0);
    loader_wraps();
}
// The loader has read the entry just before the mod wraps it, and writes it just after: the mod is not called any more.
static void loader_was_faster() {
    g_loader_poll = g_loader_first;
    field<PollFn>(tomb::IFACE_POLL) = loader_poll;
}

struct Script {                                      // what the player does
    int turns = 3;                                   // of the ring or the level, if nothing ends it
    int press_at = -1, level = 0;                    // presses a level's button at this turn
    bool menu = false;                               // of a level: with the inventory open, which is left with "back"
    bool dead = false;                               // of a level: Lara is, and the passport is open
    int result = 0;                                  // of the level
    const char* key = nullptr;                       // instead of the button: this key's row
    bool lost = false;                               // the mod is out of the poll when it is pressed
    bool own_again = false;                          // the game's own Restart Level is chosen, in the passport after her death
};
static Script g_do;
static int g_loaded = -1, g_kept = 0;                // the level loaded last; how long the ring or the level went on after the press
static std::vector<uint8_t> g_start;                 // the entry she started the level with
static bool g_same = false;                          // the game took it for the one loaded already: it leaves the original graphics' textures as they are

static bool poll() {
    loader_wraps();
    const bool back = field<PollFn>(tomb::IFACE_POLL)(nullptr, 0) & tomb::IN_BACK;
    g_backs += back;
    return back;
}
static int ring(int mode) {
    CHECK(mode == (g_do.dead ? tomb::RING_DEAD : tomb::RING_TITLE));
    mem<int32_t>(G->ring_close) = 0;
    mem<int16_t>(G->ring_choice) = -1;
    g_kept = 0;
    for (int i = 0; i < g_do.turns || g_do.press_at >= 0; ++i) {
        poll();
        if (i == g_do.press_at && g_do.lost) loader_was_faster();
        if (i == g_do.press_at) press(g_do.level, g_do.key);
        if (mem<int32_t>(G->ring_close)) break;
        if (i > g_do.press_at && ++g_kept > 5) break;
    }
    if (g_do.own_again) {
        mem<int16_t>(G->ring_choice) = G->passport;
        mem<int32_t>(G->passport_page) = tomb::PASSPORT_NEW;
        return 1;
    }
    return g_do.dead && mem<int32_t>(G->ring_close) ? 0x700 : 0;
}
static int load(int level, int) {
    g_loaded = level;
    // The game's own decision, then what it writes down for the next one.
    reinterpret_cast<int (*)(const char*, int)>(g_base + P->read)("", level);
    g_same = mem<int32_t>(P->same) != 0;
    field<int32_t>(tomb::IFACE_LOADED) = g_number - 1;
    field<uint32_t>(tomb::IFACE_LOADED + 4) = field<uint32_t>(tomb::IFACE_CHALLENGE) & 1;
    field<int32_t>(tomb::IFACE_LOADED + 8) = field<int32_t>(0x348);
    field<int32_t>(tomb::IFACE_LEVEL) = level;
    mem<int32_t>(G->level_complete) = 0;
    field<int32_t>(tomb::IFACE_SAVE) = -1;           // (a saved game to load would be read next: there is none here)
    const uint8_t* e = g_base + G->start_info + level * G->start_stride;
    g_start.assign(e, e + G->start_stride);
    return 1;
}
static int play(int) {
    if (g_do.own_again) {
        g_do.dead = true;
        reinterpret_cast<int (*)(int)>(g_base + G->ring)(tomb::RING_DEAD);
        mem<int32_t>(G->level_complete) = 0;
        mem<int32_t>(P->ring_mode) = tomb::RING_DEAD;
        return 0;
    }
    if (g_do.dead) return reinterpret_cast<int (*)(int)>(g_base + G->ring)(tomb::RING_DEAD);
    bool menu = false;
    g_kept = 0;
    for (int i = 0; i < g_do.turns || g_do.press_at >= 0; ++i) {
        const bool back = poll();
        if (i == g_do.press_at) {
            menu = g_do.menu;
            if (g_do.lost) loader_was_faster();
            press(g_do.level, g_do.key);
        }
        if (menu) {
            if (back) menu = false;
            Sleep(20);
            if (i > g_do.press_at && ++g_kept > 100) break;
            continue;
        }
        g_tick(nullptr, TRML_TICK_PRE);
        g_tick(nullptr, TRML_TICK_POST);
        if (mem<int32_t>(G->level_complete)) break;
        if (i > g_do.press_at && ++g_kept > 100) break;
    }
    mem<int32_t>(G->level_complete) = 1;             // (she got to its end)
    return g_do.result;
}

static int title(const Script& s) {
    g_do = s;
    field<int32_t>(START_TYPE) = 0;
    return reinterpret_cast<int (*)()>(g_base + P->title)();
}
static int start_game(int level, const Script& s = {}, int type = 1) {
    g_do = s;
    field<int32_t>(START_TYPE) = type;               // (II and III do it where they run the level's script)
    return reinterpret_cast<int (*)(int, int)>(g_base + G->start_game)(level, type);
}

static uint16_t u16(const std::vector<uint8_t>& e, int at) { uint16_t v; memcpy(&v, &e[at], 2); return v; }
static uint16_t flags() { return u16(g_start, static_cast<int>(G->start_flags)); }
static bool only_pistols() {                         // (none in Natla's Mines, where the story has taken them)
    bool ok = (flags() & tomb::GOT_LEVEL) && !(flags() & tomb::GOT_PISTOLS) == (g_number == 1 && g_loaded == 13);
    for (const auto& g : G->guns) ok &= !g.got || (!(flags() & g.got) && !u16(g_start, g.ammo));
    return ok && !g_start[G->small_medi] && !g_start[G->large_medi] && (!G->flares || !g_start[G->flares]);
}
static bool has(const tomb::Kit& k) {                // starts with this and nothing else
    bool ok = g_start[G->small_medi] == k.small_medi && g_start[G->large_medi] == k.large_medi && (!G->flares || g_start[G->flares] == k.flares);
    for (int i = 0; i < tomb::GUNS; ++i)
        if (const auto& g = G->guns[i]; g.got) ok &= !!(flags() & g.got) == (k.guns >> i & 1) && u16(g_start, g.ammo) == k.ammo[i];
    return ok;
}
// Asks for the level on the title screen, and starts it as the game's main loop does.
static void from_title(int level, int game, int resources) {
    g_rows.at("game").value = game;
    g_rows.at("resources").value = resources;
    g_loaded = -1;
    const int to = title({.press_at = 2, .level = level});
    CHECK(to == level);
    CHECK(g_kept <= 1);
    CHECK(start_game(to) != level);                  // (it is not started again and again)
    CHECK(g_loaded == level && !g_same);
}

static void stub(uint32_t rva, const void* fn) {
    DWORD old;
    VirtualProtect(g_base + rva, 32, PAGE_EXECUTE_READWRITE, &old);
    jump_to(g_base + rva, fn);
}

static void on_the_game(const wchar_t* file) {
    g_build = build_of(g_number);
    P = &PLACES[g_build == TRML_BUILD_GOG][g_number - 1];
    G = &tomb::game(uint32_t(1) << (g_number - 1), g_build);
    CHECK(CopyFileW(file, L"game.dll", TRUE));
    wchar_t path[MAX_PATH];
    GetFullPathNameW(L"game.dll", MAX_PATH, path, nullptr);
    g_base = reinterpret_cast<uint8_t*>(LoadLibraryW(path));
    CHECK(g_base);
    if (!g_base) return;
    mem<uint8_t*>(G->iface) = g_table;
    for (uint32_t i = 0; i < 0x340; i += 8) field<int (*)()>(i) = [] { return 0; };
    field<PollFn>(tomb::IFACE_POLL) = exe_poll;
    field<int (*)()>(tomb::IFACE_QUIT) = [] { return g_quit; };
    field<int32_t>(tomb::IFACE_SAVE) = -1;
    field<int32_t>(tomb::IFACE_LEVEL) = -1;
    field<int (*)()>(0x18) = [] { return g_number - 1; };   // which game it is
    mem<int32_t>(P->title_loaded) = 1;
    const void* nothing = reinterpret_cast<const void*>(+[] {});
    for (const uint32_t s : P->skipped) stub(s, nothing);
    stub(P->stats, nothing);
    stub(P->load, reinterpret_cast<const void*>(load));
    stub(P->play, reinterpret_cast<const void*>(play));
    stub(P->read + read_decided(), g_base + P->read_end);
    // The ring after its first instructions, which the mod's hook checks and keeps: I's have moved the stack.
    static constexpr uint8_t undo[] = {0x48, 0x83, 0xC4, 0x30, 0x5F, 0x5E, 0x5D};
    uint8_t* after = g_base + G->ring + G->ring_size;
    stub(G->ring + G->ring_size + (g_number == 1 ? sizeof undo : 0), reinterpret_cast<const void*>(ring));
    if (g_number == 1) memcpy(after, undo, sizeof undo);

    CHECK(trml_mod_init(&kHost, nullptr) == 1);
    CHECK(g_rows.count("level_" + std::to_string(G->levels)) == 1 && !g_rows.count("level_" + std::to_string(G->levels + 1)));
    for (int i = 1; i <= G->levels; ++i) CHECK(!g_rows.at("level_" + std::to_string(i)).enabled && g_rows.at("level_" + std::to_string(i)).desc.empty());
    CHECK(g_page == "Starts any level you have completed, from its beginning.");
    const std::string about = g_page + "\nThe game you are playing is left without being saved.\n", count = " / " + std::to_string(G->levels);

    loader_wraps();                                  // (a moment after the game starts, long before the title screen)

    // The first time on the title screen: nothing completed, nothing starts.
    uint32_t& done = field<uint32_t>(tomb::IFACE_COMPLETED + 4 * static_cast<uint32_t>(g_number - 1));
    CHECK(title({.press_at = 1, .level = 2}) != 2);
    CHECK(g_shows["leave"] == 0);
    CHECK(g_page == about + "Levels completed: 0" + count);
    done = 0b1011;
    CHECK(title({}) != 2);
    CHECK(g_rows.at("level_1").enabled && g_rows.at("level_2").enabled && !g_rows.at("level_3").enabled && g_rows.at("level_4").enabled);
    CHECK(g_page == about + "Levels completed: 3" + count && !g_rows.count("done"));
    CHECK(g_rows.at("level_1").desc.empty() && g_rows.at("level_3").desc.empty());
    g_language = "it";                               // the game's language is changed: the same is said in the new one
    CHECK(title({}) != 2 && g_page == about + "Livelli completati: 3" + count);
    g_language = "en";
    CHECK(title({}) != 2 && g_page == about + "Levels completed: 3" + count);
    CHECK(title({.press_at = 1, .level = 3}) != 3);
    field<uint32_t>(tomb::IFACE_COMPLETED + 4 * static_cast<uint32_t>(g_number % 3)) = 0xFFFFFFFF;   // another game's
    CHECK(title({}) != 2 && !g_rows.at("level_3").enabled);
    done = (1u << G->levels) - 1;

    // Every level, with each of the resources; a challenge chosen before is over.
    int guns_seen = 0, more = 0;
    for (int l = 1; l <= G->levels; ++l)
        for (int plus = 0; plus < 2; ++plus) {
            const bool counts = plus && (l < G->no_plus_first || l > G->no_plus_last);
            std::vector<uint8_t> normal;
            for (const int r : {kit::MINIMUM, kit::NORMAL, kit::MAXIMUM}) {
                field<uint32_t>(tomb::IFACE_CHALLENGE) = 0x33;
                field<uint8_t>(tomb::IFACE_OUTFIT) = 5;
                from_title(l, plus, r);
                CHECK((field<uint32_t>(tomb::IFACE_CHALLENGE) & tomb::CHALLENGE_BITS) == 0 && field<uint8_t>(tomb::IFACE_OUTFIT) == 0);
                CHECK(mem<uint8_t>(G->plus) == counts);
                if (r == kit::MINIMUM) CHECK(only_pistols());
                if (r == kit::NORMAL) normal = g_start;
                if (r == kit::NORMAL && l == 1) CHECK(has(counts ? G->kit_plus : G->kit));
                if (r == kit::NORMAL) guns_seen |= flags();
                if (r != kit::MAXIMUM) continue;
                for (const auto& g : G->guns)
                    if (g.got) CHECK(u16(g_start, g.ammo) >= u16(normal, g.ammo) && ((flags() & g.got) || !(u16(normal, static_cast<int>(G->start_flags)) & g.got)));
                CHECK(g_start[G->small_medi] >= normal[G->small_medi] && g_start[G->large_medi] >= normal[G->large_medi]);
                more += g_start != normal;
            }
        }
    for (const auto& g : G->guns) CHECK(!g.got || (guns_seen & g.got));
    CHECK(more > G->levels);
    CHECK(done == (1u << G->levels) - 1);

    // A sum by hand: the second level has what the first one's level holds, with what a new game gives.
    from_title(2, 0, kit::NORMAL);
    const kit::Items& one = g_number == 3 ? kit::TR3_ITEMS[0] : g_number == 2 ? kit::TR2_ITEMS[0] : kit::TR1_ITEMS[0];
    CHECK(g_start[G->small_medi] == G->kit.small_medi + one.level[14] && g_start[G->large_medi] == G->kit.large_medi + one.level[15]);

    // Started again: from the entry of the level before, as the game does it. What is left behind after another level is chosen.
    const auto restart = [](int l) {
        const uint8_t* from = g_base + (G->restart_info && (l == 5 || l == 9 || l == 13 || l == 16) ? G->restart_info : G->start_info + (l - 1) * G->start_stride);
        memcpy(g_base + G->start_info + l * G->start_stride, from, G->start_stride);
        start_game(l);
    };
    for (const int l : {1, 5, 9}) {
        from_title(l, 1, kit::MINIMUM);
        if (l > 1) restart(l);
        else start_game(l);
        CHECK(only_pistols());
    }
    from_title(5, 0, kit::MAXIMUM);
    const auto first = g_start;
    restart(5);
    CHECK(g_start == first);
    from_title(1, 0, kit::MINIMUM);
    title({});
    reinterpret_cast<void (*)()>(g_base + G->init_start)();
    start_game(1);                                   // a new game of the player's own
    CHECK(has(G->kit));
    // While playing: the level ends and the chosen one is next, with the inventory open too; no level is completed by it.
    done = 0b11011;
    g_rows.at("game").value = 0;
    g_rows.at("resources").value = kit::NORMAL;
    for (const bool menu : {false, true})
        for (const int result : {0, 0x500 - 0x400 * (g_number == 1)}) {
            g_backs = 0;
            CHECK(start_game(3, {.press_at = 2, .level = 2, .menu = menu, .result = result}) == 2);
            CHECK(g_loaded == 3 && g_kept < 100 && (g_backs > 0) == menu && done == 0b11011);
            CHECK(mem<int32_t>(G->level_complete) == 0);
            start_game(2);
            CHECK(g_loaded == 2 && !g_same && g_start[G->small_medi] == G->kit.small_medi + one.level[14]);
        }
    CHECK(start_game(3, {.press_at = 2, .level = 2, .dead = true}) == 2 && g_kept <= 1 && mem<int32_t>(G->ring_close) == 0);
    start_game(2);
    CHECK(!g_same);
    CHECK(start_game(3, {.press_at = 2, .level = 3, .menu = false}) != 3);    // (not completed: goes on)
    CHECK(g_kept >= 100);
    CHECK(start_game(2, {.press_at = 2, .level = 2}) == 2);                    // the one being played, from its beginning
    start_game(2);

    // The mod has fallen out of the poll, and does not know: what is chosen is started all the same, and at once.
    for (int i = 0; i < 2; ++i) {
        another_game_and_back();
        CHECK(title({.press_at = 2, .level = 2}) == 2 && g_kept <= 1);
        start_game(2);
        CHECK(g_loaded == 2 && !g_same);
    }
    CHECK(title({.press_at = 2, .level = 4, .lost = true}) == 4 && g_kept <= 1);
    CHECK(start_game(4, {.press_at = 2, .level = 2, .menu = true, .lost = true}) == 2 && g_kept < 100);
    CHECK(start_game(2, {.press_at = 2, .level = 1, .lost = true}) == 1 && g_kept < 100);
    CHECK(start_game(1, {.press_at = 2, .level = 2, .dead = true, .lost = true}) == 2 && g_kept <= 1);
    CHECK(start_game(2, {.press_at = 2, .menu = true, .key = "again", .lost = true}) == 2 && g_kept < 100);
    CHECK(start_game(2, {.press_at = 2, .dead = true, .key = "again", .lost = true}) == 2 && g_kept <= 1);
    start_game(2);

    // The key that starts the level again: the same as the game's own Restart Level, byte for byte, in every level.
    const size_t all = G->start_stride * (G->restart_info ? 33 : 32);   // (III has one more, for the regions)
    uint8_t* const entries = g_base + G->start_info;
    for (const int plus : {0, 1})
        for (int l = 1; l <= G->levels; ++l) {
            std::vector<uint8_t> was(all);
            for (size_t i = 0; i < all; ++i) was[i] = static_cast<uint8_t>(i * 7 + i / 48 + 13 * static_cast<size_t>(l));
            std::vector<uint8_t> own[2], kept[2];
            for (const int mod : {0, 1}) {
                memcpy(entries, was.data(), all);
                mem<uint8_t>(G->plus) = field<uint8_t>(tomb::IFACE_PLUS) = static_cast<uint8_t>(plus);
                field<uint32_t>(tomb::IFACE_CHALLENGE) = 0x33;
                g_kept = 0;
                CHECK(start_game(l, mod ? Script{.press_at = 2, .menu = l % 2 == 0, .key = "again"} : Script{.own_again = true}) == l);
                CHECK(g_kept < 100 && mem<int32_t>(G->level_complete) == 0 && field<uint32_t>(tomb::IFACE_CHALLENGE) == 0x33);
                CHECK(mem<uint8_t>(G->plus) == plus);
                own[mod].assign(entries, entries + all);
                mem<int32_t>(P->level_timer) = 500;
                if (mod) {                           // the films before it: "back" is pressed and let go, until the level loads
                    const bool a = poll(), b = poll(), c = poll();
                    CHECK(a != b && b != c);
                }
                start_game(l);
                CHECK(g_loaded == l && g_same && mem<int32_t>(P->level_timer) == 0);   // (here it is the one loaded, and quickly there)
                CHECK(!poll() && !poll());
                kept[mod] = g_start;
            }
            CHECK(own[0] == own[1] && kept[0] == kept[1]);
        }
    field<uint32_t>(tomb::IFACE_CHALLENGE) = 0;
    done = (1u << G->levels) - 1;
    for (const int r : {kit::MINIMUM, kit::MAXIMUM}) {   // of a level chosen in the menu: with the same resources
        from_title(6, 0, r);
        const auto had = g_start;
        CHECK(start_game(6, {.press_at = 1, .key = "again"}) == 6);
        start_game(6);
        CHECK(g_start == had);
    }
    // With the resources chosen last, also in the levels after it, with the key and with the game's own Restart Level.
    const auto choose = [](int r) {                  // as the menu does it: the mod hears of it
        const TrmlRow& row = g_rows.at("resources").row;
        g_rows.at("resources").value = r;
        CHECK(row.on_change != nullptr);
        row.on_change(row.user, row.id, r);
    };
    const auto again = [](int l, bool own) {         // gives what she starts it with
        CHECK(start_game(l, own ? Script{.own_again = true} : Script{.press_at = 1, .key = "again"}) == l);
        start_game(l);
        return g_start;
    };
    std::vector<std::vector<uint8_t>> starts[2];     // of each level, with each of the resources: a new game, New Game+
    for (const int plus : {0, 1})
        for (int l = 1; l <= G->levels; ++l)
            for (const int r : {kit::MINIMUM, kit::NORMAL, kit::MAXIMUM}) {
                from_title(l, plus, r);
                starts[plus].push_back(g_start);
            }
    const auto of = [&](int l, int plus, int r) -> const std::vector<uint8_t>& { return starts[plus][static_cast<size_t>((l - 1) * 3 + r)]; };
    // (What she carries. The rest, like the statistics of the level before, comes along as it does in the game.)
    std::vector<bool> carried(G->start_stride);
    for (const int i : {0, 1, int(G->small_medi), int(G->large_medi), int(G->gun_status), int(G->gun_type), int(G->start_flags), int(G->start_flags) + 1}) carried[static_cast<size_t>(i)] = true;
    if (G->flares) carried[G->flares] = true;
    for (const auto& g : G->guns) if (g.got) carried[g.ammo] = carried[g.ammo + 1u] = true;
    const auto carries = [&](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
        for (size_t i = 0; i < a.size(); ++i)
            if (carried[i] && a[i] != b[i]) return false;
        return true;
    };
    for (const int plus : {0, 1})
        for (int l = 1; l <= G->levels; ++l)
            for (const bool own : {false, true}) {
                from_title(l, plus, kit::NORMAL);
                CHECK(again(l, own) == of(l, plus, kit::NORMAL));
                for (const int r : {kit::MAXIMUM, kit::MINIMUM, kit::NORMAL, kit::MINIMUM, kit::MAXIMUM}) {
                    choose(r);
                    CHECK(again(l, own) == of(l, plus, r));
                    CHECK(again(l, own) == of(l, plus, r));
                }
                if (l == G->levels || G->no_plus_first == l + 1) continue;
                // The next one, with little left and some statistics of this one; the entries as the game leaves them.
                uint8_t* const e = g_base + G->start_info + l * G->start_stride;
                memset(e, 0x55, G->start_stride);
                const uint16_t flags = tomb::GOT_LEVEL | tomb::GOT_PISTOLS;
                memcpy(e + G->start_flags, &flags, sizeof flags);
                memcpy(e + G->start_stride, e, G->start_stride);
                if (G->restart_info) memcpy(g_base + G->restart_info, e, G->start_stride);
                start_game(l + 1);
                const auto had = g_start;            // (what the game makes of it)
                bool first = false;
                for (const auto& c : G->chains) first |= c.first == l + 1;   // (there it gives what it always does)
                CHECK(first || !carries(had, of(l + 1, plus, kit::MAXIMUM)));
                const auto next = again(l + 1, own);
                CHECK(carries(next, of(l + 1, plus, kit::MAXIMUM)));
                for (size_t i = 0; i < next.size(); ++i) CHECK(carried[i] || next[i] == had[i]);
                choose(kit::MINIMUM);
                CHECK(carries(again(l + 1, own), of(l + 1, plus, kit::MINIMUM)));
            }
    // Not in a game that has not begun here, nor after a saved one is loaded, nor in a challenge: what she had.
    const auto theirs = [&](int l, const char* what) {
        for (const bool own : {false, true}) {
            std::vector<uint8_t> had(G->start_stride, 0x21);
            const uint16_t flags = tomb::GOT_LEVEL | tomb::GOT_PISTOLS;
            memcpy(&had[G->start_flags], &flags, sizeof flags);
            for (const int i : {l - 1, l}) memcpy(g_base + G->start_info + i * G->start_stride, had.data(), had.size());
            if (G->restart_info) memcpy(g_base + G->restart_info, had.data(), had.size());
            const auto has_now = again(l, own);
            bool same = has_now[G->small_medi] == 0x21 && has_now[G->large_medi] == 0x21;
            for (const auto& g : G->guns) same &= !g.got || u16(has_now, g.ammo) == 0x2121;
            if (!same) printf("%s, %d\n", what, own);
            CHECK(same);
        }
    };
    from_title(4, 0, kit::MAXIMUM);
    title({});
    theirs(3, "a new game after the title screen");
    for (const bool by_exe : {false, true}) {
        from_title(4, 0, kit::MAXIMUM);
        if (by_exe) field<int32_t>(tomb::IFACE_SAVE) = 2;
        start_game(g_number == 1 && !by_exe ? 25 : 4, {}, by_exe ? 1 : 2);
        theirs(4, "a saved game");
    }
    choose(kit::NORMAL);                             // (while she plays that one: from now on)
    CHECK(carries(again(4, false), of(4, 0, kit::NORMAL)) && carries(again(4, true), of(4, 0, kit::NORMAL)));
    from_title(4, 0, kit::MAXIMUM);
    field<uint32_t>(tomb::IFACE_CHALLENGE) = 1;      // (the game has rules of its own there)
    g_log.clear();
    for (const bool own : {false, true}) again(4, own);
    CHECK(g_log.find("level 4 again") != std::string::npos && g_log.find("with resources") == std::string::npos);
    field<uint32_t>(tomb::IFACE_CHALLENGE) = 0;
    title({});
    from_title(6, 0, kit::MAXIMUM);
    CHECK(start_game(6, {.press_at = 1, .dead = true, .key = "again"}) == 6 && g_kept <= 1 && mem<int32_t>(G->ring_close) == 0);
    start_game(6);
    CHECK(title({.press_at = 1, .key = "again"}) != 6 && g_kept > 5);              // (nor on the title screen)
    CHECK(start_game(0, {.press_at = 1, .key = "again"}) != 0 || g_kept >= 100);   // (not at home)
    g_rows.at("resources").value = kit::NORMAL;
    done = 0b11011;

    // The game is closed meanwhile; a saved game is loaded: neither is touched.
    g_quit = 1;
    CHECK(start_game(3, {.press_at = 2, .level = 2}) != 2);
    CHECK(title({.press_at = 2, .level = 2}) != 2);
    g_quit = 0;
    title({.turns = 1});                             // (asked for long ago, and still: it is started now)
    start_game(2);
    if (g_number > 1) {
        std::vector<uint8_t> e(G->start_stride, 7);
        memcpy(g_base + G->start_info + 4 * G->start_stride, e.data(), e.size());
        start_game(4, {}, 2);
        CHECK(g_start == e);
    }

    // The menu closes: its screen that shows nothing is asked for at each press, is ready, and closes.
    const TrmlView& leave = g_views.at("leave");
    CHECK(g_shows["leave"] > 20);
    title({.press_at = 0, .level = 1});
    CHECK(leave.place(leave.user, 1920, 1080, nullptr) == 1);
    Sleep(600);
    CHECK(leave.place(leave.user, 1920, 1080, nullptr) == 0);

    // A level played to its end is that for the game too, which HUD Enhanced waits for: its answer goes through as it is.
    done = (1u << G->levels) - 1;
    for (int l = 1; l <= G->levels; ++l) CHECK(start_game(l) == (P->completed | l));
    CHECK(g_polls > 0 && g_log.find("not started") == std::string::npos);

    // How much a box of ammo brings, and a gun, in the game itself.
    for (int i = 0; i < P->count; ++i) mem<uint8_t>(P->objects + 0x900 * static_cast<uint32_t>(i) + 0x56) |= 1;
    mem<uint8_t>(G->plus) = field<uint8_t>(tomb::IFACE_PLUS) = 0;
    if (P->inv_count) mem<uint16_t>(P->inv_count) = 0;
    const auto gained = [](int object, int by) {     // of what Lara has, one number is so much more
        std::vector<int32_t> was(0x100);
        memcpy(was.data(), g_base + P->lara, 0x400);
        reinterpret_cast<int (*)(int)>(g_base + P->inv_add)(object);
        for (int i = 0; i < 0x100; ++i)
            if (mem<int32_t>(P->lara + static_cast<uint32_t>(i) * 4) - was[static_cast<size_t>(i)] == by) return true;
        return false;
    };
    for (int i = 0; i < tomb::GUNS; ++i) {
        if (!G->guns[i].got) continue;
        CHECK(gained(P->gun + i, G->guns[i].box));
        CHECK(gained(P->ammo + i, G->guns[i].box));
    }
    if (g_failed) printf("%s\n", g_log.c_str());
}

// The table of what the levels hold: something in it everywhere, and no more than there can be.
static void tables() {
    for (const tomb::Game* g : {&tomb::TR1, &tomb::TR2, &tomb::TR3, &tomb::TR1_GOG, &tomb::TR2_GOG, &tomb::TR3_GOG}) {
        std::vector<uint8_t> e(g->start_stride);
        for (int l = 1; l <= g->levels; ++l)
            for (const int r : {kit::MINIMUM, kit::NORMAL, kit::MAXIMUM}) {
                kit::fill(*g, e.data(), l, false, static_cast<kit::Resources>(r));
                CHECK((u16(e, static_cast<int>(g->start_flags)) & 3) == 3 && u16(e, 0) == 1000);
                CHECK(e[g->small_medi] < 150 && e[g->large_medi] < 100);
                bool first = false;
                for (const auto& c : g->chains) first |= c.first == l;
                if (r != kit::MINIMUM && !first) CHECK(e[g->small_medi] > 0);
            }
    }
}

int wmain(int argc, wchar_t** argv) {
    tables();
    if (argc >= 3) {
        g_number = argv[1][0] - L'0';
        on_the_game(argv[2]);
    }
    const int code = finish();
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));   // (the game's DLL is not asked to clean up)
}
