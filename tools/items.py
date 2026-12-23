# Writes src/items.h: what there is to pick up in each level, from the level files of the game (only read), the enemies' drops
# and the scripts in the DLLs. Which of it belongs to the secrets of I and III cannot be read from the files: it is the list
# SECRETS below (numbers of items in the file), made from where the secrets' triggers are and checked with the walkthroughs of
# Stella's Tomb Raider Site (tombraiders.net). In II the script says what all three dragons bring.
#   python tools/items.py "<the game's folder>" > src/items.h
import struct, sys

LEVELS = {
    1: 'LEVEL1 LEVEL2 LEVEL3A LEVEL3B LEVEL4 LEVEL5 LEVEL6 LEVEL7A LEVEL7B LEVEL8A LEVEL8B LEVEL8C LEVEL10A LEVEL10B LEVEL10C '
       'UB/EGYPT UB/CAT UB/END UB/END2',
    2: 'WALL BOAT VENICE OPERA RIG PLATFORM UNWATER KEEL LIVING DECK SKIDOO MONASTRY CATACOMB ICECAVE EMPRTOMB FLOATING XIAN HOUSE '
       'GM/LEVEL1 GM/LEVEL2 GM/LEVEL3 GM/LEVEL4 GM/LEVEL5',
    3: 'JUNGLE TEMPLE QUADCHAS TONYBOSS SHORE CRASH RAPIDS TRIBOSS ROOFS SEWER TOWER OFFICE NEVADA COMPOUND AREA51 ANTARC MINES '
       'CITY CHAMBER STPAUL LA/SCOTLAND LA/WILLSDEN LA/CHUNNEL LA/UNDERSEA LA/ZOO LA/SLINC'}
# The columns of the table: the guns without the pistols, the ammo of each, small and large medipacks, boxes of flares. By object number.
OBJECTS = {
    1: {85: 0, 86: 1, 87: 2, 89: 7, 90: 8, 91: 9, 93: 14, 94: 15},
    2: {136: 0, 137: 1, 138: 2, 139: 3, 140: 4, 141: 5, 143: 7, 144: 8, 145: 9, 146: 10, 147: 11, 148: 12, 149: 14, 150: 15, 151: 16},
    3: {161: 0, 162: 1, 163: 2, 164: 3, 165: 4, 166: 5, 167: 6, 169: 7, 170: 8, 171: 9, 172: 10, 173: 11, 174: 12, 175: 13, 176: 14,
        177: 15, 178: 16}}
COLUMNS = 17
SECRETS = {
    1: {1: [48, 58, 59], 2: [87, 88, 29, 89], 3: [14, 18, 19, 20, 31, 62, 63, 58, 59, 60, 61], 4: [29, 19, 27, 28],
        5: [98, 99, 16, 17, 22, 105, 106], 6: [43, 44, 45, 46, 85, 60], 7: [114, 115, 116, 6, 7, 8, 119, 120],
        8: [92, 93, 94, 95, 97, 98, 99, 4], 9: [0, 1, 7, 8], 10: [51, 47, 48, 84], 11: [99, 100, 52, 53, 54, 55, 56], 12: [10, 12],
        13: [94, 95, 90, 91, 98, 99, 100], 14: [183, 184, 185, 186, 187, 188, 189, 190, 191],
        15: [49, 50, 51, 52, 122, 123, 124, 126, 127, 128], 16: [101, 102, 104, 28, 29, 30, 32, 36],
        17: [18, 20, 21, 22, 23, 37, 152, 153, 171, 172, 173, 174], 18: [71, 72, 159, 160, 161, 164], 19: [6]},
    3: {1: [30, 119, 120, 121, 64, 65, 122, 123, 82, 18, 19], 2: [62, 63, 64, 65, 146, 147, 8, 9, 103, 104, 105],
        3: [115, 116, 8, 9, 10, 77, 78, 107, 108, 71, 72], 5: [170, 32, 76, 77, 2, 3], 6: [146, 147, 95, 96, 116], 7: [13, 27, 28],
        8: [11, 12, 13, 14, 15], 9: [32, 33, 174, 60, 155], 10: [26, 243, 244, 118, 119, 127, 129],
        11: [88, 89, 16, 57, 58, 52, 53, 144, 112, 113, 114, 115, 116], 12: [13, 14], 13: [16, 17, 33, 34, 44], 14: [76, 240],
        16: [109, 110, 111, 112, 147, 148, 149], 17: [42, 43, 5, 6, 174, 175, 176], 18: [32, 33, 34, 35, 36, 192, 141, 144],
        21: [124, 125, 126, 56, 57, 58, 135, 137, 138], 22: [134, 135, 2, 3, 4], 23: [90, 91, 145, 147, 181, 189],
        24: [79, 80, 81, 75, 76, 77, 135, 136, 137, 138, 139, 112, 113, 114], 25: [130, 131, 132, 134, 46, 47, 48, 49]}}
