#pragma once
#include "profiles.hpp"
#include "timing.hpp"
#include "race/decision.hpp"
#include "race/exceptions.hpp"

namespace race::internal {
// Restore complete optimal sets for original menus only. A comparison of
// two arbitrarily selected losing labels has no mathematical meaning.
class MenuPolicy {
    using Word=decision::Word;
    using Byte=decision::Byte;
    File file;
    Family family;
    const ProfileData* profiles=nullptr;
    std::optional<Index> ids;
    int step=0;
    unsigned n=0;
    const Word *directory=nullptr,*body=nullptr;
    std::vector<const uint32_t*> order;
    static constexpr Word mask=(Word(1)<<56)-1;
    static void require(bool ok) {
        if (!ok) throw std::invalid_argument("invalid or incompatible decision archive");
    }
    int index(Board b) const {return ids->id.at(b)-1;}

    template<class Leave>
    std::vector<int> levels(Board y,int count,Leave z) const {
        int row=index(y);
        auto beta=order.at((pips(y)-1)/step);
        Word spec=directory[row],best=UINT64_MAX;
        std::vector<int> out;
        for (int i=0;i<count;++i) {
            const auto board=z(i);
            auto result=certain(y,board);
            Word v;
            if (result) v=*result ? UINT64_MAX:0;
            else {
                unsigned c=index(board);
                v=decision::key(decision::decode(body+(spec&mask),c,int(spec>>56)),beta[c]);
            }
            if (v<best) {best=v;out.clear();}
            if (v==best) out.push_back(i);
        }
        return out;
    }

    template<class Leave>
    std::vector<int> exceptions(Board y,int count,Leave z) const {
        int row=index(y);
        auto payload=reinterpret_cast<const Byte*>(body)+directory[row];
        size_t bytes=directory[row+1]-directory[row];
        profile::Score high=profile::one;
        std::vector<decision::Priority> values(count);
        const auto opp=profiles->get(y).value();
        for (int i=0;i<count;++i) {
            auto board=z(i);
            auto& a=values[i];
            if (auto win=certain(y,board))
                a.v=*win ? profile::Band{profile::one,profile::one}:profile::Band{0,0};
            else {
                auto player=profiles->get(board).value();
                a.v=profile::evaluate(opp,player,true);
            }
            high=std::min(high,a.v.hi);
        }
        std::vector<int> out;
        for (int i=0;i<count;++i) {
            auto& a=values[i];
            if (!high) {
                if (!a.v.hi) out.push_back(i);
                continue;
            }
            if (a.v.lo>high) continue;
            a.level=decision::exception(payload,bytes,index(z(i)));
            if (!out.empty() && a.beats(values[out.front()])) out.clear();
            if (out.empty() || a.tied(values[out.front()])) out.push_back(i);
        }
        return out;
    }
public:
    std::string digest,source;
    MenuPolicy(const std::string& path,const std::string& sha,const ProfileData* data)
        :file(path),digest(file.hash()) {
        if (digest!=sha) throw std::invalid_argument("decision archive digest mismatch");
        size_t start=0;
        std::istringstream line(file.line(start));
        std::string tag,extra;
        require((line>>tag>>family.n>>family.distance>>family.max_out>>family.initial>>n)
                && (tag=="RLT1" || tag=="RHL1") && start%8==0 && family.distance<=12 &&
                n>0 && n<=1500000 && family.size()==n+1ULL);
        ids.emplace(family);
        directory=reinterpret_cast<const Word*>(file.raw+start);
        if (tag=="RLT1") {
            std::string binding;
            require((line>>source>>binding) && data && data->n==7 && !data->aggregate &&
                    data->digest==binding && start+8*(n+1)<=file.length);
            for (auto a:ids->v) require(data->family.has(a.key));
            profiles=data;
            body=directory+n+1;
            size_t end=file.length-start-8*(n+1);
            require(!directory[0] && directory[n]==end);
            for (unsigned i=1;i<=n;++i) {
                require(directory[i-1]<=directory[i] && directory[i]<=end);
                const auto size=directory[i]-directory[i-1];
                require(!size || size>=4*decision::words_in_map(n));
            }
        } else {
            int groups;
            require((line>>step>>groups>>source) && step>0 && step<=345 &&
                groups==(ids->maxp+step-1)/step && start+8*n<=file.length);
            body=directory+n;
            const size_t total=file.length-start-8*n;
            size_t pos=0;
            for (unsigned i=0;i<n;++i) {
                unsigned group=(ids->v[i+1].pip-1)/step;
                if (group==order.size()) {
                    require(8*(pos+(n+1)/2)<=total);
                    order.push_back(reinterpret_cast<const uint32_t*>(body+pos));
                    pos+=(n+1)/2;
                }
                Word v=directory[i];
                int bits=int(v>>56);
                require(group<order.size() && (v&mask)==pos && bits<=decision::width(n));
                pos+=decision::words(n,bits);
                require(pos*8<=total);
            }
            require(order.size()==size_t(groups) && pos*8==total);
        }
        require(!(line>>extra) && source.size()==64 &&
                source.find_first_not_of("0123456789abcdef")==std::string::npos);
    }
    bool uses_profiles() const {return profiles!=nullptr;}
    template<class Leave>
    std::vector<int> winners(Board x,Board y,int count,Leave z) const {
        if (!family.has(x) || !family.has(y)) return {};
        auto v=profiles?exceptions(y,count,z):levels(y,count,z);
        if (v.empty()) throw std::logic_error("empty certified menu");
        return v;
    }
};
} // namespace race::internal
