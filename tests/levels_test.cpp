// The mod on the code of a game's own DLL (a copy, not started): levels_test <the game: 1, 2, 3> <its DLL>, in an empty folder.
// The game's functions for the title screen, for starting a level and for what Lara starts it with are the real ones; the ring
// of the inventory, the loading and the playing of a level and the exe's part are played by the test.
// Without arguments: only what needs no game.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "../src/bars.h"
#include "../src/best.h"
#include "../src/games.h"
#include "../src/items.h"
#include "../src/kit.h"
#include "../src/names.h"
#include "../src/start.h"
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
static std::string g_log;
static const char* g_language = "en";
static const TrmlHost kHost = {
    sizeof(TrmlHost), TRML_API,
    [](TrmlMod*, const char* t) { g_log += std::string(t) + "\n"; },
    [](TrmlMod*, const char*, const char*, int32_t) { return 1; },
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
    [](TrmlMod*, uint32_t rva, const uint8_t* expect, int32_t size, const void* fn, void** original) {
        return patch_entry(g_base + rva, expect, static_cast<size_t>(size), fn, original) ? 1 : 0;
    },
    [](TrmlMod*, const char* en) { return !strcmp(g_language, "it") && !strcmp(en, "New game") ? "Nuova partita" : en; },
    [](TrmlMod*, const char* id, const char* t) { g_rows.at(id).desc = t; return 1; }};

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
};
static constexpr Places PLACES[] = {
    {0x42FB0, {0x8B2C0, 0x55230}, 0x487A0, 0x40F70, 0x174C0, 0x120DC0, 0x1F7D0, 0, 0x420DA0, 0x33E8E0, 0x108908, 191, 85, 89, 0x97900, 0x97DF8, 0x1C4540},
    {0x75060, {0xBDB10, 0x86750}, 0x7DAF0, 0x6D9E0, 0x25840, 0x15F760, 0x3A650, 0x13FEDC, 0x45EF00, 0x37CA00, 0x142DA8, 265, 136, 143, 0xD3100, 0xD35F8, 0x2024A0},
    {0xB1150, {0x10E290, 0xD0580}, 0xC4A50, 0xAEEE0, 0x3D170, 0x1B8D54, 0x4F2C0, 0x1933F8, 0x4C0D40, 0x3D6920, 0x196738, 376, 161, 169, 0x11A190, 0x11A638, 0x25C580}};
static constexpr uint32_t READ_DECIDED = 0x9C;       // into it: it has decided that, and nothing is read yet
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

