// How many rolls one side needs to finish, playing to need the fewest on average.
#pragma once
#include <algorithm>
#include <vector>

constexpr int SPAN = 24;                               // rolls 1..24, the last place also holds more

// Every way to place up to MEN checkers on the last POINTS points. COUNT is C(POINTS+MEN, MEN).
template<int POINTS, int MEN, int COUNT>
struct RollTable {
    int choose[POINTS+MEN+1][POINTS+1];
    float p[COUNT][SPAN];

    // Moves only lower the number, so a position comes after all it can reach.
    template<class T> int number(const T* men) const { // men[d] checkers d+1 points from off
        int at = 0, sum = 0;
        for (int k = 0; k < POINTS; ++k) { sum += men[POINTS-1-k]; at += choose[sum+k][k+1]; }
        return at;
    }

    void build() {
        for (int n = 0; n <= POINTS+MEN; ++n) for (int k = 0; k <= POINTS; ++k) choose[n][k] = k == 0 ? 1 : n == 0 ? 0 : choose[n-1][k-1]+choose[n-1][k];
        std::vector<float> average(COUNT);
        std::fill(p[0], p[0]+SPAN, 0.f);
        int men[POINTS];
        for (int i = 1; i < COUNT; ++i) {
            for (int rest = i, k = POINTS-1, above = 0; k >= 0; --k) {      // number back to position
                int s = k;
                while (s+1 < POINTS+MEN && choose[s+1][k+1] <= rest) ++s;
                rest -= choose[s][k+1];
                if (k < POINTS-1) men[POINTS-2-k] = above-(s-k);
                above = s-k;
                if (!k) men[POINTS-1] = above;
            }
            double sum[SPAN] = {}, mean = 0;
            for (int a = 1; a <= 6; ++a) for (int b = 1; b <= a; ++b) {
                int best = -1;
                play(men, a, b, a == b ? 4 : 2, average, best);
                if (a != b) play(men, b, a, 2, average, best);
                const double w = (a == b ? 1 : 2)/36.;
                if (!best) sum[0] += w;
                else for (int t = 0; t < SPAN; ++t) sum[std::min(t+1, SPAN-1)] += w*p[best][t];
            }
            for (int t = 0; t < SPAN; ++t) { p[i][t] = sum[t]; mean += (t+1)*sum[t]; }
            average[i] = mean;
        }
    }

private:
    void play(int* men, int die, int next, int left, const std::vector<float>& average, int& best) const {
        int top = POINTS-1;
        while (top >= 0 && !men[top]) --top;
        if (top < 0 || !left) {
            const int n = number(men);
            if (best < 0 || average[n] < average[best]) best = n;
            return;
        }
        for (int d = top; d >= 0; --d) {
            if (!men[d]) continue;
            if (d < die && (top > 5 || (d+1 < die && d != top))) break;     // no bearing off, or not from here
            --men[d];
            if (d >= die) ++men[d-die];
            play(men, next, next, left-1, average, best);
            if (d >= die) --men[d-die];
            ++men[d];
        }
    }
};
using HomeRolls = RollTable<6, 15, 54264>;              // any side that is home
using FewRolls = RollTable<24, 4, 20475>;               // up to four checkers anywhere
