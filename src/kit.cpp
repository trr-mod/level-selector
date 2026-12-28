#include "kit.h"

#include <algorithm>
#include <cstring>

#include "items.h"

namespace kit {

namespace {

const Items* items(const tomb::Game& g) { return g.index == 2 ? TR3_ITEMS : g.index == 1 ? TR2_ITEMS : TR1_ITEMS; }
static_assert(sizeof TR1_ITEMS / sizeof *TR1_ITEMS == tomb::TR1.levels && sizeof TR2_ITEMS / sizeof *TR2_ITEMS == tomb::TR2.levels &&
              sizeof TR3_ITEMS / sizeof *TR3_ITEMS == tomb::TR3.levels);
static_assert(COLUMNS == 2 * tomb::GUNS + 3);
enum { SMALL = 2 * tomb::GUNS, LARGE, FLARES };

void put16(uint8_t* entry, int at, int v) {
    const uint16_t w = static_cast<uint16_t>(std::clamp(v, 0, 0xFFFF));
    memcpy(entry + at, &w, sizeof w);
}
void put8(uint8_t* entry, int at, int v) { entry[at] = static_cast<uint8_t>(std::clamp(v, 0, 0xFF)); }   // (as the game does)

void write(const tomb::Game& g, uint8_t* entry, const tomb::Kit& k, const int* found) {
    uint16_t flags;
    memcpy(&flags, entry + g.start_flags, sizeof flags);
    for (int i = 0; i < tomb::GUNS; ++i) {
        const tomb::Gun& gun = g.guns[i];
        if (!gun.got) continue;
        const int guns = found[i], boxes = found[i + tomb::GUNS];
        flags = static_cast<uint16_t>(guns || (k.guns >> i & 1) ? flags | gun.got : flags & ~gun.got);
        put16(entry, gun.ammo, k.ammo[i] + (guns + boxes) * gun.box);       // (a gun brings as much as a box, also a second one)
    }
    put8(entry, g.small_medi, k.small_medi + found[SMALL]);
    put8(entry, g.large_medi, k.large_medi + found[LARGE]);
    if (g.flares) put8(entry, g.flares, k.flares + found[FLARES] * g.flare_box);
    memcpy(entry + g.start_flags, &flags, sizeof flags);
}

}  // namespace

void strip(const tomb::Game& g, uint8_t* entry) {
    const int none[COLUMNS] = {};
    write(g, entry, {}, none);
}

void fill(const tomb::Game& g, uint8_t* entry, int level, bool plus, Resources r) {
    memset(entry, 0, g.start_stride);
    refill(g, entry, level, plus, r);
}

void refill(const tomb::Game& g, uint8_t* entry, int level, bool plus, Resources r) {
    uint16_t flags;
    memcpy(&flags, entry + g.start_flags, sizeof flags);
    flags |= tomb::GOT_LEVEL | tomb::GOT_PISTOLS;
    memcpy(entry + g.start_flags, &flags, sizeof flags);
    put16(entry, 0, 1000);                        // the pistols'
    entry[g.gun_type] = 1;                        // the pistols in the holsters, her hands free
    entry[g.gun_status] = 0;
    if (r == MINIMUM) return strip(g, entry);
    int first = 1;
    for (const tomb::Chain& c : g.chains)
        if (c.first && level >= c.first && level <= c.last) first = c.first;
    int found[COLUMNS] = {};
    for (int i = first; i < level; ++i) {
        const Items& l = items(g)[i - 1];
        for (int c = 0; c < COLUMNS; ++c) {
            found[c] += l.level[c];
            if (r == MAXIMUM) found[c] += (plus ? l.secrets_plus : l.secrets)[c];
        }
    }
    write(g, entry, plus ? g.kit_plus : g.kit, found);
}

}  // namespace kit
