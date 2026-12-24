// Level Select: a page in the loader's menu with a button for each level of the game, for the levels already completed, and how to
// start them: as a new game or New Game+, with little or much in the backpack. A clock on the screen, the best times of each level, a key to start it again.
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

#include "../sdk/trml.hpp"
#include "bars.h"
#include "best.h"
#include "games.h"
#include "names.h"
#include "start.h"
#include "text.h"

TRML_MOD("levels", "Level Select", "0.6", "TR Mod Loader", TRML_GAME_TR1 | TRML_GAME_TR2 | TRML_GAME_TR3)

namespace {

constexpr int MOST = std::max({tomb::TR1.levels, tomb::TR2.levels, tomb::TR3.levels});
static_assert(std::size(tomb::TR1_LEVELS) == tomb::TR1.levels && std::size(tomb::TR2_LEVELS) == tomb::TR2.levels &&
              std::size(tomb::TR3_LEVELS) == tomb::TR3.levels && MOST <= 32);

trml::Value new_game, resources, place, with_best, moves, again_key, done, starts[MOST];
char ids[MOST][12];
bool new_times = false;                           // there is one the menu does not say yet

bool open(int level) { return start::completed() >> (level - 1) & 1; }

// ---- the button of a level ----

// The menu closes when a screen of a mod opens: this one shows nothing, and is gone at once.
std::atomic<ULONGLONG> pressed{0};
bool leave_ready() { return GetTickCount64() - pressed < 500; }
bool leave_draw(const TrmlFrame& f) {
    if (f.now_ms - pressed.load() > 100) trml::show("leave", false);
    return false;
}

template <int N> void press() {
    if (!open(N)) return;
    start::ask({N, new_game.index() == 1, static_cast<kit::Resources>(resources.index())});
    pressed = GetTickCount64();
    trml::show("leave");
}
template <int... N> constexpr std::array<void (*)(), sizeof...(N)> presses(std::integer_sequence<int, N...>) { return {&press<N + 1>...}; }

// While the passport is open after her death the loader passes no keys on: the one for the restart is read here.
void key_when_dead() {
    static int key = 0;
    static bool ready = false;                    // it was up since the passport opened, or since it was chosen
    const int now = start::dead() ? again_key.index() : 0;
    if (now != key) ready = false;
    key = now;
    if (!key) return;
    DWORD process = 0;
    const HWND front = GetForegroundWindow();
    if (!front || !GetWindowThreadProcessId(front, &process) || process != GetCurrentProcessId()) {
        ready = false;
        return;
    }
    const auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    const bool is_down = down(key & 255) && (!(key & TRML_CTRL) || down(VK_CONTROL)) && (!(key & TRML_SHIFT) || down(VK_SHIFT)) &&
                         (!(key & TRML_ALT) || down(VK_MENU));
    if (ready && is_down) start::again();
    ready = !is_down;
}

// What the menu says under a level that can be started: its best times. (Put together here, so in the language now.)
std::string times_of(int level) {
    const auto line = [&](const char* name, bool plus) {
        const int t = best::ticks(level, plus);
        return std::string("\n") + name + ": " + (t ? best::text(t) : "-");
    };
    return "PB" + line(trml::tr("New game"), false) + (tomb::has_plus(level) ? line(trml::tr("New Game+"), true) : "");
}

constexpr const char* LOCKED = "It can be started once it has been completed.";

// On the game's thread, again and again: what has been completed by now, and in what time.
void turn() {
    key_when_dead();
    static uint32_t shown = 0;
    static std::string language;
    const int n = tomb::now->levels;
    const uint32_t now = start::completed() & ((1u << n) - 1);
    const bool completed = now != shown;
    if (!completed && !new_times && language == trml::language()) return;
    shown = now;
    new_times = false;
    language = trml::language();
    int count = 0;
    for (int i = 0; i < n; ++i) {
        const bool on = now >> i & 1;
        starts[i].enable(on);
        starts[i].desc(on ? times_of(i + 1).c_str() : LOCKED);
        count += on;
    }
    if (!completed) return;
    char b[32];
    snprintf(b, sizeof b, "%d / %d", count, n);
    done.text(b);
}

// ---- the clock ----

enum { HIDDEN, TOP_LEFT, TOP, TOP_RIGHT, BOTTOM_LEFT, BOTTOM, BOTTOM_RIGHT };

int playing() {                                   // the level; not above 0: none, or at home. Any thread
    const uint8_t* table = tomb::at<uint8_t* volatile>(tomb::now->iface);
    return table ? *reinterpret_cast<const volatile int32_t*>(table + tomb::IFACE_LEVEL) : -1;
}
// It makes room at once, and goes back only when that has been free for a while: some bars come and go. (Only the loader's thread for the views.)
int clear(int where, bool fixed, int taken) {
    static int kept = 0, last = 0;
    static ULONGLONG since = 0;
    const ULONGLONG now = GetTickCount64();
    const int is = where * 2 + fixed;
    if (fixed || taken >= kept || is != last || now - since > 700) {
        kept = taken;
        since = now;
    }
    last = is;
    return kept;
}
// Its height with the best time under it; without, it is ALONE % of that. The width is the same, so the time is as large.
constexpr int ALONE = 62;
int clock_height(int width) { return (width * 3 + 9) / 10; }
bool clock_place(int w, int h, TrmlRect& r) {
    const int where = place.index(), edge = h * 3 / 100;
    if (where == HIDDEN || playing() < 1) return false;
    r.h = std::max(36, h * 9 / 100);
    r.w = r.h * 10 / 3;
    if (!with_best) r.h = r.h * ALONE / 100;
    r.x = where == TOP_LEFT || where == BOTTOM_LEFT ? edge : where == TOP || where == BOTTOM ? (w - r.w) / 2 : w - r.w - edge;
    // Clear of the bars and the ammo. Fixed: below all the bars there can be, and beside the ammo, which is written below them.
    // Dynamic: below what is there now. (What it needs is asked in lines from the edge.)
    const bool fixed = moves.index() == 0 || !bars::known();
    int taken = 0;
    if (where == TOP_LEFT || where == TOP_RIGHT) {
        const bars::Corner corner = where == TOP_LEFT ? bars::LEFT : bars::RIGHT;
        taken = fixed ? bars::most_end(corner) : bars::shown_end(corner);
    } else if (where == BOTTOM) {                 // (more than one big enemy is rare: fixed, there is room for one)
        taken = tomb::HUD_LINES - (fixed ? tomb::ENEMY_LINE : bars::shown_enemies());
    }
    if (fixed && where == TOP_RIGHT) r.x = w - r.w - std::max(edge, h * bars::ammo_room() / tomb::HUD_LINES);
    taken = clear(where, fixed, taken);
    const int away = taken ? std::max(edge, h * (taken + 2) / tomb::HUD_LINES) : edge;
    r.y = where < BOTTOM_LEFT ? away : h - r.h - away;
    return r.x >= 0;
}

// A line of time. Each character in a box of its own: the others stay where they are while one changes.
void clock_line(const TrmlFrame& f, const std::string& t, int px, int y, int edge, Align align, uint32_t colour) {
    const int digit = text_width("0", FACE_TEXT, px);
    const auto box = [&](char c) { return c >= '0' && c <= '9' ? digit : c == ':' || c == '.' ? digit * 6 / 10 : text_width(std::string(1, c).c_str(), FACE_TEXT, px); };
    int width = 0;
    for (const char c : t) width += box(c);
    int x = align == ALIGN_LEFT ? edge : align == ALIGN_RIGHT ? f.w - width - edge : (f.w - width) / 2;
    for (const char c : t) {
        const char one[2] = {c, 0};
        draw_text({f.pixels, f.w, f.h}, one, FACE_TEXT, px, x + box(c) / 2, y, ALIGN_CENTRE, colour);
        x += box(c);
    }
}

bool clock_draw(const TrmlFrame& f) {
    static std::string shown;
    const int where = place.index();
    const Align align = where == TOP_LEFT || where == BOTTOM_LEFT ? ALIGN_LEFT : where == TOP || where == BOTTOM ? ALIGN_CENTRE : ALIGN_RIGHT;
    const std::string t = best::text(std::max(0, static_cast<int>(*reinterpret_cast<const volatile int32_t*>(tomb::base + tomb::now->level_timer))));
    const int level = playing(), best = best::ticks(level, tomb::is_plus(level)), full = clock_height(f.w);
    const std::string pb = f.h < full ? "" : "PB " + (best ? best::text(best) : "-:--.-"), all = t + pb + std::to_string(align);   // (as it was placed)
    if (!f.fresh && all == shown) return false;
    shown = all;
    memset(f.pixels, 0, static_cast<size_t>(f.w) * f.h * 4);
    clock_line(f, t, full / 2, full * 32 / 100, full / 20, align, trml::theme().bright);
    if (!pb.empty()) clock_line(f, pb, full * 3 / 10, full * 78 / 100, full / 20, align, trml::theme().hi);
    return true;
}

void on_tick(int phase) {
    if (phase == TRML_TICK_PRE) start::tick();
}

}  // namespace

