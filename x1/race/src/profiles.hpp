#pragma once
#include "race/abstract.hpp"
#include "tables.hpp"

namespace race::internal {
struct ProfileData {
    File file;
    std::string digest;
    profile::Geometry family;
    std::optional<profile::Ranking> rank;
    std::optional<abstract::Ranking> aggregate;
    const uint64_t* directory;
    const profile::Code* codes;
    std::vector<profile::Num> expanded;
    uint64_t count;
    int n;
    size_t words;
    ProfileData(const std::string& path,const std::string& sha,bool allow_abstract=false):file(path),digest(file.hash()) {
        uint16_t machine=1;
        if (!*reinterpret_cast<unsigned char*>(&machine)) throw std::runtime_error("requires little-endian");
        if (digest!=sha) throw std::invalid_argument("profile SHA256 mismatch");
        size_t head=0;
        std::istringstream stream(file.line(head));
        std::string tag;
        if (!(stream>>tag>>family.n>>family.distance>>family.max_out>>family.initial>>n>>count>>words)
            || head%8 || n<1 || n>profile::max_bank || count>(file.length-head)/8)
            throw std::invalid_argument("bad compact profile header");
        if (allow_abstract && (tag=="RAB1" || tag=="RAB2")) {
            std::string base,extra;
            if (!(stream>>base) || stream>>extra || base.size()!=64 || family.distance!=23 || family.max_out!=15 || n!=1)
                throw std::invalid_argument("bad projected profile geometry");
            aggregate.emplace(family.n,family.initial,tag=="RAB2");
            if (aggregate->rows!=count) throw std::invalid_argument("bad projected row count");
        } else {
            if (tag=="RCI1" || (tag=="RCI2" && n==7)) {
                size_t m=0;
                std::string extra;
                if (!(stream>>m) || !m || m>count || m>(file.length-head)/sizeof(Board) || stream>>extra)
                    throw std::invalid_argument("bad outside shape count");
                std::vector<Board> list(m);
                std::memcpy(list.data(),file.raw+head,m*sizeof(Board));
                head+=m*sizeof(Board);
                family.ideal=std::make_shared<const profile::Ideal>(family,std::move(list));
            } else if (tag!="RCP1" && !(tag=="RCP2" && n==7))
                throw std::invalid_argument("expected RCP1/2 or RCI1/2 profile");
            if (family.size()!=count || count>(file.length-head)/8)
                throw std::invalid_argument("profile directory size");
            rank.emplace(family);
        }
        file.check_length(head+8*count,sizeof(profile::Code),words);
        directory=reinterpret_cast<const uint64_t*>(file.raw+head);
        codes=reinterpret_cast<const profile::Code*>(file.raw+head+8*count);
    }
    void decode(size_t budget_bytes) {
        const size_t nwords=std::min(words,budget_bytes/sizeof(profile::Num));
        expanded.resize(nwords);
        if (!nwords) return;
        for (size_t i=0;i<count;++i) {
            const auto view=profile::View::read(directory[i],codes,words,n);
            size_t pos=view.data-codes;
            if (pos+view.cells()<=nwords) view.decode(expanded.data()+pos);
        }
    }
    std::optional<profile::View> get(Board x) const {
        if (!family.has(x)) return {};
        auto i=aggregate ? (*aggregate)(x) : (*rank)(x);
        if (i>=count) throw std::logic_error("invalid profile rank");
        auto view=profile::View::read(directory[i],codes,words,n);
        const size_t pos=view.data-codes;
        if (!expanded.empty() && pos+(n+1)*view.width()<=expanded.size())
            view.raw=expanded.data()+pos;
        return view;
    }
};
inline Int to_grid(profile::Score s) {
    const bool neg=s<0;
    const Board raw=neg ? Board(-s) : Board(s);
    static const Int step=denominator()>>96;
    Int z;
    mpz_import(z.get_mpz_t(),1,1,sizeof(raw),0,0,&raw);
    z*=step;
    return neg ? -z : z;
}
inline Interval to_grid(profile::Band v) {
    return {to_grid(v.lo),to_grid(v.hi)};
}
} // namespace race::internal
