// Starts a level, from the title screen or from another level: the game itself loads and plays it, as it does after the one before.
#pragma once
#include <cstdint>

#include "kit.h"

namespace start {

struct Choice { int level; bool plus; kit::Resources resources; };

// In mod_init; both are called on the game's thread. turn: often, also on the title screen. finished: a level was played to its
// end, as a new game or New Game+, in so many ticks; not in a challenge. false: the mod cannot run.
bool init(void (*turn)(), void (*finished)(int level, bool plus, int ticks));
void ask(const Choice& c);                        // the game's thread
void again();                                     // the same: the level being played, as the game itself does it after her death
bool dead();                                      // the same: the passport is open after her death (no ticks, and no keys from the loader)
void tick();                                      // the same, before a tick of a level
uint32_t completed();                             // bit n = level n + 1; 0 also as long as the game has not said it. Any thread

}  // namespace start
