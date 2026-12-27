#pragma once
#include <stdint.h>

/* Memory-map bear8.bin read-only. Pass a valid PureTD 29-int state.
   Returns P(player on roll wins) or -1 when the database does not apply. */
static inline float bear8_value(const void *base, const int *row) {
    if (!base || row[26] < 7 || row[27] < 7 || row[24] || row[25]) return -1.f;
    int code_w = 0, code_b = 0, w = row[26], b = row[27];
    for (int k=5; k>=0; --k) {
        int nw = row[k], nb = -row[23-k];
        if ((unsigned)nw > 8 || (unsigned)nb > 8) return -1.f;
        w += nw;
        b += nb;
        code_w = code_w * 9 + nw;
        code_b = code_b * 9 + nb;
    }
    if (w != 15 || b != 15 || (row[26]==15 && row[27]==15)) return -1.f;
    const int32_t *index = (const int32_t *)base;
    const float *table = (const float *)(index + 531441);
    int i = index[code_w], j = index[code_b];
    return row[28] ? table[j * 3003 + i] : table[i * 3003 + j];
}
