// Cubeless one-point bearoff. Both layouts must be within points 1..6.
// c++ -std=c++17 -O3 -march=native -fopenmp home_solver.cpp -o home_solver
// No libraries or data files required. OpenMP optional. Use -DWIDE for 64 bits or -DEXACT for exact integers.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <cstdio>
#include <type_traits>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#ifdef _OPENMP
#include <omp.h>
#endif
using namespace std;
#ifdef EXACT
#include "exact.hpp"
using U=Exact;
using W=Exact;
const U S=Exact::scale();
#else
#ifdef WIDE
using U=uint64_t;
using W=uint64_t;
constexpr U S=(numeric_limits<U>::max()-18)/36;
#else
using U=uint32_t;
using W=uint64_t;
constexpr U S=numeric_limits<U>::max();
#endif
inline U average36(W n){return U((n+18)/36);}
#endif
struct Counts{uint64_t choice=0,strict=0;};
constexpr int B=32;
constexpr int step(int k){return 1<<(4*(k-1));}
int parse(const string& s) {
    int k=0,n=0;
    if(s.empty()||s.back()==',') throw invalid_argument("Missing point");
    istringstream is(s);
    string t;
    while(getline(is,t,',')){
        if(t.size()!=1||t[0]<'1'||t[0]>'6'||++n>15)
            throw invalid_argument("Use one to fifteen distances on points 1 through 6");
        k+=step(t[0]-'0');
    }
    return k;
}
string show(int key){
    if(!key) return "off";
    string s;
    for(int d=6;d;--d) for(int i=(key/step(d))&15;i;--i){
        if(!s.empty()) s+=',';
        s+=char('0'+d);
    }
    return s;
}
int pips(int k) {
    int s=0;
    for(int i=1;i<=6;++i) s+=i*((k/step(i))&15);
    return s;
}
void walk(int k,int d,int e,int n,vector<int>& dest){
    if(!k||!n){dest.push_back(k);return;}
    int h=6;
    while(!(k&(15*step(h)))) --h;
    if(h<d) walk(k-step(h),e,e,n-1,dest);
    else for(int i=d;i<=h;i++) if(k&(15*step(i)))
        walk(k-step(i)+(i>d?step(i-d):0),e,e,n-1,dest);
}
vector<int> leaves(int k,int d,int e){
    vector<int> a;
    walk(k,d,e,d==e?4:2,a);
    if(d!=e) walk(k,e,d,2,a);
    sort(a.begin(),a.end());
    a.erase(unique(a.begin(),a.end()),a.end());
    return a;
}
// A board is represented by its pip total, its position among rows, and
// its possibly wrapped column index. At most 25 successive groups are live.
struct Node{
    int key,pip,col,height;
    vector<int> kids;
    array<int,22> offsets;
};
struct Block{int first,n;};
struct Solver{
    vector<Node> nodes;
    unordered_map<int,int> index;
    array<vector<Block>,91> blocks;
    int stride=0;
    unique_ptr<U[]> data;
    vector<pair<int,int>> keys;
    uint64_t evaluations=0,choice=0,strict=0;
    int heightMax=0;
    void enumerate(int pt,int left,int key){
        if(!pt) {
            if(key){keys.emplace_back(pips(key),key);index.emplace(key,-1);}
            return;
        }
        for(int n=0;n<=left;n++)enumerate(pt-1,left-n,key+step(pt)*n);
    }
    void discover(int k){
        if(!k||!index.emplace(k,-1).second) return;
        keys.emplace_back(pips(k),k);
        for(int a=1;a<=6;a++) for(int b=a;b<=6;b++)
            for(int z:leaves(k,a,b)) discover(z);
    }
    void build(int x,int y){
        if(x){ discover(x); discover(y); } else enumerate(6,y,0);
        sort(keys.begin(),keys.end());
        nodes.reserve(keys.size()+1);
        nodes.push_back(Node{});
        index[0]=0;
        int next=0;
        array<int,91> ends{};
        for(int p=1;p<=90;p++){
            int at=int(nodes.size());
            while(nodes.size()<=keys.size() && keys[nodes.size()-1].first==p){
                int k=keys[nodes.size()-1].second;
                Node u{k,p,next++,0,{},{}};
                int r=0;
                for(int a=1;a<=6;a++) for(int b=a;b<=6;b++){
                    u.offsets[r++]=int(u.kids.size());
                    for(int z:leaves(k,a,b)){
                        int id=index.at(z);
                        if(id<0 || p-nodes[id].pip>24) throw logic_error("Bad order");
                        u.kids.push_back(id);
                        u.height=max(u.height,1+nodes[id].height);
                    }
                }
                u.offsets[21]=int(u.kids.size());
                index[k]=int(nodes.size());
                heightMax=max(heightMax,u.height);
                nodes.push_back(move(u));
            }
            for(int a=at;a<int(nodes.size());a+=B)
                blocks[p].push_back({a,min(B,int(nodes.size())-a)});
            next=(next+B-1)/B*B;
            ends[p]=next;
            stride=max(stride,next-ends[max(0,p-25)]);
        }
        if(heightMax>33)throw logic_error("Duration bound exceeded");
        for(auto& n:nodes)n.col%=stride;
        size_t count=nodes.size()*size_t(stride);
        cerr<<"Live layouts "<<keys.size()<<", working array "<<count*sizeof(U)<<" bytes\n";
        data.reset(new U[count]);
        // Each row stores the value of a given mover against this opponent.
        // Column tiles are padded with zeros only for unused SIMD lanes.
        #pragma omp parallel for schedule(static)
        for(size_t i=0;i<nodes.size();i++) fill_n(data.get()+i*stride,stride,U(0));
    }
    const U* src(int row,int col)const{return data.get()+size_t(row)*stride+col;}
    template<bool audit> Counts tile(Block a,Block b){
        Counts count;
        // a is the moving side, b the opponent. All dependencies are on
        // earlier pip sums. Compute B consecutive opponents per inner loop.
        alignas(64) U out[B][B];
        const int from=nodes[b.first].col;
        for(int i=0;i<a.n;i++){
            const Node& n=nodes[a.first+i];
            alignas(64) W acc[B]={};
            alignas(64) U cur[B],second[B];
            int r=0;
            for(int d=1;d<=6;d++)for(int e=d;e<=6;e++,r++){
                int s=n.offsets[r],h=n.offsets[r+1];
                const U* v=src(n.kids[s],from);
                memcpy(cur,v,sizeof(cur));
                if(audit) fill_n(second,B,S);
                for(int k=s+1;k<h;k++){
                    const U* t=src(n.kids[k],from);
                    #pragma omp simd
                    for(int j=0;j<B;j++){
                        if(audit)second[j]=min(second[j],max(cur[j],t[j]));
                        cur[j]=min(cur[j],t[j]);
                    }
                }
                uint64_t w=d==e?1:2;
                if(audit && h-s>=2){
                    // A gap greater than 2*heightMax-1 grid units certifies a
                    // unique optimum even with the largest child error.
                    int strictHere=0;
#ifdef EXACT
                    for(int j=0;j<b.n;j++) strictHere+=(cur[j]<second[j]);
#else
                    const U limit=U(2*heightMax-1);
                    #pragma omp simd reduction(+:strictHere)
                    for(int j=0;j<b.n;j++) strictHere+=(second[j]-cur[j]>limit);
#endif
                    count.choice+=w*b.n;
                    count.strict+=w*strictHere;
                }
                #pragma omp simd
                for(int j=0;j<B;j++) acc[j]+=w*cur[j];
            }
            #pragma omp simd
            for(int j=0;j<B;j++) out[i][j]=S-average36(acc[j]);
        }
        const int to=nodes[a.first].col;
        for(int j=0;j<b.n;j++){
            U* v=data.get()+size_t(b.first+j)*stride+to;
            for(int i=0;i<a.n;i++)v[i]=out[i][j];
        }
        return count;
    }
    // Optional table files are ordered by (sum of pips, mover pips,
    // opponent layout ID, mover layout ID). Each row occupies at most
    // two consecutive spans of the rolling array.
    void write_layer(int total,FILE* out){
        for(int p=max(1,total-90);p<=min(90,total-1);p++){
            const auto &a=blocks[p],&b=blocks[total-p];
            if(a.empty()||b.empty())continue;
            int start=nodes[a.front().first].col;
            int length=a.back().first+a.back().n-a.front().first;
            int first=min(length,stride-start);
            for(int row=b.front().first;row<b.back().first+b.back().n;row++){
                if(fwrite(src(row,start),sizeof(U),first,out)!=size_t(first)
                   ||(length>first && fwrite(src(row,0),sizeof(U),length-first,out)!=size_t(length-first)))
                    throw runtime_error("Could not write table layer");
            }
        }
    }
    template<bool audit=false> void solve(int cap,ostream* dump=nullptr,FILE* out=nullptr){
        if(out){
            static_assert(is_trivially_copyable_v<U>);
            uint32_t tag=1;
            if(*reinterpret_cast<unsigned char*>(&tag)!=1)throw runtime_error("Use little-endian hardware");
            fprintf(out,"PRT1 %zu %zu\n",sizeof(U),keys.size());
            for(size_t i=1;i<nodes.size();i++)fprintf(out,"%d %d\n",nodes[i].key,nodes[i].height);
            if(ferror(out))throw runtime_error("Could not write table header");
        }
        if(dump) {
            *dump<<"denominator "<<uint64_t(2)*S<<"\n";
            for(size_t i=1;i<nodes.size();i++)
                *dump<<i<<' '<<show(nodes[i].key)<<' '<<nodes[i].height<<"\n";
            *dump<<"values\n";
        }
        vector<pair<Block,Block>> tasks;
        for(int total=2;total<=cap;total++){
            tasks.clear();
            for(int p=max(1,total-90);p<=min(90,total-1);p++){
                for(auto a:blocks[p]) for(auto b:blocks[total-p]){
                    tasks.emplace_back(a,b);
                    evaluations+=a.n*b.n;
                }
            }
            uint64_t ch=0,st=0;
            #pragma omp parallel for schedule(dynamic,16) if(tasks.size()>96) reduction(+:ch,st)
            for(size_t k=0;k<tasks.size();k++){
                Counts c=tile<audit>(tasks[k].first,tasks[k].second);
                ch+=c.choice;
                st+=c.strict;
            }
            choice+=ch;
            strict+=st;
            if(out)write_layer(total,out);
            if(dump)for(auto [a,b]:tasks)for(int i=a.first;i<a.first+a.n;i++)
                for(int j=b.first;j<b.first+b.n;j++)
                    *dump<<i<<' '<<j<<' '<<*src(j,nodes[i].col)<<"\n";
            if(audit && total%20==0)cerr<<"Total pips "<<total<<", pairs "<<evaluations<<"\n";
        }
    }
    U result(int x,int y)const{
        return *src(index.at(y),nodes[index.at(x)].col);
    }
    int height(int x)const{return nodes[index.at(x)].height;}
};
struct Score{
    U q;
    int err,k;
    // q / S is within err / (2*S) of the exact game value.
#ifdef EXACT
    W low()const{return 2*q;}
    W high()const{return 2*q;}
#else
    W low()const{return uint64_t(2)*q>W(err)?uint64_t(2)*q-err:0;}
    W high()const{return min(uint64_t(2)*q+err,uint64_t(2)*S);}
#endif
};
void line(const string& label,Score z){
    cout<<label<<' '<<z.low()<<' '<<z.high()<<"  "<<setprecision(12)
        <<(100.0L*static_cast<long double>(z.q)/static_cast<long double>(S))<<"%\n";
}
int main(int argc,char**argv)try{
    if((argc==3||argc==4||argc==5)&&string(argv[1])=="--sweep"){
        int n=stoi(argv[2]);
        if(n<1||n>15) throw invalid_argument("Use checker count 1..15");
        bool dump=argc==4;
        if(dump && (n>6||string(argv[3])!="--dump"))throw invalid_argument("Optional --dump is for validation with 1..6 checkers.");
        auto closer=[](FILE* f){ fclose(f); };
        unique_ptr<FILE,decltype(closer)> out(nullptr,closer);
        if(argc==5){
            if(string(argv[3])!="--table")throw invalid_argument("Use --sweep N --table NEWFILE");
            out.reset(fopen(argv[4],"wbx"));
            if(!out)throw runtime_error("Cannot create a new file at that path");
        }
        auto t=chrono::steady_clock::now();
        Solver tab;
        tab.build(0,n);
        tab.solve<true>(12*n,dump?&cout:nullptr,out.get());
        if(out && fclose(out.release()))throw runtime_error("Could not finish table file");
        if(tab.evaluations!=tab.keys.size()*tab.keys.size())throw logic_error("Missing pairs");
        cout<<"summary\ncheckers "<<n<<"\nscale "<<S<<"\nmax_turns "<<tab.heightMax
            <<"\nlayouts "<<tab.keys.size()<<"\npairs "<<tab.evaluations
            <<"\nordered_rolls "<<tab.evaluations*36<<"\nchoices "<<tab.choice
#ifdef EXACT
            <<"\nexact_unique "<<tab.strict<<"\nexact_ties "<<tab.choice-tab.strict
#else
            <<"\nstrict_certificates "<<tab.strict<<"\nuncertain "<<tab.choice-tab.strict
#endif
            <<"\nworking_array_bytes "<<tab.nodes.size()*size_t(tab.stride)*sizeof(U)
            <<"\nseconds "<<chrono::duration<double>(chrono::steady_clock::now()-t).count()<<"\n";
        return 0;
    }
    if(argc!=4)throw invalid_argument("Usage: ./home_solver 5,4,4,3 6,6,6 1-1");
    int x=parse(argv[1]),y=parse(argv[2]);
    string r=argv[3];
    if(r.size()!=3||r[1]!='-'||r[0]<'1'||r[0]>'6'||r[2]<'1'||r[2]>'6')
        throw invalid_argument("Use dice like 4-2");
    auto start=chrono::steady_clock::now();
    auto opts=leaves(x,r[0]-'0',r[2]-'0');
    Solver tab;
    tab.build(x,y);
    tab.solve(pips(x)+pips(y));
    cout<<"denominator "<<uint64_t(2)*S<<'\n';
    line("pre-roll",{tab.result(x,y),tab.height(x)+tab.height(y),x});
    vector<Score> scores;
    for(int z:opts)scores.push_back({S-tab.result(y,z),z?tab.height(y)+tab.height(z):0,z});
    sort(scores.begin(),scores.end(),[](Score a,Score b){return a.low()>b.low();});
    bool cert=true;
    for(size_t i=0;i<scores.size();i++){
        line(show(scores[i].k),scores[i]);
        if(i&&scores[i].high()>scores[0].low())cert=false;
    }
    cout<<(cert?"certified ":"unresolved ")<<show(scores[0].k)<<'\n';
    cerr<<tab.evaluations<<" ordered pairs, "
        <<chrono::duration<double>(chrono::steady_clock::now()-start).count()<<" seconds\n";
    return cert?0:2;
}catch(const exception& e){cerr<<e.what()<<'\n';return 1;}
