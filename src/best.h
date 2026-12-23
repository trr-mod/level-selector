// The best times of each level, one as a new game and one in New Game+, in a file of its own: <the game's folder>\mods\levels\times.txt.
#pragma once
#include <string>

namespace best {

void open(const std::wstring& folder, const char* const* names, int levels);   // reads the file; the folder is made when there is a time
int ticks(int level, bool plus);                  // 0: none yet. Any thread
bool add(int level, bool plus, int ticks);        // the game's thread; true: the best so far
std::string text(int ticks);                      // 1:02:03.4

}  // namespace best