struct Script {                                      // what the player does
    int turns = 3;                                   // of the ring or the level, if nothing ends it
    int press_at = -1, level = 0;                    // presses a level's button at this turn
    bool menu = false;                               // of a level: with the inventory open, which is left with "back"
    bool dead = false;                               // of a level: Lara is, and the passport is open
    int result = 0;                                  // of the level
    const char* key = nullptr;                       // instead of the button: this key's row
    int time = 0;                                    // of the level, in ticks, as it ends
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
        if (i == g_do.press_at) press(g_do.level, g_do.key);
        if (mem<int32_t>(G->ring_close)) break;
        if (i > g_do.press_at && ++g_kept > 5) break;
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
    const uint8_t* e = g_base + G->start_info + level * G->start_stride;
    g_start.assign(e, e + G->start_stride);
    return 1;
}
static int play(int) {
    if (g_do.time) mem<int32_t>(G->level_timer) = g_do.time;
    if (g_do.dead) return reinterpret_cast<int (*)(int)>(g_base + G->ring)(tomb::RING_DEAD);
    bool menu = false;
    g_kept = 0;
    if (g_do.own_again) {
        mem<int32_t>(G->level_complete) = 0;
        mem<int32_t>(P->ring_mode) = tomb::RING_DEAD;
        mem<int16_t>(G->ring_choice) = G->passport;
        mem<int32_t>(G->passport_page) = 1;
        return 0;
    }
    for (int i = 0; i < g_do.turns || g_do.press_at >= 0; ++i) {
        const bool back = poll();
        if (i == g_do.press_at) {
            menu = g_do.menu;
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

// The game's functions that draw the bars, after the instructions the mod's hooks keep: what those did to the stack is undone.
static int64_t g_given[3];
static int g_ammo = 0;                               // what the one of the ammo returns
static void stub_bar(const tomb::Entry& e) {
    static constexpr uint8_t undo_ammo[] = {0x48, 0x81, 0xC4, 0x88, 0, 0, 0}, undo_wide[] = {0x48, 0x81, 0xC4, 0xA0, 0, 0, 0, 0x5D},
                             undo_enemy[] = {0x48, 0x83, 0xC4, 0x60, 0x5D};
    const uint8_t* undo = e.size == 7 ? undo_ammo : e.size == 9 ? undo_wide : undo_enemy;
    const uint32_t n = e.size == 7 ? sizeof undo_ammo : e.size == 9 ? sizeof undo_wide : e.size == 8 ? sizeof undo_enemy : 0, after = e.rva + e.size;
    const auto drawn = +[](int64_t a, int64_t b, int64_t c) { g_given[0] = a; g_given[1] = b; g_given[2] = c; return g_ammo; };
    stub(after + n, reinterpret_cast<const void*>(drawn));
    DWORD old;
    VirtualProtect(g_base + after, 16, PAGE_EXECUTE_READWRITE, &old);
    memcpy(g_base + after, undo, n);
}
// A picture as the game draws it: the ammo first, then these bars (bit n: tomb::HEALTH...), then those of the big enemies.
static void picture(uint32_t bars, uint32_t enemies = 0) {
    const auto call = [](const tomb::Entry& e, int a, int b, int c) { return reinterpret_cast<int (*)(int, int, int)>(g_base + e.rva)(a, b, c); };
    g_ammo = bars >> tomb::AMMO & 1;
    CHECK(call(G->bars[tomb::AMMO].draw, 0, 0, 0) == g_ammo);
    for (int i = 0; i < tomb::ENEMIES; ++i)
        if (enemies >> i & 1) {
            call(G->enemy_bar, 70, i, 1);
            CHECK(g_given[0] == 70 && g_given[1] == i && g_given[2] == 1);
        }
    for (int i = 0; i < tomb::AMMO; ++i)
        if (bars >> i & 1 && G->bars[i].draw.rva) {
            call(G->bars[i].draw, 40 + i, 1, 0);
            CHECK(g_given[0] == 40 + i && g_given[1] == 1);
        }
}

static void on_the_game(const wchar_t* file) {
    P = &PLACES[g_number - 1];
    G = &tomb::game(uint32_t(1) << (g_number - 1));
    CHECK(CopyFileW(file, L"game.dll", TRUE) && CreateDirectoryW(L"mods", nullptr));   // (the best times go beside it)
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
    stub(P->read + READ_DECIDED, g_base + P->read_end);
    // The ring after its first instructions, which the mod's hook checks and keeps: I's have moved the stack.
    static constexpr uint8_t undo[] = {0x48, 0x83, 0xC4, 0x30, 0x5F, 0x5E, 0x5D};
    uint8_t* after = g_base + G->ring + G->ring_size;
    stub(G->ring + G->ring_size + (g_number == 1 ? sizeof undo : 0), reinterpret_cast<const void*>(ring));
    if (g_number == 1) memcpy(after, undo, sizeof undo);

    for (const auto& b : G->bars) if (b.draw.rva) stub_bar(b.draw);
    stub_bar(G->enemy_bar);

    CHECK(trml_mod_init(&kHost, nullptr) == 1);
    CHECK(g_rows.count("level_" + std::to_string(G->levels)) == 1 && !g_rows.count("level_" + std::to_string(G->levels + 1)));
    for (int i = 1; i <= G->levels; ++i) CHECK(!g_rows.at("level_" + std::to_string(i)).enabled);

    // The first time on the title screen: nothing completed, nothing starts.
    uint32_t& done = field<uint32_t>(tomb::IFACE_COMPLETED + 4 * static_cast<uint32_t>(g_number - 1));
    CHECK(title({.press_at = 1, .level = 2}) != 2);
    CHECK(g_shows["leave"] == 0);
    done = 0b1011;
    CHECK(title({}) != 2);
    CHECK(g_rows.at("level_1").enabled && g_rows.at("level_2").enabled && !g_rows.at("level_3").enabled && g_rows.at("level_4").enabled);
    CHECK(g_rows.at("done").text == "3 / " + std::to_string(G->levels));
    CHECK(g_rows.at("level_1").desc == "PB\nNew game: -\nNew Game+: -" && g_rows.at("level_3").desc.find("once it has been completed") != std::string::npos);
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
                mem<int32_t>(G->level_timer) = 500;
                if (mod) {                           // the films before it: "back" is pressed and let go, until the level loads
                    const bool a = poll(), b = poll(), c = poll();
                    CHECK(a != b && b != c);
                }
                start_game(l);
                CHECK(g_loaded == l && g_same && mem<int32_t>(G->level_timer) == 0);   // (here it is the one loaded, and quickly there)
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

    // The best times: of a level played to its end, and nothing else.
    const auto file_text = [] {
        std::ifstream f("mods/levels/times.txt", std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), {});
    };
    const auto play_to_end = [](int level, int plus, Script how) {
        mem<uint8_t>(G->plus) = field<uint8_t>(tomb::IFACE_PLUS) = static_cast<uint8_t>(plus);
        start_game(level, how);
    };
    const int bonus = G->no_plus_first;
    done = 0b111 | 1u << (bonus - 1);
    title({});
    CHECK(file_text().empty() && best::ticks(3, false) == 0 && best::ticks(3, true) == 0);
    play_to_end(3, 0, {.time = 1000});
    CHECK(best::ticks(3, false) == 1000 && best::ticks(3, true) == 0 && file_text().find("\r\n3 1000  0:33.3  ") != std::string::npos);
    play_to_end(3, 0, {.time = 1200});
    CHECK(best::ticks(3, false) == 1000);
    play_to_end(3, 1, {.time = 1500});                                       // New Game+: its own, whatever the other is
    CHECK(best::ticks(3, false) == 1000 && best::ticks(3, true) == 1500 && file_text().find("\r\n3+ 1500  0:50.0  ") != std::string::npos);
    title({});
    CHECK(g_rows.at("level_3").desc == "PB\nNew game: 0:33.3\nNew Game+: 0:50.0" && g_rows.at("level_2").desc == "PB\nNew game: -\nNew Game+: -");
    g_language = "it";
    title({});
    CHECK(g_rows.at("level_3").desc == "PB\nNuova partita: 0:33.3\nNew Game+: 0:50.0");
    g_language = "en";
    play_to_end(bonus, 1, {.time = 200000});                                 // there is no New Game+ in the bonus levels
    CHECK(best::ticks(bonus, false) == 200000 && best::ticks(bonus, true) == 0 && file_text().find("  1:51:06.6  ") != std::string::npos);
    title({});
    CHECK(g_rows.at("level_" + std::to_string(bonus)).desc == "PB\nNew game: 1:51:06.6");
    play_to_end(3, 0, {.time = 900});
    CHECK(best::ticks(3, false) == 900 && best::ticks(3, true) == 1500);
    for (const int plus : {0, 1}) {                  // started again, left for another, a challenge, home, quit
        play_to_end(3, plus, {.press_at = 1, .key = "again", .time = 100});
        play_to_end(3, plus, {.press_at = 1, .level = 2, .time = 100});
        title({.turns = 1});
        field<uint32_t>(tomb::IFACE_CHALLENGE) = 1;
        play_to_end(3, plus, {.time = 100});
        field<uint32_t>(tomb::IFACE_CHALLENGE) = 0;
        play_to_end(0, plus, {.time = 100});
        play_to_end(3, plus, {.result = g_number == 1 ? 0x100 : 0x500, .time = 100});
        CHECK(best::ticks(2, plus) == 0 && best::ticks(1, plus) == 0);
    }
    CHECK(best::ticks(3, false) == 900 && best::ticks(3, true) == 1500);
    best::open(L"mods\\levels", tomb::TR3_LEVELS, G->levels);               // (as at the next start)
    CHECK(best::ticks(3, false) == 900 && best::ticks(3, true) == 1500 && best::ticks(bonus, false) == 200000 && best::ticks(1, false) == 0);
    std::ofstream("mods/levels/times.txt", std::ios::binary) << "; 4 10\nnothing\n99 5\n-1 5\n5 -7\n4+\n1+ 70  0:02.3  x\n\n2 450";   // (0.3 wrote no +)
    best::open(L"mods\\levels", tomb::TR3_LEVELS, G->levels);
    CHECK(best::ticks(2, false) == 450 && best::ticks(2, true) == 0 && best::ticks(1, true) == 70 && best::ticks(1, false) == 0);
    for (const int l : {3, 4, 5}) CHECK(best::ticks(l, false) == 0 && best::ticks(l, true) == 0);
    {   // a file that cannot be read is not written over
        const HANDLE h = CreateFileW(L"mods\\levels\\times.txt", GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        best::open(L"mods\\levels", tomb::TR3_LEVELS, G->levels);
        CloseHandle(h);
        best::add(1, false, 5);
        CHECK(file_text().find("2 450") != std::string::npos);
        best::open(L"mods\\levels", tomb::TR3_LEVELS, G->levels);
    }

    // The clock.
    const TrmlView& clock = g_views.at("clock");
    TrmlRect r = {};
    CHECK(clock.place(clock.user, 1920, 1080, &r) == 0);
    CHECK(g_rows.at("clock_best").value == 1);       // (as before, until the player wants it otherwise)
    g_rows.at("clock_at").value = 1;
    field<int32_t>(tomb::IFACE_LEVEL) = 0;
    CHECK(clock.place(clock.user, 1920, 1080, &r) == 0);
    field<int32_t>(tomb::IFACE_LEVEL) = 2;
    mem<int32_t>(G->level_timer) = (12 * 60 + 34) * 30 + 15;
    mem<uint8_t>(G->plus) = 0;
    for (int at = 1; at < 7; ++at) {
        g_rows.at("clock_at").value = at;
        CHECK(clock.place(clock.user, 1920, 1080, &r) == 1);
        CHECK(r.x > 0 && r.y > 0 && r.x + r.w < 1920 && r.y + r.h < 1080);
        CHECK((r.y < 540) == (at < 4) && (at % 3 == 1 ? r.x < 100 : at % 3 == 2 ? abs(2 * r.x + r.w - 1920) < 3 : r.x + r.w > (at == 3 ? 1600 : 1820)));
        for (const uint8_t graphics : {0, 1}) {      // what the game writes there itself, in its lines, is not covered
            field<uint8_t>(tomb::IFACE_FLAGS) = graphics;
            CHECK(clock.place(clock.user, 1920, 1080, &r) == 1);
            // Where the bars end; the ammo is written lower, or, in III with the old graphics, at the bottom of the screen.
            static constexpr double RIGHT[3][2] = {{31, 17}, {31, 17}, {59, 31}}, LEFT[3] = {17, 17, 31}, AMMO[3] = {48, 48, 56};
            if (at == 1 && graphics) CHECK(r.y > LEFT[g_number - 1] * 4.5);
            if (at == 1 && graphics) CHECK(r.y < (LEFT[g_number - 1] + 5) * 4.5);
            if (at == 3) CHECK(r.y > RIGHT[g_number - 1][graphics] * 4.5 && r.y < (RIGHT[g_number - 1][graphics] + 5) * 4.5);
            if (at == 3) CHECK(g_number == 3 && !graphics ? r.x + r.w > 1820 : r.x + r.w < 1920 - (AMMO[g_number - 1] + 6) * 4.5);
            if (at == 5) CHECK(r.y + r.h < 218 * 4.5);
        }
        std::vector<uint32_t> pix(static_cast<size_t>(r.w) * r.h);
        TrmlFrame f = {sizeof f, r.w, r.h, pix.data(), 1, GetTickCount64(), nullptr};
        CHECK(clock.draw(clock.user, &f) == 1);
        size_t lit = 0, edge = 0;
        for (int y = 0; y < r.h; ++y)
            for (int x = 0; x < r.w; ++x) {
                const bool on = pix[static_cast<size_t>(y) * r.w + x] >> 24;
                lit += on;
                edge += on && (y == 0 || y == r.h - 1 || x == 0 || x == r.w - 1);
            }
        CHECK(lit > 500 && !edge);
        f.fresh = 0;
        CHECK(clock.draw(clock.user, &f) == 0);
        const auto normal = pix;                     // the best time is that of what is being played
        mem<uint8_t>(G->plus) = 1;
        CHECK(clock.draw(clock.user, &f) == 1 && pix != normal);
        mem<uint8_t>(G->plus) = 0;
        CHECK(clock.draw(clock.user, &f) == 1 && pix == normal);
        if (at > 3) continue;
        BITMAPFILEHEADER h = {0x4D42, static_cast<DWORD>(54 + pix.size() * 4), 0, 0, 54};   // (to look at)
        BITMAPINFOHEADER i = {40, r.w, -r.h, 1, 32, 0, 0, 0, 0, 0, 0};
        if (FILE* out = fopen(at == 1 ? "clock-left.bmp" : at == 2 ? "clock.bmp" : "clock-right.bmp", "wb")) {
            fwrite(&h, sizeof h, 1, out);
            fwrite(&i, sizeof i, 1, out);
            fwrite(pix.data(), 4, pix.size(), out);
            fclose(out);
        }
    }
    // Without the best time: only the time, as large as before, and nothing else changes with the best time.
    for (const int at : {1, 3, 5}) {
        g_rows.at("clock_at").value = at;
        TrmlRect both = {};
        CHECK(clock.place(clock.user, 1920, 1080, &both) == 1);
        const auto drawing = [&](const TrmlRect& q) {
            std::vector<uint32_t> pix(static_cast<size_t>(q.w) * q.h);
            const TrmlFrame f = {sizeof f, q.w, q.h, pix.data(), 1, GetTickCount64(), nullptr};
            CHECK(clock.draw(clock.user, &f) == 1);
            return pix;
        };
        const auto with = drawing(both);
        g_rows.at("clock_best").value = 0;
        CHECK(clock.place(clock.user, 1920, 1080, &r) == 1);
        CHECK(r.w == both.w && r.x == both.x && r.h < both.h * 2 / 3 && (at < 4 ? r.y == both.y : r.y + r.h == both.y + both.h));
        const auto alone = drawing(r);
        const size_t row = static_cast<size_t>(r.w), last = row * (static_cast<size_t>(r.h) - 1);
        size_t lit = 0;
        for (size_t i = 0; i < alone.size(); ++i) lit += alone[i] >> 24 != 0;
        CHECK(lit > 500 && std::equal(alone.begin(), alone.begin() + static_cast<ptrdiff_t>(row * (static_cast<size_t>(r.h) * 9 / 10)), with.begin()));
        for (size_t i = 0; i < row; ++i) CHECK(!(alone[i] >> 24) && !(alone[last + i] >> 24));
        mem<uint8_t>(G->plus) = 1;
        CHECK(drawing(r) == alone);
        mem<uint8_t>(G->plus) = 0;
        g_rows.at("clock_best").value = 1;
    }
    // It moves for the bars that are there: at once, and back a while after they are gone.
    g_rows.at("clock_moves").value = 1;
    const auto top = [&] { return clock.place(clock.user, 1920, 1080, &r) == 1 ? r.y : -1; };
    const auto drawn = [&](uint32_t bars, uint32_t enemies = 0) { picture(bars, enemies); picture(bars, enemies); return top(); };
    const auto line = [](double n) { return static_cast<int>(n * 4.5); };
    constexpr uint32_t HEALTH = 1, AIR = 2, DASH = 4, COLD = 8, AMMO = 16;
    constexpr int EDGE = 32;                         // 3% of 1080
    for (const uint8_t graphics : {1, 0}) {
        field<uint8_t>(tomb::IFACE_FLAGS) = graphics;
        g_rows.at("clock_at").value = 3;
        drawn(0);
        Sleep(750);
        CHECK(top() == EDGE);
        const int health = drawn(HEALTH);
        CHECK(health > line(17) && health < line(22));
        picture(0);
        CHECK(top() == health);                      // (the picture before had it; then it waits)
        picture(0);
        CHECK(top() == health);
        Sleep(300);
        CHECK(top() == health && drawn(HEALTH) == health);
        drawn(0);
        Sleep(500);
        CHECK(top() == health);
        Sleep(250);
        CHECK(top() == EDGE);
        const int air = drawn(HEALTH | AIR);
        CHECK(graphics ? air == health : air > line(31) && air < line(36));
        const int ammo = drawn(HEALTH | AMMO), where = g_number == 2 && !graphics ? 54 : g_number == 3 ? 54 : 40;
        if (g_number == 3 && !graphics) CHECK(ammo == air);   // (it is elsewhere on the screen; still kept from the air)
        else CHECK(ammo > line(where) && ammo < line(where + 5));
        if (g_number == 3) {
            g_rows.at("clock_at").value = 2;
            top();
            g_rows.at("clock_at").value = 3;
            const int dash = drawn(HEALTH | DASH), cold = drawn(HEALTH | DASH | COLD);
            CHECK(dash > line(graphics ? 31 : 45) && dash < line(graphics ? 36 : 50));
            CHECK(graphics ? cold == dash : cold > line(59) && cold < line(64));
        }
        g_rows.at("clock_at").value = 1;             // the other corner: chosen now, so without waiting
        CHECK(drawn(HEALTH | AMMO | DASH) == EDGE);
        const int left = drawn(HEALTH | AIR);
        CHECK(graphics ? left > line(17) && left < line(22) : left == EDGE);
        if (g_number == 3) CHECK(graphics ? drawn(COLD) > line(31) : drawn(COLD) == EDGE);
        g_rows.at("clock_at").value = 5;
        CHECK(drawn(HEALTH | AIR | AMMO) + r.h == 1080 - EDGE);
        CHECK(drawn(0, 1) + r.h < line(218) && r.y + r.h > line(213));
        CHECK(drawn(0, 0b101) + r.h < line(190) && r.y + r.h > line(185));
        for (const int at : {2, 4, 6}) {             // nothing of the game's is there
            g_rows.at("clock_at").value = at;
            const int still = drawn(0);
            CHECK(drawn(31, 15) == still && (at == 2 ? still == EDGE : still + r.h == 1080 - EDGE));
        }
    }
    field<uint8_t>(tomb::IFACE_FLAGS) = 1;
    g_rows.at("clock_at").value = 3;
    g_rows.at("clock_moves").value = 0;              // fixed: whatever is there
    drawn(0);
    const int fixed = top();
    CHECK(drawn(31) == fixed && fixed > line(g_number == 3 ? 31 : 17) && r.x + r.w < 1920 - line(53));
    g_rows.at("clock_moves").value = 1;
    CHECK(drawn(0) == EDGE && r.x + r.w == 1920 - EDGE);
    bars::init();                                    // refused, as another mod is there already (this one): then as if it were fixed
    CHECK(drawn(0) == fixed);
    g_rows.at("clock_moves").value = 0;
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
    for (const tomb::Game* g : {&tomb::TR1, &tomb::TR2, &tomb::TR3}) {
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
