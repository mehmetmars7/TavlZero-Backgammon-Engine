// Boards as the network reads them: seen from the next roller, packed to bytes.
#include "bear_lookup.h"
#include <cstdint>
#include <cstring>

// Rolls of 36 that hit a blot. The rule that both dice must be played if possible
// is ignored, so a few counts are slightly high. Bits are distances from the tray.
static int shots(const int8_t* o, int side) {
    uint32_t men = 0, blots = 0, open = 0;
    for (int d = 1; d < 25; ++d) {
        const int v = side ? -o[24 - d] : o[d - 1];
        if (v > 0) men |= 1u << d;
        if (v == -1) blots |= 1u << d;
        if (v >= -1) open |= 1u << d;
    }
    if (!blots) return 0;
    const int bar = o[24 + side];
    const uint32_t enter = 1u << 25;
    int hits = 0;
    for (int a = 1; a <= 6; ++a) {
        uint32_t at = men;
        int moves = 4;
        bool hit = false;
        if (bar) {
            at = enter >> a & open;
            hit = at & blots;
            moves = at ? 4 - bar : 0;       // left once every checker has entered
            at |= men;
        }
        for (; moves > 0 && !hit; --moves) {
            at = at >> a & open;
            hit = at & blots;
        }
        hits += hit;
        for (int b = a + 1; b <= 6; ++b) {
            uint32_t one = men >> a & open, two = men >> b & open;
            if (bar) {
                one = enter >> a & open, two = enter >> b & open;
                hit = (one | two) & blots;
                if (bar == 1) hit |= (one && ((men | one) >> b & blots)) || (two && ((men | two) >> a & blots));
            } else hit = (one | two | one >> b | two >> a) & blots;
            hits += 2 * hit;
        }
    }
    return hits;
}

// out: 24 points (own checkers positive, own home first), own bar, other bar, own off, other off,
// then the rolls of 36 with which each side hits a blot, own first.
// exact: known result for the next roller, or -1. race: live, no contact and not known.
extern "C" void pack(const int* rows, int n, int8_t* out, float* exact, uint8_t* race, const void* table) {
    #pragma omp parallel for schedule(static) if (n > 512)
    for (int i = 0; i < n; ++i) {
        const int* s = rows + 29 * i;
        int8_t* o = out + 30 * i;
        const int t = s[28];
        if (!t) for (int k = 0; k < 24; ++k) o[k] = s[k];
        else for (int k = 0; k < 24; ++k) o[k] = -s[23 - k];
        o[24] = s[24 + t]; o[25] = s[25 - t]; o[26] = s[26 + t]; o[27] = s[27 - t];
        exact[i] = o[26] == 15 ? 1 : o[27] == 15 ? 0 : bear8_value(table, s);
        race[i] = 0;
        if (exact[i] < 0) { o[28] = shots(o, 0); o[29] = shots(o, 1); } else o[28] = o[29] = 0;
        if (exact[i] >= 0 || o[24] || o[25]) continue;
        int far = 23, near = 0;
        while (o[far] <= 0) --far;
        while (o[near] >= 0) ++near;
        race[i] = far < near;
    }
}
