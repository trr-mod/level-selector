// Level Selector: a page in the loader's menu with a button for each level of the game, for the levels already completed, and how to
// start them: as a new game or New Game+, with little or much in the backpack. A key to start the one being played again.
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <iterator>
#include <string>
#include <utility>

#include "../sdk/trml.hpp"
#include "games.h"
#include "names.h"
#include "start.h"

TRML_MOD("level_selector", "Level Selector", "1.1.1", "TRR Mod", TRML_GAME_TR1 | TRML_GAME_TR2 | TRML_GAME_TR3, TRML_BUILD_STEAM | TRML_BUILD_GOG)

namespace {

constexpr int MOST = std::max({tomb::TR1.levels, tomb::TR2.levels, tomb::TR3.levels});
static_assert(std::size(tomb::TR1_LEVELS) == tomb::TR1.levels && std::size(tomb::TR2_LEVELS) == tomb::TR2.levels &&
              std::size(tomb::TR3_LEVELS) == tomb::TR3.levels && MOST <= 32);

trml::Value new_game, resources, again_key, starts[MOST];
char ids[MOST][12];

bool open(int level) { return start::completed() >> (level - 1) & 1; }

// ---- the button of a level ----

// The menu closes when a screen of a mod opens: this one shows nothing, and is gone at once.
std::atomic<ULONGLONG> pressed{0};
bool leave_ready() { return GetTickCount64() - pressed < 500; }
bool leave_draw(const TrmlFrame&) {               // (its now_ms may be from just before the press)
    if (GetTickCount64() - pressed > 100) trml::show("leave", false);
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

constexpr const char* ABOUT = "Starts any level you have completed, from its beginning.";

// On the game's thread, again and again: what has been completed by now. How many is said under the page's title, with what is
// the same for every level: their buttons have no text of their own.
void turn() {
    key_when_dead();
    static uint32_t shown = 0;
    static std::string language;                  // of the text there: none yet
    const int n = tomb::now->levels;
    const uint32_t now = start::completed() & ((1u << n) - 1);
    if (now == shown && language == trml::language()) return;
    shown = now;
    language = trml::language();
    int count = 0;
    for (int i = 0; i < n; ++i) {
        const bool on = now >> i & 1;
        starts[i].enable(on);
        count += on;
    }
    trml::page_desc((std::string(trml::tr(ABOUT)) + "\n" + trml::tr("The game you are playing is left without being saved.") + "\n" +
                     trml::tr("Levels completed:") + " " + std::to_string(count) + " / " + std::to_string(n)).c_str());
}

void on_tick(int phase) {
    if (phase == TRML_TICK_PRE) start::tick();
}

}  // namespace

bool mod_init(trml::Mod& mod) {
    const tomb::Game& g = tomb::game(trml::game(), trml::build());
    tomb::now = &g;
    tomb::base = trml::game_base();

    mod.page("Level Selector", ABOUT);
    new_game = mod.choice("game", "Start as", {"New game", "New Game+"}, 0,
                          {.desc = "How a level chosen here is started. The bonus levels are always a new game."});
    resources = mod.choice("resources", "Resources", {"Minimum", "Normal", "Maximum"}, 1,
                           {.desc = "Minimum: only the pistols. Normal: everything that can be found in the levels before it. "
                                    "Maximum: also what their secrets give.",
                            .changed = [](double v) { start::resources(static_cast<kit::Resources>(static_cast<int>(v))); }});
    again_key = mod.key("again", "Restart the level", 0,
                        {.desc = "Restarts the level you are playing at once, with what you had at its beginning; it also works after Lara's death. "
                                 "In a game started here, she has the resources chosen above. Everything you have done since is lost.",
                         .pressed = start::again});

    const char* const* names = g.index == 2 ? tomb::TR3_LEVELS : g.index == 1 ? tomb::TR2_LEVELS : tomb::TR1_LEVELS;
    static constexpr auto handlers = presses(std::make_integer_sequence<int, MOST>());
    for (int i = 0; i < g.levels; ++i) {
        if (i == 0) mod.heading("Levels");
        if (i == g.chains[1].first - 1) mod.heading("Bonus levels");
        snprintf(ids[i], sizeof ids[i], "level_%d", i + 1);
        starts[i] = mod.button(ids[i], names[i], "Start", {.pressed = handlers[i]});
        starts[i].enable(false);
    }

    mod.screen("leave", {.ready = leave_ready, .draw = leave_draw});
    mod.on_tick(on_tick);
    return start::init(turn);
}
