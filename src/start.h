// Starts a level, from the title screen or from another level: the game itself loads and plays it, as it does after the one before.
#pragma once
#include <cstdint>

#include "kit.h"

namespace start {

struct Choice { int level; bool plus; kit::Resources resources; };

// In mod_init; turn is called on the game's thread, often, also on the title screen. false: the mod cannot run.
bool init(void (*turn)());
void ask(const Choice& c);                        // the game's thread
// The same: chosen while a level is played. In a game that has begun with ask(), or once this has been called, a level is started again with
// the last resources chosen; until the title screen, or a saved game. In the others with what she had, as the game itself does it.
void resources(kit::Resources r);
void again();                                     // the same: the level being played, as the game itself does it after her death
bool dead();                                      // the same: the passport is open after her death (no ticks, and no keys from the loader)
void tick();                                      // the same, before a tick of a level
uint32_t completed();                             // bit n = level n + 1; 0 also as long as the game has not said it. Any thread

}  // namespace start
