// Rolls that reach a point, for the dice counts. Checkers travel from 24 to 1.
#include <algorithm>
#include <array>
#include <cstdint>

namespace {
using Side = std::array<int,26>;  // nonnegative, own distance numbering
using Bits = uint64_t;
constexpr Bits dice(int a, int b) {
    return (Bits(1)<<((a-1)*6+b-1)) | (Bits(1)<<((b-1)*6+a-1));
}
constexpr Bits face(int a) {
    Bits m=0;
    for(int b=1;b<=6;b++) m|=dice(a,b);
    return m;
}
constexpr std::array<Bits,7> faces{0,face(1),face(2),face(3),face(4),face(5),face(6)};
int pop(Bits m) { return __builtin_popcountll(m); }

// Available paths to one blot. Start with direct rolls, then sums and
// doublets. A bar checker must be entered first. This is a geometric
// approximation, ignoring the compulsory use of the higher die / both dice.
Bits paths(const Side& a, const Side& b, int target) {
    Bits r=0;
    const int bar=a[25];
    for(int d=1; d<=6 && target+d<=25; ++d) {
        int mid=target+d;
        if(a[mid]) {
            if(!bar || mid==25) r|=faces[d];
            else if(bar==1) {
                for(int e=1;e<=6;e++) if(b[e]<2) r|=dice(d,e);
            } else if(bar<=3 && b[d]<2) {
                // A double can enter two or three men before a direct hit.
                r|=dice(d,d);
            }
        }
        if(mid==25 || b[25-mid]>=2) continue;
        for(int e=1; e<=6 && mid+e<=25; ++e)
            if(a[mid+e] && (!bar || (mid+e==25 && bar==1))) r|=dice(d,e);
        if(bar && b[d]>=2) continue;
        for(int k=2;k<=4 && target+k*d<=25;k++) {
            int from=target+k*d;
            if(a[from] && bar+k-(from==25)<=4) r|=dice(d,d);
            if(from<25 && b[25-from]>=2) break;
        }
    }
    return r;
}
}
