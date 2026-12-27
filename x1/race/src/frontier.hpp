#pragma once
#include "tables.hpp"
#include "timing.hpp"
#include "deadline3.hpp"
#include "frontier_high.hpp"

namespace race::internal {

// Compare a safe upper loss with a lower loss for the same earliest
// opposing clock d. Odd ranks are exact cut points. Even ranks denote
// gaps. Upper zero represents an unavailable safe policy.
class FrontierArchive {
public:
    struct Range { uint32_t upper,lower; };
    third_clock::Archive third;
    later_clock::Archive later;
private:
    struct Entry { Board key; Range rank; };
    std::vector<Entry> rows;
    int limit=0;
    static Board integer(const File& file,size_t& at) {
        Board value=0;
        for (int i=0;i<11 && at<file.length;++i) {
            unsigned byte=file.raw[at++];
            value|=Board(byte&127)<<(7*i);
            if (byte<128) {
                if (i && !byte) throw std::invalid_argument("nonminimal RFP1 encoding");
                return value;
            }
        }
        throw std::invalid_argument("invalid RFP1 integer");
    }
public:
    FrontierArchive(const std::string& path,const std::string& sha) {
        File file(path);
        if (file.hash()!=sha) throw std::invalid_argument("frontier SHA256 mismatch");
        size_t offset=0,n=0;
        std::istringstream header(file.line(offset));
        std::string magic,extra;
        if (!(header>>magic>>limit>>n) || (magic!="RFP1" && magic!="RFP2" && magic!="RFP3" && magic!="RFP4") || header>>extra ||
             limit<1 || limit>15 || !n || n>2000000 || n>(file.length-offset)/3)
            throw std::invalid_argument("bad frontier header");
        rows.reserve(n);
        Board key=0;
        std::array<uint32_t,16> highest{};
        for (size_t j=0;j<n;++j) {
            auto delta=integer(file,offset),u=integer(file,offset),l=integer(file,offset);
            key+=delta;
            Board x=key>>4;
            int d=key&15;
            if (!delta || !x || key>>72 || !d || men(x)>limit || u>2*n || l>2*n ||
                (u && (!(u&1) || l>u)) || d>(15*((24-top(x)+5)/6)+3)/4)
                throw std::invalid_argument("bad frontier record");
            const int g=duration(x).guaranteed();
            if (g<d || ((g==d)!=bool(u))) throw std::invalid_argument("bad frontier clock");
            highest[d]=std::max(highest[d],uint32_t(u));
            rows.push_back({key,{uint32_t(u),uint32_t(l)}});
        }
        if (magic!="RFP1") {
            constexpr size_t piece=113371;
            if (limit!=15 || n!=78202 || file.length-offset<piece)
                throw std::invalid_argument("incorrect extended frontier domain");
            third.load(file.raw+offset,piece);
            offset+=piece;
            if (magic=="RFP3" || magic=="RFP4") {
                constexpr size_t base=1970808;
                const size_t end=magic=="RFP4"?base:file.length;
                if (offset>=end || end>file.length)
                    throw std::invalid_argument("truncated frontier archive");
                later.load(file.raw+offset,end-offset);
                if (magic=="RFP4") later.extend(file.raw+end,file.length-end);
                offset=file.length;
            }
        }
        if (offset!=file.length) throw std::invalid_argument("extra frontier bytes");
        for (const auto& r:rows)
            if (!highest[r.key&15] || r.rank.lower>highest[r.key&15]+1)
                throw std::invalid_argument("bad frontier rank");
    }
    int men_limit() const {return limit;}
    std::optional<Range> get(Board x,int d) const {
        Board key=(x<<4)+d;
        auto it=std::lower_bound(rows.begin(),rows.end(),key,
            [](const Entry& a,Board b) {return a.key<b;});
        return it!=rows.end() && it->key==key?std::optional<Range>{it->rank}:std::nullopt;
    }
};
} // namespace race::internal
