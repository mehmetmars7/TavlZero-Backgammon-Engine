// DMP, two-sided, six home points, up to eight unborne checkers per side.
// This region has no hits, blocks, bar, or future contact.
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>

constexpr int N = 3003, CODES = 531441;
constexpr int POW9[] = {1,9,81,729,6561,59049};
using Moves = std::vector<int>;
static int32_t index_of[CODES];
static Moves moves[N][21];

// A non-empty side can always play a die. If a checker finishes the game
// before both dice are used, the unique resulting empty side is still legal.
static void expand(Moves& out, int code, int die, int next, int left) {
    if (code == 0 || !left) {
        out.push_back(index_of[code]);
        return;
    }
    bool highest = true;
    for (int p=5; p>=0; --p) {
        if (code / POW9[p] % 9 == 0) continue;
        if (p+1 < die && !highest) break;
        int child = code - POW9[p] + (p >= die ? POW9[p-die] : 0);
        expand(out, child, next, next, left-1);
        highest = false;
    }
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    int count=0, weight[21]={};
    for (int c=0; c<CODES; ++c) {
        int total=0;
        for (int m=c; m; m/=9) total += m%9;
        index_of[c] = total>8 ? -1 : count++;
        if (total==0 || total>8) continue;
        const int i=index_of[c];
        int d=0;
        for (int a=1; a<=6; ++a) for (int b=1; b<=a; ++b, ++d) {
            Moves& x=moves[i][d];
            weight[d] = (a==b) ? 1 : 2;
            expand(x,c,a,b,a==b?4:2);
            if (a!=b) expand(x,c,b,a,2);
            std::sort(x.begin(),x.end());
            x.erase(std::unique(x.begin(),x.end()),x.end());
            assert(!x.empty() && x.front()>=0 && x.back()<i);
        }
    }
    assert(count==N);
    // Every move strictly decreases its base-9 code. Fill a new row below
    // the diagonal, then a new column up to and including the diagonal.
    std::vector<double> table(N*N);
    auto solve = [&](int i, int j) {
        double sum=0;
        const double *opp = table.data()+j*N;
        for (int d=0; d<21; ++d) {
            double best=1;
            for (int k : moves[i][d]) best=std::min(best,opp[k]);
            sum += weight[d]*(1-best);
        }
        table[i*N+j]=sum/36;
    };
    for (int i=1; i<N; ++i) {
        table[i]=1;
        for (int j=1; j<i; ++j) solve(i,j);
        for (int j=1; j<=i; ++j) solve(j,i);
    }
    std::vector<float> values(table.begin(),table.end());
    std::ofstream out(argv[1],std::ios::binary);
    out.write(reinterpret_cast<const char *>(index_of),sizeof(index_of));
    out.write(reinterpret_cast<const char *>(values.data()),values.size()*sizeof(float));
    out.close();
    if (!out) return 1;
    std::cout << "sides=" << N << " pairs=" << N*N << " rolls=" << (N-1)*(N-1)*21 << "\n";
}
