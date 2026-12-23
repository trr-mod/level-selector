#include "bars.h"

#include <algorithm>
#include <atomic>

#include "../sdk/trml.hpp"
#include "games.h"

namespace bars {

namespace {

constexpr uint32_t ENEMY = 1u << tomb::BARS;     // bit n: the bar n of the game; then those of the enemies

std::atomic<uint32_t> g_shown{0};
std::atomic<bool> g_known{false};

// The game's functions, each called as often as its bar is drawn. What they are given and return goes through as it is.
using Fn = int64_t (*)(int64_t, int64_t, int64_t, int64_t);
Fn g_bar[tomb::BARS], g_enemy;
uint32_t g_seen = 0;                              // since the picture before. The game's thread

template <int N> int64_t bar_hook(int64_t a, int64_t b, int64_t c, int64_t d) {
    if (N != tomb::AMMO) {
        g_seen |= 1u << N;
        return g_bar[N](a, b, c, d);
    }
    // The ammo comes first in every picture, shown or not: the one before is complete. (While a menu stops the game nothing changes.)
    g_shown = g_seen;
    const int64_t written = g_bar[N](a, b, c, d);
    g_seen = static_cast<int32_t>(written) ? 1u << N : 0;
    return written;
}
int64_t enemy_hook(int64_t value, int64_t index, int64_t c, int64_t d) {
    if (const auto i = static_cast<uint32_t>(index); i < tomb::ENEMIES) g_seen |= ENEMY << i;
    return g_enemy(value, index, c, d);
}

int graphics() { return tomb::at<uint8_t* volatile>(tomb::now->iface)[tomb::IFACE_FLAGS] & 1; }

int end(Corner c, uint32_t of) {                  // the lowest of these
    const int g = graphics();
    int low = 0;
    for (int i = 0; i < tomb::BARS; ++i)
        if (const auto& b = tomb::now->bars[i]; of >> i & 1) low = std::max<int>(low, (c == LEFT ? b.left : b.right)[g]);
    return low;
}

}  // namespace

void init() {
    static constexpr Fn hooks[tomb::BARS] = {bar_hook<0>, bar_hook<1>, bar_hook<2>, bar_hook<3>, bar_hook<4>};
    const auto hook = [](const tomb::Entry& e, Fn fn, Fn* original) {
        return trml::detail::host->hook(trml::detail::self, e.rva, e.bytes, e.size, reinterpret_cast<const void*>(fn), reinterpret_cast<void**>(original)) != 0;
    };
    bool ok = hook(tomb::now->enemy_bar, enemy_hook, &g_enemy);
    for (int i = 0; i < tomb::BARS; ++i)
        if (const auto& b = tomb::now->bars[i]; b.draw.rva) ok = ok && hook(b.draw, hooks[i], &g_bar[i]);
    g_known = ok;
}

bool known() { return g_known; }

int shown_end(Corner c) { return end(c, g_shown); }

int shown_enemies() {
    const uint32_t now = g_shown;
    for (int i = tomb::ENEMIES - 1; i >= 0; --i)
        if (now & ENEMY << i) return tomb::ENEMY_LINE - tomb::ENEMY_STEP * i;
    return tomb::HUD_LINES;
}

int most_end(Corner c) { return end(c, (1u << tomb::AMMO) - 1); }

int ammo_room() { return tomb::now->bars[tomb::AMMO].right[graphics()] ? tomb::now->ammo_room : 0; }

}  // namespace bars
