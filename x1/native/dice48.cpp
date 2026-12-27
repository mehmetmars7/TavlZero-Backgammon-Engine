// 24 dice counts for each side. Only the board is used.
#include "board.cpp"
namespace {
// G=0 full, 1 shots, 2 construction, 3 movement, 4 joint events.
template<int G, typename T>
inline void compute(const Side& a,const Side& b,T* x) {
    Bits shot[4]{}, any=0, duplicate=0, hit_cover=0, cover=0, build=0, attack=0;
    int squared=0, singles=0;
    if constexpr(G!=3) for (int i=24; i>=1; --i) {
        if (G!=2 && G!=3 && b[25-i]==1) {
            const auto m=paths(a,b,i);
            squared+=pop(m & ~any)*i*i;
            duplicate |= any & m;
            any |= m;
            shot[(i-1)/6] |= m;
            singles+=pop(m);
        }
        if (G==1 || G==3 || i>11 || b[25-i]>=2 || a[i]>=2) continue;
        if (a[i]) {
            cover |= paths(a,b,i);
        } else if (!a[25]) {
            // Direct two-builder combinations, without stripping a made point.
            Bits possible=0;
            for(int d=1;d<=6;d++) {
                if (!a[i+d] || a[i+d]==2) continue;
                for(int e=1;e<d;e++) if (a[i+e] && a[i+e]!=2) possible |= dice(d,e);
                if (a[i+d]>=4) possible |= dice(d,d);
            }
            if (i<=6 && b[25-i]==1) hit_cover |= possible;
            if (i<=6) attack |= possible;
            if (i>=4 && i<=8) build |= possible;
        }
    }
    int rear=25, enemy=25;
    if constexpr(G!=1 && G!=2) while (rear && !a[rear]) --rear;
    if constexpr(G!=1 && G!=2) while (enemy && !b[enemy]) --enemy;
    int free=0, past=0, outside=0, escape=0, travel=0, second=0, choice=0;
    int both=0, exclusive=0, needs=0, enter=0, adjacent=0, from_anchor=0;
    // Advance the rearmost checker as far as either dice order permits.
    // Keep the opponent fixed, allowing hits. Multiple men on the bar first
    // spend dice on entry. Off-board landings are left to the race module.
    if constexpr(G!=1 && G!=2) for (int d=1;d<=6;d++) for (int e=d;e<=6;e++) {
        const int w=d==e?1:2;
        auto reach = [&](int first,int last) {
            int p=rear, bar=a[25];
            const int limit=first==last ? 4 : 2;
            for (int k=0;k<limit;k++) {
                const int step=k==0 ? first : last;
                int to=(bar ? 25 : p)-step;
                if (to<1 || b[25-to]>=2) break;
                if (!k || !bar) p=to;
                if (bar) --bar;
            }
            return rear-p;
        };
        const int dist=std::max(reach(d,e),reach(e,d));
        const bool escapes=dist>0 && rear-dist+enemy<=24;
        const bool hit=(any & dice(d,e))!=0;
        const bool making=((build|attack|cover) & dice(d,e))!=0;
        free+=w*(dist>0);
        past+=w*(escapes);
        outside+=w*(rear>=19 && rear-dist<19);
        escape+=w*(dist>=6);
        travel+=w*(dist);
        second+=w*(dist>std::max(d,e));
        choice+=w*(escapes && hit);
        both+=w*(hit && making);
        exclusive+=w*(hit != making);
        needs+=w*(!hit && !making && !escapes);
        enter+=w*(a[25]>=2 && b[d]<2 && b[e]<2);
        adjacent+=w*(dist>0 && rear-dist+enemy==26);
        from_anchor+=w*(a[rear]>=2 && rear<25 && escapes);
    }
    if constexpr(G==0 || G==1) {
        for(int j=0;j<4;j++) x[j]=pop(shot[j]);
        x[4]=pop(duplicate);
        x[5]=sizeof(T)==1 ? std::min(255,singles) : singles;
        x[6]=sizeof(T)==1 ? (squared+48)/96 : squared;
    }
    if constexpr(G==0 || G==2) {
        x[7]=pop(cover); x[8]=pop(hit_cover); x[9]=pop(attack); x[10]=pop(build);
    }
    if constexpr(G==0 || G==3) {
        x[11]=free; x[12]=past; x[13]=outside; x[14]=escape; x[15]=sizeof(T)==1 ? (travel+1)/2 : travel; x[16]=second;
        x[21]=enter; x[22]=adjacent; x[23]=from_anchor;
    }
    if constexpr(G==0 || G==4) {
        x[17]=choice; x[18]=both; x[19]=exclusive; x[20]=needs;
    }
}
template<int G,typename T>
void batch(const int8_t* p,int n,T* out,int threads) {
    #pragma omp parallel for schedule(static) num_threads(threads) if(threads>1 && n>=512)
    for(int i=0;i<n;i++) {
        const auto q=p+30*i;
        Side a{},b{};
        for(int j=1;j<=24;j++) {
            a[j]=std::max(0,int(q[j-1]));
            b[25-j]=std::max(0,-int(q[j-1]));
        }
        a[25]=q[24]; b[25]=q[25];
        compute<G>(a,b,out+48*i);
        compute<G>(b,a,out+48*i+24);
    }
}
}
extern "C" void dice48(const int8_t* p,int n,uint8_t* out,int threads,int group) {
    threads=std::clamp(threads,1,20);
    switch(group) {
        case 1: return batch<1>(p,n,out,threads);
        case 2: return batch<2>(p,n,out,threads);
        case 3: return batch<3>(p,n,out,threads);
        case 4: return batch<4>(p,n,out,threads);
        default: return batch<0>(p,n,out,threads);
    }
}
