// Exact, non-contact solver for one-point backgammon. No third party libraries.
#include "board.hpp"
#include "exact.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <unordered_map>
#include <memory>
#include <cstdio>
#include <limits>
#include <cstdlib>
using namespace std;
using U=Exact;
const U ONE=U::scale();
constexpr int P=345;
constexpr int B=16;
struct Node{
    Key k=0;
    int p=0,h=0,rank=0,height=0;
    size_t offset=0;
    array<int,22> start{};
    vector<int> kids;
};
struct Task{int x,q,n;};
struct Solver{
    unordered_map<Key,int,Hash> ids;
    vector<Node> v;
    array<array<int,P+2>,24> limit{},base{};
    array<int,P+2> first{};
    unique_ptr<U[]> data;
    int maxp=0,limitKeys=2000000,horizon=0;
    size_t cells=0;
    uint64_t choices=0,strict=0,visited=0;
    explicit Solver(int lim=2000000):limitKeys(lim){}
    void add(Key x){
        if(!x||!ids.emplace(x,0).second)return;
        if(ids.size()>size_t(limitKeys))throw runtime_error("Layout budget exceeded, use the interval solver or increase RACE_KEYS");
        Node n;n.k=x;n.h=high(x);n.p=pips(x);maxp=max(maxp,n.p);
        v.push_back(std::move(n));
    }
    void enumerate(int d,int left,Key x){
        if(!d||!left){add(x);return;}
        for(int j=0;j<=left;j++)enumerate(d-1,left-j,x+j*mark(d));
    }
    void discover(Key x){
        if(!x||ids.count(x))return;
        add(x);
        for(int a=1;a<=6;a++)for(int b=a;b<=6;b++)
            for(auto z:moves(x,a,b))discover(z);
    }
    void build(size_t budget){
        v.emplace_back();
        sort(v.begin(),v.end(),[](const Node& a,const Node& b){
            return a.p==b.p?a.k<b.k:a.p<b.p;
        });
        for(int i=0;i<int(v.size());i++){
            auto& n=v[i]; ids[n.k]=i;
            if(i==0)continue;
            if(!first[n.p])first[n.p]=i;
            n.rank=i-first[n.p];
            for(int h=0;h+n.h<=24&&h<=23;h++)limit[h][n.p]++;
        }
        // Row z holds V(y,z) for exactly the compatible live y's. Index by
        // y's pip count then its ordinal within that count, sorted by farthest point.
        for(int h=0;h<=23;h++)for(int p=1;p<=maxp;p++)
            base[h][p+1]=base[h][p]+limit[h][p];
        for(auto& n:v){
            n.offset=cells;
            cells+=base[n.h][maxp+1];
        }
        cerr<<"Layouts "<<v.size()-1<<", table bytes "<<cells*sizeof(U)<<"\n";
        if(cells>budget/sizeof(U))throw runtime_error("Table exceeds RACE_MIB budget, try the interval solver");
        array<int,24> mh{};
        for(int i=1;i<int(v.size());i++){
            auto& n=v[i]; int r=0;
            for(int a=1;a<=6;a++) for(int b=a;b<=6;b++){
                n.start[r++]=n.kids.size();
                for(Key z:moves(n.k,a,b)){
                    int k=ids.at(z);
                    if(v[k].p>=n.p||v[k].h>n.h)throw logic_error("Invalid transition");
                    n.height=max(n.height,v[k].height+1);
                    n.kids.push_back(k);
                }
            }
            n.start[21]=n.kids.size();
            mh[n.h]=max(mh[n.h],n.height);
        }
        for(int a=1;a<=23;a++)for(int b=1;a+b<=24;b++)if(mh[a]&&mh[b])
            horizon=max(horizon,min(2*mh[a]-1,2*mh[b]));
        if(horizon>EXPONENT)throw runtime_error("Recompile with -DEXPONENT="+to_string(horizon)+" or higher");
        data.reset(new U[cells]);
        fill_n(data.get(),v.size()-1,U(0)); // off row
    }
    size_t addr(int z,int q)const{return v[z].offset+base[v[z].h][q];}
    U get(Key x,Key y)const{
        const Node& n=v.at(ids.at(x));
        return data[addr(ids.at(y),n.p)+n.rank];
    }
    template<bool audit> pair<uint64_t,uint64_t> evaluate(Task task){
        const auto& x=v[task.x];int q=task.q;
        uint64_t ch=0,un=0;
        for(int col=0;col<task.n;col+=B){
            int m=min(B,task.n-col);
            U sums[B]={},low[B],next[B];
            int r=0;
            for(int a=1;a<=6;a++)for(int b=a;b<=6;b++,r++){
                int s=x.start[r],end=x.start[r+1],w=a==b?1:2;
                const U* src=data.get()+addr(x.kids[s],q)+col;
                for(int j=0;j<m;j++)low[j]=src[j];
                if(audit&&end>s+1)fill_n(next,m,ONE);
                for(int k=s+1;k<end;k++){
                    src=data.get()+addr(x.kids[k],q)+col;
                    for(int j=0;j<m;j++){
                        if(audit)next[j]=min(next[j],max(low[j],src[j]));
                        low[j]=min(low[j],src[j]);
                    }
                }
                if(audit&&end>s+1){
                    ch+=w*m;
                    for(int j=0;j<m;j++)if(low[j]<next[j])un+=w;
                }
                if(w==1){for(int j=0;j<m;j++)sums[j]+=low[j];}
                else for(int j=0;j<m;j++)sums[j]+=2*low[j];
            }
            for(int j=0;j<m;j++)
                data[addr(first[q]+col+j,x.p)+x.rank]=ONE-average36(sums[j]);
        }
        return {ch,un};
    }
    template<bool audit> void run(){
        vector<Task> todo;
        for(int sum=2;sum<=2*maxp;sum++){
            todo.clear();
            for(int p=max(1,sum-maxp);p<=min(maxp,sum-1);p++){
                int q=sum-p;
                if(!first[p]||!first[q])continue;
                for(int i=first[p];i<first[p]+limit[0][p];i++){
                    int n=limit[v[i].h][q];
                    if(!n)break;
                    todo.push_back({i,q,n}); visited+=n;
                }
            }
            uint64_t c=0,u=0;
            #pragma omp parallel for schedule(dynamic,8) if(todo.size()>80) reduction(+:c,u)
            for(size_t i=0;i<todo.size();i++){
                auto a=evaluate<audit>(todo[i]); c+=a.first; u+=a.second;
            }
            choices+=c; strict+=u;
            if(sum%25==0&&visited>1000000)cerr<<"Through "<<sum<<" pips, "<<visited<<" pairs\n";
        }
        if(visited+v.size()-1!=cells)throw logic_error("Wrong number of pairs");
    }
    void write_file(const char* path)const{
        uint32_t t=1;
        if(!*reinterpret_cast<unsigned char*>(&t))throw runtime_error("Requires little-endian machine");
        FILE* f=fopen(path,"wbx");
        if(!f)throw runtime_error("Choose an unused output path");
        fprintf(f,"RAC1 %d %zu %zu %zu\n",EXPONENT,sizeof(U),v.size()-1,cells);
        for(size_t i=1;i<v.size();i++)fprintf(f,"%s\n",show(v[i].k).c_str());
        bool ok=fwrite(data.get(),sizeof(U),cells,f)==cells;
        if(fclose(f)||!ok)throw runtime_error("Table write failed");
    }
};
int main(int argc,char**argv)try{
    auto begin=chrono::steady_clock::now();
    if(argc!=4&&argc!=5)throw invalid_argument("Use race A B a-b or race --sweep maxCheckersPerSide maxDistance [newFile]");
    bool all=string(argv[1])=="--sweep";
    Key x=0,y=0;
    const char* mem=getenv("RACE_MIB"), *lim=getenv("RACE_KEYS");
    Solver t(lim?stoi(lim):2000000);
    if(all){
        int n=stoi(argv[2]),d=stoi(argv[3]);
        if(n<1||n>15||d<1||d>23)throw invalid_argument("Limits are 15 and 23");
        t.enumerate(d,n,0);
    }else{
        if(argc!=4)throw invalid_argument("Use race A B a-b");
        x=parse(argv[1]);y=parse(argv[2]);dice(argv[3]);
        if(high(x)+high(y)>24)throw invalid_argument("Contact position");
        t.discover(x);t.discover(y);
    }
    t.build(size_t(mem?stoull(mem):7000)*1048576);
    if(all)t.run<true>();else t.run<false>();
    cout<<"layouts "<<t.v.size()-1<<"\npairs "<<t.visited<<"\nhorizon_bound "<<t.horizon
        <<"\nexponent "<<EXPONENT<<"\nbytes "<<t.cells*sizeof(U)<<"\n";
    if(all){
        cout<<"choices "<<t.choices<<"\nunique "<<t.strict<<"\nties "<<t.choices-t.strict<<"\n";
        if(argc==5)t.write_file(argv[4]);
    }else{
        auto [a,b]=dice(argv[3]);
        vector<pair<U,Key>> results;
        for(auto z:moves(x,a,b))results.emplace_back(ONE-t.get(y,z),z);
        sort(results.begin(),results.end(),[](const auto& a,const auto& b){return b.first<a.first;});
        cout<<"denominator "<<ONE<<"\npre_roll "<<t.get(x,y)<<"\n";
        for(const auto& [score,z]:results)
            cout<<((score<results[0].first)?"other ":"best ")<<show(z)<<" "<<score<<" "
                <<setprecision(13)<<100.L*static_cast<long double>(score)/static_cast<long double>(ONE)<<"%\n";
    }
    cout<<"seconds "<<chrono::duration<double>(chrono::steady_clock::now()-begin).count()<<"\n";
}catch(const exception& e){cerr<<e.what()<<"\n";return 1;}
