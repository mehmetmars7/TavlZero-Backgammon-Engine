// Exact and partial argmax sets from a finite sweep projection. The
// digest must come from a trusted reproduction or independent verifier.
#pragma once
#include "splits.hpp"
#include "../../src/profiles.hpp"

namespace race::internal {
class SplitArchive {
    using Word=std::uint64_t;
    using Mask=std::uint32_t;
    struct Run {
        Mask end,possible,proved;
    };
    struct Row {
        std::vector<Board> leaves;
        std::vector<Run> runs;
    };
    Family family;
    std::optional<profile::Ranking> rank;
    std::vector<Mask> group;
    std::array<Row,16*21> menu;
    static void require(bool ok,const char *what) {
        if (!ok) throw std::invalid_argument(what);
    }
    static Word read(const File &file,std::size_t &pos) {
        Word val=0;
        for (int k=0;k<9 && pos<file.length;++k) {
            unsigned c=file.raw[pos++];
            val|=Word(c&127)<<(7*k);
            if (c<128) {
                require(!k || c,"noncanonical RSC1 integer");
                return val;
            }
        }
        throw std::invalid_argument("invalid RSC1 integer");
    }
public:
    struct Decision {
        std::vector<Board> winners;
        bool strict,exact_set;
    };
    std::string digest,source;
    SplitArchive(const std::string &path,const std::string &trusted) {
        File file(path);
        digest=file.hash();
        require(digest==trusted,"split SHA256 mismatch");
        std::size_t pos=0;
        std::istringstream line(file.line(pos));
        std::string tag,extra;
        int n,live,classes,menus,bits;
        require((line>>tag>>n>>live>>classes>>menus>>bits>>source) && !(line>>extra)
                && tag=="RSC1" && n>=3 && n<=15 && classes>=1 && classes<=live
                && menus>=1 && menus<=336 && bits>=1 && bits<=18 &&
                classes<=(1<<bits) && (bits==1 || classes>(1<<(bits-1))),
                "invalid split header");
        require(source.size()==64 && source.find_first_not_of("0123456789abcdef")==std::string::npos,
                "invalid projection digest");
        family={n,8,n,true};
        require(Word(live)+1==family.size(),"split domain size");
        rank.emplace(family);
        group.resize(live);
        std::vector<bool> seen(classes);
        Word bits_left=0;
        int filled=0;
        for (auto &c:group) {
            while (filled<bits) {
                require(pos<file.length,"truncated class map");
                bits_left|=Word(file.raw[pos++])<<filled;
                filled+=8;
            }
            c=bits_left&((1u<<bits)-1);
            bits_left>>=bits;
            filled-=bits;
            require(c<Word(classes),"split class out of range");
            seen[c]=true;
        }
        require(!bits_left && std::find(seen.begin(),seen.end(),false)==seen.end(),
                "split class map padding or coverage");
        int used=0;
        race_theory::Moves gen;
        for (int i=0;i<=n;++i) for (auto dice:race::rolls) {
            auto &slot=menu[21*i+dice.index()];
            Board x=(n-i)*race::unit(7)+i*race::unit(8);
            slot.leaves=gen(x,{dice.a,dice.b,dice.weight()});
            int width=slot.leaves.size();
            require(width>0 && width<=20,"split move width");
            if (width==1) continue;
            ++used;
            Word alphabet=read(file,pos),runs=read(file,pos);
            require(alphabet>0 && runs>=alphabet && runs<=Word(classes),"split run counts");
            std::vector<Run> labels;
            labels.reserve(alphabet);
            Word last=0;
            for (Word j=0;j<alphabet;++j) {
                Word v=read(file,pos);
                require(v>last && v<(Word(1)<<(2*width)),"split symbol order");
                last=v;
                Mask possible=Mask(v>>width),proved=Mask(v)&((1u<<width)-1);
                require(possible && !(proved&~possible) &&
                        ((possible&(possible-1)) || proved==possible),"invalid split mask");
                labels.push_back({0,possible,proved});
            }
            slot.runs.reserve(runs);
            Word at=0,prior=alphabet;
            for (Word j=0;j<runs;++j) {
                Word code=read(file,pos),symbol=code%alphabet;
                at+=code/alphabet+1;
                require(at<=Word(classes) && prior!=symbol,"bad split run");
                prior=symbol;
                Run out=labels[symbol];
                out.end=Mask(at);
                slot.runs.push_back(out);
            }
            require(at==Word(classes),"incomplete split runs");
        }
        require(pos==file.length && used==menus,"split body length");
    }
    int men() const { return family.n; }
    std::optional<Decision> pick(Board x,Board y,Roll dice) const {
        if (!y || x>=race::unit(9) || (x&(race::unit(7)-1)) ||
            race::men(x)!=family.n || !family.has(y)) return {};
        dice.validate();
        const auto &m=menu[21*race::count(x,8)+dice.index()];
        if (m.leaves.size()==1) return Decision{{m.leaves.front()},true,true};
        auto c=group.at((*rank)(y)-1);
        auto it=std::upper_bound(m.runs.begin(),m.runs.end(),c,
            [](Mask q,const Run &v){ return q<v.end; });
        if (it==m.runs.end()) throw std::logic_error("missing split response");
        Mask selected=it->proved;
        if (!selected) return {};
        bool exact=selected==it->possible;
        Decision d{{},exact && !(selected&(selected-1)),exact};
        do {
            d.winners.push_back(m.leaves[__builtin_ctz(selected)]);
            selected&=selected-1;
        } while (selected);
        return d;
    }
};
} // namespace race::internal
