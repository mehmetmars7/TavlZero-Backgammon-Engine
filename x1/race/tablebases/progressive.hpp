// Internal extension of the packet builder. One fair bit of the
// prospective deadline is disclosed per observed roll. Coefficients may
// also wait through a bounded number of turns before that disclosure.
struct Progressive : Builder {
    int order,delay,states,steps,row;
    std::vector<Small> coded;
    Progressive(const internal::ProfileData& source,int k,int t,int d)
        :Builder(source,-1,t),order(k),delay(d),states(1+k*(d+1)),steps(t+1),
         row(1+t*(d+1)),coded(n*k*row*3) {}

    int node(int k,int d=0) const {return k ? 1+(k-1)*(delay+1)+d : 0;}
    Small* record(int i,int side,int k) {
        return coded.data()+((size_t(side)*n+rank[i])*order+k-1)*row;
    }
    template<class V>
    void pack_row(int i,int side,int k,const V* cells,int shift) {
        auto* rec=record(i,side,k);
        V maxval=0;
        for (int d=0;d<=delay;++d) for (int t=1;t<=times;++t)
            maxval=std::max(maxval,cells[d*steps+t]);
        Num high=Num(maxval)<<shift;
        require(high<=S,"progressive scale overflow");
        int b=high?std::max(0,64-__builtin_clzll(high)-15):0;
        *rec++=Small(b);
        for (int d=0;d<=delay;++d) for (int t=1;t<=times;++t) {
            auto q=cells[d*steps+t];
            require(t>=k+d || q==0,"invalid progressive schedule");
            *rec++=Small((Num(q)<<shift)>>b);
        }
    }

    void decompose() {
        const int size=states*steps;
        std::vector<Mass> f(n*size);
        f[0]=A; // absorbing child has no remaining turns
        uint64_t useful=0,raw=0,moment=0;
        for (int p=1;p<=ids.maxp;++p) {
            #pragma omp parallel for if(ids.width(p)>300) schedule(static) reduction(+:raw,useful,moment)
            for (int i=ids.first[p];i<ids.first[p+1];++i) {
                Mass m[maximum_columns]{};
                transfer(i,f.data(),m,size);
                auto* out=f.data()+size_t(i)*size;
                for (int k=1;k<=order;k++) pack_row(i,1,k,m+node(k)*steps,22);
                // A child with m remaining turns corresponds to m+1 in
                // the parent. Pair only children on this same level.
                // Consume the shortest delays first when forming a pair.
                for (int k=0;k<=order;k++) {
                    const int dmax=k ? delay:0;
                    auto a=m+node(k)*steps;
                    for (int t=0;t<times;++t) {
                        Mass left=0,right=0;
                        for (int d=0;d<=dmax;d++) {
                            left+=a[d*steps+t]; right+=a[d*steps+t+1];
                        }
                        const Mass pair=k==order?0:std::min(left,right);
                        if (pair) {
                            out[node(k+1)*steps+t+1]+=2*pair;
                            for (int u=t;u<=t+1;u++) {
                                Mass need=pair;
                                for (int d=0;d<=dmax && need;d++) {
                                    Mass& slot=a[d*steps+u];
                                    Mass used=std::min(need,slot);
                                    slot-=used;need-=used;
                                }
                                require(!need,"progressive overspend");
                            }
                        }
                        for (int d=0;d<=dmax;d++)
                            out[node(k,std::min(dmax,d+1))*steps+t+1]+=a[d*steps+t];
                    }
                }
                Mass total=0;
                for (int t=1;t<=times;++t) total+=out[t];
                auto loss=total;
                for (int k=1;k<=order;k++) {
                    pack_row(i,0,k,out+node(k)*steps,22);
                    for (int d=0;d<=delay;d++) for (int t=1;t<=times;t++) {
                        const auto value=out[node(k,d)*steps+t];
                        total+=value;
                        moment+=k*uint64_t(value);
                    }
                }
                require(total<=A,"overfull progressive distribution");
                raw+=total;
                useful+=total-loss;
            }
        }
        double z=double(A)*(n-1);
        std::cout<<"common_mass "<<raw/z<<" concealed_mass "<<useful/z<<" bits "<<moment/z<<std::endl;
        report("transfer",order);
    }

    void response() {
        // Each iteration lengthens the hidden sum by one bit. B for
        // the undelayed k-bit case uses undelayed k-1; each extra delay
        // simply performs one step of the ordinary Bellman operator.
        std::vector<Num> previous(n*steps),next(n*steps),delayed(n*steps),loss(n*(delay+1)*steps);
        for (int i=0;i<ids.size();i++) for (int t=0;t<=times;t++)
            previous[size_t(i)*steps+t]=v[i].get(0,t);
        std::fill_n(next.begin(),steps,S);
        std::fill_n(delayed.begin(),steps,S);
        for (int k=1;k<=order;k++) {
            for (int d=0;d<=delay;d++) {
                const Num* base=d?delayed.data():previous.data();
                #pragma omp parallel for schedule(static)
                for (int i=1;i<ids.size();++i) {
                    const auto* moves=game.rows[i].at;
                    Num sum[limit+1]{};
                    for (int r=0;r<21;r++) {
                        Num best[limit+1]{};
                        for (auto h=moves[r];h<moves[r+1];++h) {
                            const Num* a=base+size_t(game.kids[h])*steps;
                            for (int t=k+d;t<=times;t++)
                                best[t]=std::max(best[t],a[t-1]+(d ? 0 : a[t]));
                        }
                        for (int t=k+d;t<=times;t++) sum[t]+=rolls[r].weight()*best[t];
                    }
                    auto* out=next.data()+size_t(i)*steps;
                    auto* dest=loss.data()+(size_t(i)*(delay+1)+d)*steps;
                    const Num den=d?36:72;
                    for (int t=0;t<=times;t++) {
                        out[t]=(sum[t]+den-1)/den;
                        if (t<k+d) {dest[t]=0; continue;}
                        Num full=0,w=1;
                        for (int j=0;j<=k;++j) {
                            const int a=t+j;
                            Num p=v[i].get(0,a);
                            if (a<v[i].h) p=sub(p,eps*a);
                            full+=w*p;
                            w=w*(k-j)/(j+1);
                        }
                        dest[t]=sub(full>>k,out[t]);
                    }
                }
                if (!d) previous=next;
                std::swap(next,delayed);
            }
            for (int i=1;i<ids.size();i++)
                pack_row(i,2,k,loss.data()+size_t(i)*(delay+1)*steps,0);
            report("progressive_loss",k);
        }
    }

    void save(const std::string& path) {
        identify();
        decompose();
        std::vector<PolicySet>().swap(policies);
        response();
        std::string tmp=path+".part";
        std::ofstream f;
        f.exceptions(std::ios::failbit|std::ios::badbit);
        f.open(tmp,std::ios::binary);
        std::ostringstream s;
        s<<"RPG1 "<<n<<' '<<order<<' '<<times<<' '<<delay<<' '<<data.digest;
        auto line=s.str();
        line.resize((line.size()+64)/64*64-1,' ');
        f<<line<<'\n';
        f.write(reinterpret_cast<const char*>(coded.data()),coded.size()*sizeof(Small));
        f.close();
        fs::rename(tmp,path);
        internal::File file(path);
        std::cout<<"bytes "<<file.length<<" sha256 "<<file.hash()<<std::endl;
        report("saved",order);
    }
};
