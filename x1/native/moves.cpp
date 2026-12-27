// Batched rules on top of PureTD's C move generator.
// Scores always belong to the player who rolls next.
#include "bg_engine.h"
#include <algorithm>
#include <atomic>

static_assert(sizeof(BoardState) == 29 * sizeof(int));
thread_local Play scratch[MAX_PLAYS];

extern "C" {

// All boards after one turn, with the turn switched. Without dice, each board
// gets 21 groups, one per roll. A group is contiguous, their order is not fixed.
// Returns the number of boards needed, which may exceed the capacity.
int expand(const BoardState* boards, int n, const int* dice, BoardState* out, int capacity, int* starts, int* counts) {
    std::atomic<int> next{0};
    const int groups = n * (dice ? 1 : 21);
    #pragma omp parallel for schedule(dynamic, 4) if (groups >= 32)
    for (int g = 0; g < groups; ++g) {
        const int i = dice ? g : g / 21;
        int a, b;
        if (dice) { a = dice[2 * g]; b = dice[2 * g + 1]; }
        else {
            int k = g % 21;
            for (a = 1; k >= 7 - a; ++a) k -= 7 - a;
            b = a + k;
        }
        const int m = get_legal_plays(boards + i, a, b, scratch, MAX_PLAYS), take = std::max(m, 1);
        const int offset = next.fetch_add(take, std::memory_order_relaxed);
        starts[g] = offset;
        counts[g] = take;
        if (offset + take > capacity) continue;
        if (!m) { out[offset] = boards[i]; out[offset].turn ^= 1; }
        for (int j = 0; j < m; ++j) out[offset + j] = scratch[j].resulting_state;
    }
    return next.load();
}

// The lowest scores of each group in order, first come first on ties. -1 pads.
void lowest(const float* v, const int* starts, const int* counts, int groups, int width, int* indices) {
    #pragma omp parallel for if (groups >= 4096)
    for (int g = 0; g < groups; ++g) {
        int* best = indices + g * width;
        const int start = starts[g], n = counts[g];
        std::fill(best, best + width, -1);
        for (int i = start; i < start + n; ++i) {
            int j = std::min(i - start, width - 1);
            if (best[j] >= 0 && v[best[j]] <= v[i]) continue;
            for (; j > 0 && v[i] < v[best[j - 1]]; --j) best[j] = best[j - 1];
            best[j] = i;
        }
    }
}

// The dice steps to one resulting board: from, to pairs. Bar is -1, off is -2.
// Returns the number of steps, 0 for a pass and -1 for an illegal board.
int path(const BoardState* board, int a, int b, const BoardState* after, int* steps) {
    const int m = get_legal_plays(board, a, b, scratch, MAX_PLAYS);
    const int* want = (const int*)after;
    if (!m) {
        BoardState s = *board;
        s.turn ^= 1;
        return std::equal(want, want + 29, (const int*)&s) ? 0 : -1;
    }
    for (int j = 0; j < m; ++j) {
        if (!std::equal(want, want + 29, (const int*)&scratch[j].resulting_state)) continue;
        for (int k = 0; k < scratch[j].num_moves; ++k) {
            steps[2 * k] = scratch[j].moves[k].src;
            steps[2 * k + 1] = scratch[j].moves[k].dst;
        }
        return scratch[j].num_moves;
    }
    return -1;
}

}
