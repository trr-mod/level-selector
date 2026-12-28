// What Lara starts a level with.
#pragma once
#include "games.h"

namespace kit {

enum Resources { MINIMUM, NORMAL, MAXIMUM };      // only the pistols; what the levels before it have; and what their secrets bring

// Fills an entry of the game's start info. The game's own rules come after it: new games start with what they always do, and where the
// story takes her weapons away they are gone.
void fill(const tomb::Game& g, uint8_t* entry, int level, bool plus, Resources r);     // all of it (the statistics in it: 0)
void refill(const tomb::Game& g, uint8_t* entry, int level, bool plus, Resources r);   // only what she carries: the rest stays
void strip(const tomb::Game& g, uint8_t* entry);   // everything but the pistols, which stay as they are

}  // namespace kit
