// Browser race evaluator. The caller supplies packed, live, separated boards,
// with the next roller positive. Values are estimates, never certified bounds.
#include "rolls.h"
#include <cmath>
#include <cstdint>
#include <mutex>

namespace {
HomeRolls home_rolls;
FewRolls few_rolls;

// Chance that a side with more checkers, some outside, needs exactly 1..40 rolls, from a small network.
constexpr int R1 = 128, R2 = 64, TIME = 40;
constexpr int PIPS = 361;                             // rows by pip count
float race_weights[24*16*R1 + PIPS*R1 + R1*R2+R2 + R2*TIME+TIME + PIPS*TIME];
struct Rolls { uint64_t a = ~0ull, b = 0; float p[TIME]; };
thread_local Rolls known_rolls[8192];

const float* rolls(const int8_t* men) {                 // men[d] checkers d+1 points from off
    uint64_t a = 0, b = 0;
    for (int i = 0; i < 16; ++i) a |= uint64_t(men[i]) << 4*i;
    for (int i = 16; i < 24; ++i) b |= uint64_t(men[i]) << 4*(i-16);
    Rolls& r = known_rolls[((a ^ b*0x9E3779B97F4A7C15ull)*0xC2B2AE3D27D4EB4Full) >> 51];
    if (r.a == a && r.b == b) return r.p;
    r.a = a; r.b = b;
    const float *e = race_weights, *w = e+24*16*R1, *v = w+PIPS*R1, *u = v+R1*R2+R2, *base = u+R2*TIME+TIME;
    float h[R1], g[R2], top = -1e9, total = 0;
    int pips = 0;
    for (int i = 0; i < 24; ++i) pips += men[i]*(i+1);
    std::copy(w+pips*R1, w+(pips+1)*R1, h);
    for (int i = 0; i < 24; ++i) if (men[i]) for (int j = 0; j < R1; ++j) h[j] += e[(i*16+men[i])*R1+j];
    for (int k = 0; k < R2; ++k) {
        float s = v[R1*R2+k];
        for (int j = 0; j < R1; ++j) if (h[j] > 0) s += h[j]*v[k*R1+j];
        g[k] = s > 0 ? s : 0;
    }
    for (int k = 0; k < TIME; ++k) {
        float s = u[R2*TIME+k]+base[pips*TIME+k];
        for (int j = 0; j < R2; ++j) s += g[j]*u[k*R2+j];
        r.p[k] = s; top = std::max(top, s);
    }
    for (float& q : r.p) { q = std::exp(q-top); total += q; }
    for (float& q : r.p) q /= total;
    return r.p;
}

const float* chances(const int8_t* men, int& n) {
    n = SPAN;
    if (std::all_of(men+6, men+24, [](int8_t c) { return c == 0; })) return home_rolls.p[home_rolls.number(men)];
    int total = 0;
    for (int i = 0; i < 24; ++i) total += men[i];
    if (total <= 4) return few_rolls.p[few_rolls.number(men)];
    n = TIME;
    return rolls(men);
}

float race_value(const int8_t* p) {
    int8_t own[24], other[24];
    for (int i = 0; i < 24; ++i) { own[i] = std::max<int>(p[i], 0); other[i] = std::max<int>(-p[23-i], 0); }
    int na, nb;
    // Both sides may hash to the same cache entry. Keep the first distribution.
    float a[TIME];
    const float* first = chances(own, na);
    std::copy_n(first, na, a);
    const float* b = chances(other, nb);
    float win = 0, late = 0;
    for (int n = TIME-1; n >= 0; --n) {
        if (n < nb) late += b[n];
        if (n < na) win += a[n]*late;
    }
    return std::min(std::max(win, 0.f), 1.f);
}

} // namespace

extern "C" int light_init(const float* weights, int count) {
    if (count != int(sizeof race_weights / sizeof(float))) return 0;
    static std::once_flag init;
    std::call_once(init, [=] {
        std::copy_n(weights, count, race_weights);
        home_rolls.build();
        few_rolls.build();
    });
    return 1;
}

extern "C" void light_win(const int8_t* packed, int count, float* out) {
    for (int i = 0; i < count; ++i) out[i] = race_value(packed + 30*i);
}
