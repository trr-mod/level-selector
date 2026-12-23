// Which of its bars the game is drawing, and whether the ammo is written: the clock on the screen keeps clear of them.
#pragma once

namespace bars {

enum Corner { LEFT, RIGHT };                      // the upper ones

void init();                                      // in mod_init
bool known();                                     // false: the game's code is not as expected; what is shown cannot be told
// In the game's lines (tomb::HUD_LINES from top to bottom), for the graphics in use. Any thread.
int shown_end(Corner c);                          // where the lowest of what is shown there ends, with the ammo; 0: nothing
int shown_enemies();                              // where the bars of the big enemies begin, at the bottom in the middle; HUD_LINES: none
int most_end(Corner c);                           // where the lowest bar that there can be ends, without the ammo
int ammo_room();                                  // how much the ammo can take beside them, from the right edge; 0: it is not there

}  // namespace bars