# I: what the code lets enemies drop (Pierre at the end of the Tomb of Tihocan; Natla's three men in her mines).
DROPS = {1: {9: [86], 13: [85, 86, 87]}}
# II: its script's numbers of the items a level's secrets bring, and where the levels' scripts are in the DLL (Steam build 25209630).
REWARDS = {1: 0, 2: 1, 3: 2, 4: 3, 5: 4, 6: 5, 8: 7, 9: 8, 10: 9, 11: 10, 12: 11, 13: 12, 14: 16, 15: 14, 16: 15}
SCRIPTS = 0xFA970


def items(path):
    d = open(path, 'rb').read()
    at = 0

    def get(f):
        nonlocal at
        v = struct.unpack_from('<' + f, d, at)
        at += struct.calcsize('<' + f)
        return v if len(v) > 1 else v[0]

    def skip(n):
        nonlocal at
        at += n

    def many(size):
        n = get('I')
        skip(n * size)

    version = get('I')
    third = version in (0xFF180038, 0xFF180034)
    later = version == 0x2D or third
    assert later or version == 0x20, path
    if later:
        skip(768 + 1024)
    many(65536 + 131072 if later else 65536)
    skip(4)
    for _ in range(get('H')):                            # the rooms
        skip(16)
        many(2)
        skip(32 * get('H'))
        nz, nx = get('HH')
        skip(8 * nz * nx + (4 if third else 6 if later else 2))
        skip((24 if later else 18) * get('H'))
        skip((20 if later else 18) * get('H'))
        skip(4 + (3 if third else 0))
    for size in (2, 2, 4, 32, 6, 8, 2, 4, 2, 18, 32, 20, 16, 8, 16, 16):
        if not (third and size == 20):
            many(size)
    boxes = get('I')
    skip(boxes * (8 if later else 20))
    many(2)
    skip(boxes * (20 if later else 12))
    many(2)
    if third:
        many(20)
    found = []
    for _ in range(get('I')):
        found.append(get('h'))
        skip(22 if later else 20)
    return found


def scripts(path, count):                                # 11: with the secrets of the level, 12: the same in New Game+
    b = open(path, 'rb').read()
    pe = struct.unpack_from('<I', b, 0x3C)[0]
    first = pe + 24 + struct.unpack_from('<H', b, pe + 20)[0]
    base = struct.unpack_from('<Q', b, pe + 48)[0]
    sections = [struct.unpack_from('<IIII', b, first + 40 * i + 8) for i in range(struct.unpack_from('<H', b, pe + 6)[0])]

    def off(rva):
        return next(rva - va + raw for _, va, size, raw in sections if va <= rva < va + size)

    for level in range(1, count + 1):
        p = off(struct.unpack_from('<Q', b, off(SCRIPTS + 8 * level))[0] - base)
        plain, plus = [0] * COLUMNS, [0] * COLUMNS
        while (op := struct.unpack_from('<h', b, p)[0]) != 20:
            arg = struct.unpack_from('<h', b, p + 2)[0]
            if op in (11, 12) and arg < 1000:
                (plain if op == 11 else plus)[REWARDS[arg]] += 1
            p += 2 if op in (3, 5, 6, 13, 14, 16) else 4   # (these take no number)
        yield plain, plus


def row(counts):
    return '{' + ', '.join(map(str, counts)) + '}'


def main():
    game = sys.argv[1]
    out = ['// Made by tools/items.py from the files of the game: do not edit. What can be picked up in each level, from the first on: the guns',
           '// (without the pistols) as kit.cpp has them, the boxes of ammo of each, small and large medipacks, boxes of flares; what lies in',
           '// the level, what its secrets bring, and what they bring in New Game+.',
           '#pragma once', '#include <cstdint>', '', 'namespace kit {', '', 'constexpr int COLUMNS = %d;' % COLUMNS,
           'struct Items { uint8_t level[COLUMNS], secrets[COLUMNS], secrets_plus[COLUMNS]; };', '']
    for n, names in LEVELS.items():
        names = names.split()
        rewards = list(scripts('%s/%d/tomb%d_orig.dll' % (game, n, n), len(names))) if n == 2 else None
        out.append('inline constexpr Items TR%d_ITEMS[] = {' % n)
        for i, name in enumerate(names, 1):
            found = items('%s/%d/DATA/%s.%s' % (game, n, name, 'PHD' if n == 1 else 'TR2'))
            level, secrets = [0] * COLUMNS, [0] * COLUMNS
            for k, o in enumerate(found):
                hidden = k in SECRETS.get(n, {}).get(i, [])
                assert o in OBJECTS[n] or not hidden, (n, i, k, o)
                if o in OBJECTS[n]:
                    (secrets if hidden else level)[OBJECTS[n][o]] += 1
            for o in DROPS.get(n, {}).get(i, []):
                level[OBJECTS[n][o]] += 1
            plus = secrets
            if n == 2:
                secrets, plus = rewards[i - 1]
            out.append('    {%s,' % row(level))
            out.append('     %s, %s},   // %d %s' % (row(secrets), row(plus), i, name))
        out.append('};')
    out += ['', '}  // namespace kit']
    sys.stdout.reconfigure(newline='\n')
    print('\n'.join(out))


main()