bool mod_init(trml::Mod& mod) {
    const tomb::Game& g = tomb::game(trml::game());
    tomb::now = &g;
    tomb::base = trml::game_base();

    mod.page("Level Select", "Any level you have completed, from its beginning");
    new_game = mod.choice("game", "Start as", {"New game", "New Game+"}, 0,
                          {.desc = "How a level chosen here is started; what you are playing then is left without saving it. The bonus levels are always a new game."});
    resources = mod.choice("resources", "Resources", {"Minimum", "Normal", "Maximum"}, 1,
                           {.desc = "Minimum: only the pistols. Normal: everything that can be found in the levels before it. "
                                    "Maximum: also what their secrets give."});
    place = mod.choice("clock_at", "Clock", {"Hidden", "Top left", "Top", "Top right", "Bottom left", "Bottom", "Bottom right"}, HIDDEN,
                       {.desc = "Shows the time of the level while you play, the same the game counts for its statistics."});
    with_best = mod.toggle("clock_best", "Best time (PB) under the clock", true,
                           {.desc = "Your best time for the level: a new game and New Game+ have one each. With this off the best times are kept all the same."});
    moves = mod.choice("clock_moves", "Position of the clock", {"Fixed", "Dynamic"}, 0,
                       {.desc = "Fixed: always clear of where the bars and the ammo can appear. Dynamic: at the edge of the screen, and it moves only while one of them is there."});
    again_key = mod.key("again", "Restart the level", 0,
                        {.desc = "Starts the level you are playing again at once, with what you had at its beginning; also after Lara's death. What you have done since is lost.",
                         .pressed = start::again});
    done = mod.info("done", "Levels completed", "0", {.desc = "Only these can be started, as in Challenge Mode."});

    wchar_t dll[MAX_PATH];                        // <the games>\<1, 2, 3>\tomb1_orig.dll
    if (!GetModuleFileNameW(reinterpret_cast<HMODULE>(tomb::base), dll, MAX_PATH)) return false;
    const char* const* names = g.index == 2 ? tomb::TR3_LEVELS : g.index == 1 ? tomb::TR2_LEVELS : tomb::TR1_LEVELS;
    best::open(std::wstring(dll, wcsrchr(dll, L'\\')) + L"\\mods\\levels", names, g.levels);
    static constexpr auto handlers = presses(std::make_integer_sequence<int, MOST>());
    for (int i = 0; i < g.levels; ++i) {
        if (i == 0) mod.heading("Levels");
        if (i == g.chains[1].first - 1) mod.heading("Bonus levels");
        snprintf(ids[i], sizeof ids[i], "level_%d", i + 1);
        starts[i] = mod.button(ids[i], names[i], "Start", {.desc = LOCKED, .pressed = handlers[i]});
        starts[i].enable(false);
    }

    mod.screen("leave", {.ready = leave_ready, .draw = leave_draw});
    mod.hud("clock", {.place = clock_place, .draw = clock_draw});
    mod.on_tick(on_tick);
    bars::init();
    return start::init(turn, [](int level, bool plus, int ticks) { new_times |= best::add(level, plus, ticks); });
}
