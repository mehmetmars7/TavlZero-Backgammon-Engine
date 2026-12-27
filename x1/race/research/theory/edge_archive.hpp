// RED1. Exact sparse near-deadline survival data for every physically
// relevant Y. The source file is read once and released. See Maths-and-Game-Theory-of-Backgammon/Races/Tails.md.
#pragma once
#include "edge.hpp"
#include "../../src/tables.hpp"

namespace race::internal {
class EdgeArchive {
    using Key=race_theory::Layout;
    using Survival=race_theory::Edge::Survival;
    struct Entry { Key key; Survival counts; };
    std::vector<Entry> data;
    static Key read(const File &f,std::size_t &at) {
        Key value=0;
        // Fields have fewer than 84 bits (key delta <= 68, numerator <= 78).
        for (int k=0;k<12 && at<f.length;++k) {
            unsigned c=f.raw[at++];
            value|=Key(c&127)<<(7*k);
            if (c<128) {
                if (k && !c) throw std::invalid_argument("nonminimal RED1 integer");
                return value;
            }
        }
        throw std::invalid_argument("invalid RED1 integer");
    }
public:
    std::string digest;
    EdgeArchive(const std::string &path,const std::string &trusted) {
        File file(path);
        digest=file.hash();
        if (digest!=trusted) throw std::invalid_argument("edge SHA256 mismatch");
        std::size_t at=0;
        auto line=file.line(at);
        if (line!="RED1 97566") throw std::invalid_argument("edge archive header");
        data.reserve(97566);
        Key last=0;
        while (data.size()<97566) {
            Key step=read(file,at),least=read(file,at),extra=read(file,at);
            Key key=last+step;
            if (!step || key>=(Key(1)<<68))
                throw std::invalid_argument("invalid edge layout key");
            auto t=race_theory::timing(key);
            int high=race_theory::highest(key);
            int d=t.guaranteed()-1;
            if (t.men>15 || d<0 || d>(15*((24-high+5)/6)+3)/4)
                throw std::invalid_argument("invalid edge support");
            Key den=1;
            for (int i=0;i<d;++i) den*=36;
            if (least<(Key(1)<<d) || least+extra>den)
                throw std::invalid_argument("invalid edge numerators");
            data.push_back({key,{least,least+extra}});
            last=key;
        }
        if (at!=file.length) throw std::invalid_argument("trailing edge bytes");
    }
    std::size_t size() const { return data.size(); }
    std::optional<Survival> lookup(Key y) const {
        auto pos=std::lower_bound(data.begin(),data.end(),y,
            [](const Entry &r,Key x){ return r.key<x; });
        if (pos!=data.end() && pos->key==y) return pos->counts;
        return {};
    }
};
} // namespace race::internal
