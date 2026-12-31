#include "start.h"

#include <windows.h>

#include <atomic>
#include <cstring>
#include <utility>

#include "../sdk/trml.hpp"

namespace start {

namespace {

using tomb::at;
using StartFn = int (*)(int level, int type);
using RingFn = int (*)(int mode);
using ModifyFn = void (*)(int level);
using PollFn = uint32_t (*)(void* block, int demo);

StartFn g_start = nullptr;
RingFn g_ring = nullptr;
ModifyFn g_modify = nullptr;
void (*g_turn)() = nullptr;

// All of it belongs to the game's thread.
Choice g_choice = {};
bool g_again = false;                             // not a choice: the level being played, from its beginning
bool g_films = false;                             // the films before it are skipped, they have just been seen
enum { IDLE, ASKED, NEXT } g_state = IDLE;        // ASKED: what runs now is to end; NEXT: the game will start the level now
ULONGLONG g_asked = 0, g_ticked = 0;
int g_ring_mode = -1;                             // of the inventory while it is open; -1: it is not
int g_stripped = 0;                               // the level being played that starts with the pistols only, also when started again
bool g_ours = false;                              // levels are started again with g_resources, else as the game does it (start.h)
kit::Resources g_resources = kit::NORMAL;

uint8_t* table() { return at<uint8_t*>(tomb::now->iface); }
template <class T> T& field(uint32_t offset) { return *reinterpret_cast<T*>(table() + offset); }

// ---- the poll: while something is to end, "back" is pressed again and again, out of every menu and film ----

std::atomic<PollFn> g_poll{nullptr}, g_first_poll{nullptr};

// What runs now is to end. true: it is the title screen.
bool end_it() {
    const bool title = g_ring_mode == tomb::RING_TITLE;
    if (title || g_ring_mode == tomb::RING_DEAD) at<int32_t>(tomb::now->ring_close) = 1;
    if (!title) at<int32_t>(tomb::now->level_complete) = 1;
    return title;
}

uint32_t poll_hook(void* block, int demo) {
    // The loader wraps the same entry, and again when it finds this one there: the second time round goes straight on.
    static int depth = 0;
    if (depth) return g_first_poll.load()(block, demo);
    ++depth;
    uint32_t f = g_poll.load()(block, demo);
    --depth;
    const ULONGLONG now = GetTickCount64();
    g_turn();
    static bool down = false;
    if (g_films) {
        down = !down;                             // (a film wants it let go first)
        return down ? f | tomb::IN_BACK : f & ~tomb::IN_BACK;
    }
    if (g_state != ASKED) return f;
    if (now - g_asked > 10000) {
        g_state = IDLE;
        at<int32_t>(tomb::now->level_complete) = 0;
        trml::log("level %d not started: the game did not get to it within 10 seconds", g_choice.level);
        return f;
    }
    const bool title = end_it();
    // (Not in the middle of a level: there it opens the inventory, and the level ends by itself at the next tick.)
    down = !down && (title || now - g_ticked > 250);
    return down ? f | tomb::IN_BACK : f & ~tomb::IN_BACK;
}

// Always, not only when it seems to have fallen out: the entry is one for the three games, and after going to another and back the
// loader of this one calls what that one has put there, but not this any more. Being in it twice does no harm.
void wrap_poll() {
    if (!table()) return;
    auto* slot = reinterpret_cast<void* volatile*>(table() + tomb::IFACE_POLL);
    void* cur = *slot;
    if (!cur || cur == reinterpret_cast<void*>(&poll_hook)) return;
    if (!g_first_poll) g_first_poll = reinterpret_cast<PollFn>(cur);
    g_poll = reinterpret_cast<PollFn>(cur);
    InterlockedCompareExchangePointer(slot, reinterpret_cast<void*>(&poll_hook), cur);   // (if the loader was faster: the next time)
}

// ---- from what runs now to the level ----

// Where the game would go on to the next level: a new game, but at the chosen level. The game takes it from here.
int go() {
    const tomb::Game& g = *tomb::now;
    g_state = NEXT;
    at<int32_t>(g.level_complete) = 0;
    field<uint32_t>(tomb::IFACE_CHALLENGE) &= ~tomb::CHALLENGE_BITS;
    field<uint8_t>(tomb::IFACE_OUTFIT) = 0;
    field<int32_t>(tomb::IFACE_SAVE) = -1;
    field<int32_t>(tomb::IFACE_LEVEL) = g_choice.level;
    field<int32_t>(tomb::IFACE_LOADED) = -1;      // (else, for the line above, the level is taken for the one loaded already)
    at<uint8_t>(g.plus) = field<uint8_t>(tomb::IFACE_PLUS) = g_choice.plus;
    return g_choice.level;
}

uint8_t* entry(int level) { return tomb::base + tomb::now->start_info + static_cast<uint32_t>(level) * tomb::now->start_stride; }

// Where the game takes what it starts a level again with: the entry of the level before, of III's regions one of its own, or its own.
uint8_t* again_from(int level) {
    const tomb::Game& g = *tomb::now;
    if (g.again_region >> level & 1) return tomb::base + g.restart_info;
    for (const tomb::Chain& c : g.again)
        if (level >= c.first && level <= c.last) return entry(level - 1);
    return entry(level);
}

// The level is about to be started again: what the player has chosen is put there.
void choose_again(int level) {
    if (!g_ours || level < 1 || level > tomb::now->levels || field<uint32_t>(tomb::IFACE_CHALLENGE) & 1) return;
    kit::refill(*tomb::now, again_from(level), level, at<uint8_t>(tomb::now->plus) && tomb::has_plus(level), g_resources);
    g_stripped = g_resources == kit::MINIMUM ? level : 0;
    trml::log("level %d is started again with resources %d", level, static_cast<int>(g_resources));
}

// The same level again: with what the game itself starts it again with. Whether it is New Game+ or a challenge stays as it is.
int go_again() {
    const tomb::Game& g = *tomb::now;
    const int level = g_choice.level;
    g_state = IDLE;
    g_films = true;
    at<int32_t>(g.level_complete) = 0;
    at<int32_t>(g.ring_close) = 0;
    choose_again(level);
    memmove(entry(level), again_from(level), g.start_stride);
    trml::log("level %d again", level);
    return level;
}

int start_hook(int level, int type) {
    const tomb::Game& g = *tomb::now;
    wrap_poll();
    const bool ours = g_state == NEXT && level == g_choice.level && (g.index == 0 || type == tomb::START_NORMAL);
    if (g_state == NEXT) g_state = IDLE;
    if (level != g_stripped) g_stripped = 0;
    if (field<int32_t>(tomb::IFACE_SAVE) != -1 || (g.index ? type == tomb::START_SAVED : level == tomb::SAVED_LEVEL)) g_ours = false;
    if (ours) {
        // Restart Level takes the entry of the level before, or of III's regions one of its own.
        kit::fill(g, entry(level), level, g_choice.plus, g_choice.resources);
        if (level > 1) memcpy(entry(level - 1), entry(level), g.start_stride);
        if (g.restart_info) memcpy(tomb::base + g.restart_info, entry(level), g.start_stride);
        g_stripped = g_choice.resources == kit::MINIMUM ? level : 0;
        g_ours = true;
        g_resources = g_choice.resources;
        trml::log("starting level %d: %s, resources %d", level, g_choice.plus ? "New Game+" : "new game", static_cast<int>(g_choice.resources));
    }
    const int next = g_start(level, type);
    // (Whatever comes next, also "quit", which II and III say when the ring was closed above. The exe knows if it really ends.)
    if (g_state != ASKED || field<int (*)()>(tomb::IFACE_QUIT)()) return next;
    if (g_again) return go_again();
    const int to = go();
    at<int32_t>(g.ring_close) = 0;
    reinterpret_cast<void (*)()>(tomb::base + g.init_start)();
    return to;
}

// On the title the passport is what starts a level: it is as if the player had chosen it there.
int ring_hook(int mode) {
    const tomb::Game& g = *tomb::now;
    wrap_poll();
    g_turn();
    if (mode == tomb::RING_TITLE) {
        g_stripped = 0;
        g_films = g_ours = false;
    }
    const int before = std::exchange(g_ring_mode, mode);
    const int result = g_ring(mode);
    g_ring_mode = before;
    // The game's own Restart Level, after her death: it is the one of the key too.
    if (mode == tomb::RING_DEAD && g_state != ASKED && at<int16_t>(g.ring_choice) == g.passport && at<int32_t>(g.passport_page) == tomb::PASSPORT_NEW)
        choose_again(at<int32_t>(g.level));
    if (mode != tomb::RING_TITLE || g_state != ASKED || g_again || field<int (*)()>(tomb::IFACE_QUIT)()) return result;
    at<int32_t>(g.passport_level) = go() - 1;
    at<int32_t>(g.passport_page) = tomb::PASSPORT_NEW;
    at<int16_t>(g.ring_choice) = g.passport;
    at<int32_t>(g.title_again) = 0;
    at<int32_t>(g.ring_close) = 0;
    return 1;
}

void modify_hook(int level) {
    g_films = false;                              // (comes after them, before the level is loaded)
    g_modify(level);
    if (level && level == g_stripped) kit::strip(*tomb::now, entry(level));   // (new games of II and III start with more)
}

void begin() {
    g_state = ASKED;
    g_asked = g_ticked = GetTickCount64();        // (as good as a tick: in a level the next one ends it, with no menu to leave)
    wrap_poll();
    end_it();
}

}  // namespace

bool init(void (*turn)()) {
    const tomb::Game& g = *tomb::now;
    g_turn = turn;
    // (the game's callers get their registers back as they left them: see games.h)
    const auto hook = [](uint32_t rva, const uint8_t* bytes, int size, const void* fn, void** original, int32_t result) {
        return trml::detail::host->hook_kept(trml::detail::self, rva, bytes, size, fn, original, result) != 0;
    };
    return hook(g.modify_start, g.modify_bytes, g.modify_size, reinterpret_cast<void*>(&modify_hook), reinterpret_cast<void**>(&g_modify), TRML_RESULT_NONE) &&
           hook(g.start_game, g.start_bytes, g.start_size, reinterpret_cast<void*>(&start_hook), reinterpret_cast<void**>(&g_start), TRML_RESULT_INT) &&
           hook(g.ring, g.ring_bytes, g.ring_size, reinterpret_cast<void*>(&ring_hook), reinterpret_cast<void**>(&g_ring), TRML_RESULT_INT);
}

void ask(const Choice& c) {
    if (c.level < 1 || c.level > tomb::now->levels || !table()) return;
    g_choice = c;
    if (!tomb::has_plus(c.level)) g_choice.plus = false;   // (the game does not count it there)
    g_again = false;
    begin();
    trml::log("level %d chosen", c.level);
}

void again() {
    if (!table() || g_state != IDLE || g_ring_mode == tomb::RING_TITLE) return;
    const int level = at<int32_t>(tomb::now->level);
    if (level < 1 || level > tomb::now->levels) return;   // (not at home)
    g_choice.level = level;
    g_again = true;
    begin();
}

void resources(kit::Resources r) {
    if (!table() || g_ring_mode == tomb::RING_TITLE) return;   // (there it is for the next level chosen)
    g_ours = true;
    g_resources = r;
}

bool dead() { return g_ring_mode == tomb::RING_DEAD; }

void tick() {
    g_ticked = GetTickCount64();
    if (g_state == ASKED) at<int32_t>(tomb::now->level_complete) = 1;
}

uint32_t completed() {
    const uint8_t* t = tomb::base ? at<uint8_t* volatile>(tomb::now->iface) : nullptr;
    return t ? *reinterpret_cast<const volatile uint32_t*>(t + tomb::IFACE_COMPLETED + 4 * tomb::now->index) : 0;
}

}  // namespace start
