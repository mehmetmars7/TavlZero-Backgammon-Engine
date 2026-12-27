#pragma once
#include "forecast.hpp"

namespace race::sweep {

// Input for legal leave z is a contiguous span of V(y,z) over y in a
// fixed pip band. Keep a whole vector of opposing layouts in registers.
// The scalar and SIMD paths both round just once after the 36-roll sum.
#ifdef __AVX512F__
template<int W>
inline void update(const uint32_t* at, const Cell* const* child, int col,
                   int count, Cell scale, Cell* dst) {
    static_assert(W % 8 == 0 && W <= 96);
    constexpr int N = W / 8;
    __m512i sum[N]{}, best[N];
    for (int r = 0; r < 21; ++r) {
        auto k = at[r];
        const auto* p = child[k] + col;
        for (int j = 0; j < N; ++j) best[j] = _mm512_loadu_si512(p + 8*j);
        for (++k; k < at[r+1]; ++k) {
            p = child[k] + col;
            for (int j = 0; j < N; ++j)
                best[j] = _mm512_min_epu64(best[j], _mm512_loadu_si512(p + 8*j));
        }
        if (rolls[r].weight() == 2)
            for (int j = 0; j < N; ++j) best[j] = _mm512_add_epi64(best[j], best[j]);
        for (int j = 0; j < N; ++j) sum[j] = _mm512_add_epi64(sum[j], best[j]);
    }
    alignas(64) Cell v[W];
    for (int j = 0; j < N; ++j) _mm512_store_si512(v+8*j, sum[j]);
    for (int j = 0; j < count; ++j) dst[j] = scale - (v[j] + 18) / 36;
}
#else
template<int W>
inline void update(const uint32_t* at, const Cell* const* child, int col,
                   int count, Cell scale, Cell* dst) {
    alignas(64) Cell sum[W]{}, best[W];
    for (int r = 0; r < 21; ++r) {
        auto k = at[r];
        std::copy_n(child[k] + col, W, best);
        for (++k; k < at[r+1]; ++k) {
            const auto* t = child[k] + col;
            #pragma omp simd
            for (int j = 0; j < W; ++j) best[j] = std::min(best[j], t[j]);
        }
        const int w = rolls[r].weight();
        #pragma omp simd
        for (int j = 0; j < W; ++j) sum[j] += w * best[j];
    }
    for (int j = 0; j < count; ++j) dst[j] = scale - (sum[j] + 18) / 36;
}
#endif

// Invariant: the caller pads all input rows up to a multiple of 16.
// Output is transposed so the next update can use the same access pattern.
inline void kernel(const Moves& m, const std::vector<Cell*>& addr, int first,
                   int nx, int ny, Cell scale, Cell* output) {
    constexpr int W = 64;
    constexpr int B = 8;
    const auto base = m.rows[first].at[0], end = m.rows[first+nx-1].at[21];
    std::vector<const Cell*> children(end - base);
    for (auto k = base; k < end; ++k) {
        const Cell* c = addr[m.kids[k]];
        if (!c) throw std::logic_error("missing dependency");
        children[k-base] = c;
    }
    std::vector<Moves::Row> idx(nx);
    for (int x = 0; x < nx; ++x)
        for (int k = 0; k <= 21; ++k)
            idx[x].at[k] = m.rows[first+x].at[k] - base;

    #pragma omp parallel for collapse(2) schedule(dynamic, 4) if (int64_t(nx)*ny >= 16000)
    for (int block = 0; block < ny; block += W) {
        for (int a = 0; a < nx; a += B) {
            alignas(64) Cell tmp[B][W];
            const int cols = std::min(ny - block, W);
            const int rows = std::min(nx - a, B);
            for (int i = 0; i < rows; ++i) {
                if (cols > W - 16)
                    update<W>(idx[a+i].at, children.data(), block, cols, scale, tmp[i]);
                else
                    for (int c = 0; c < cols; c += 16)
                        update<16>(idx[a+i].at, children.data(), block+c,
                                   std::min(16, cols-c), scale, tmp[i]+c);
            }
            for (int j = 0; j < cols; ++j)
                for (int i = 0; i < rows; ++i)
                    output[size_t(block+j)*nx+a+i] = tmp[i][j];
        }
    }
}
} // namespace race::sweep
