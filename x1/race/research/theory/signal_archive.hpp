// RSG1 bonuses apply to policy one. RSG2 bonuses apply to every policy
// in the bound RCP1 or RCP2 archive. Do not transfer either correction
// to a different policy, even when it has a better uncorrected guarantee.
#pragma once
#include "../../src/profiles.hpp"
#include <openssl/evp.h>

namespace race::internal {
namespace signal_data {
using Num=profile::Num;
using Score=profile::Score;
using Small=std::uint16_t;
constexpr int mixtures=7;
constexpr std::array<int,mixtures> q={8,4,2,1,1,1,1};
constexpr std::array<int,mixtures> p={1,1,1,1,2,4,8};
constexpr int precision=10;
constexpr std::uint64_t mask=(std::uint64_t(1)<<48)-1;

// Unlike CDF storage these numbers are nonnegative, possibly above 1.
// Downward rounding works uniformly for overlaps and regret increments.
inline Small pack(Num x) {
    if (x<(Num(1)<<(precision+1))) return Small(x);
    int shift=63-__builtin_clzll(x)-precision;
    return Small((x>>shift)+(Num(shift)<<precision));
}
inline Num unpack(Small v) {
    int e=v>>precision;
    // Only authenticated signal words are used. Reject oversized exponents
    // even on a malformed input, before any shift or product can overflow.
    if (e>42) throw std::logic_error("invalid signal exponent");
    if (e<2) return v;
    return Num(v-((e-1)<<precision))<<(e-1);
}
struct Cell {
    Small l[3][mixtures]{}, r[2][mixtures]{};
};
static_assert(sizeof(Cell)==70);
struct View {
    const Cell *cells;
    int e,h;
    const Cell& at(int t) const { return cells[t-e]; }
};
inline View row(std::uint64_t entry,const Cell *cells) {
    return {cells+(entry&mask),int((entry>>48)&255),int(entry>>56)};
}

// Cover the shape of every row and its F and policy-one words, in
// profile-rank order. Switching and extra rows are intentionally omitted.
inline std::string binding(const ProfileData &base) {
    auto ok=[](bool done) {
        if (!done) throw std::runtime_error("signal binding failed");
    };
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    ok(ctx && EVP_DigestInit_ex(ctx.get(),EVP_sha256(),nullptr)==1);
    for (std::size_t i=0;i<base.count;++i) {
        auto view=profile::View::read(base.directory[i],base.codes,base.words,base.n);
        std::uint8_t range[]={std::uint8_t(view.e),std::uint8_t(view.h)};
        ok(EVP_DigestUpdate(ctx.get(),range,2)==1);
        ok(EVP_DigestUpdate(ctx.get(),view.data,2*view.width()*sizeof(profile::Code))==1);
    }
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned n=0;
    ok(EVP_DigestFinal_ex(ctx.get(),digest,&n)==1 && n==32);
    std::ostringstream out;
    for (unsigned i=0;i<n;++i) out << std::hex << std::setfill('0') << std::setw(2)
                                   << unsigned(digest[i]);
    return out.str();
}
inline Score bonus(View x,View y,bool first,int depth=2) {
    if (depth==0 || !x.h || !y.h) return 0;
    if (depth<0 || depth>2) throw std::invalid_argument("unsupported signal depth");
    int begin=std::max(y.e,x.e-int(first)),end=std::min(y.h,x.h-int(first));
    Score last=0,before=0;
    for (int t=begin;t<end;++t) {
        const auto &a=x.at(t+first), &b=y.at(t);
        Score edge=0;
        for (int k=0;k<mixtures;++k) {
            Score gain=0;
            if (b.r[0][k] && a.l[first][k])
                gain=Score(unpack(b.r[0][k]))*unpack(a.l[first][k]);
            if (depth==2 && b.r[1][k] && a.l[first+1][k])
                gain+=Score(unpack(b.r[1][k]))*unpack(a.l[first+1][k]);
            edge=std::max(edge,gain);
        }
        Score next=std::max(last,before+edge);
        before=last;
        last=next;
    }
    return last;
}
}  // namespace signal_data

class SignalArchive {
    File file;
    const std::uint64_t *directory;
    const signal_data::Cell *cells;
    std::uint64_t count;
    bool shared=false;
public:
    std::string digest;
    SignalArchive(const std::string &path,const std::string &trusted,const ProfileData &source)
        : file(path),digest(file.hash()) {
        if (digest!=trusted) throw std::invalid_argument("signal SHA256 mismatch");
        std::size_t head=0;
        std::istringstream line(file.line(head));
        std::string tag,key;
        Family f;
        std::size_t words;
        const auto &g=source.family;
        if (!(line>>tag>>f.n>>f.distance>>f.max_out>>f.initial>>count>>words>>key) ||
            (tag!="RSG1" && tag!="RSG2") || head%8 || f.n!=g.n || f.distance!=g.distance ||
            f.max_out!=g.max_out || f.initial!=g.initial ||
            count!=source.count || count>(file.length-head)/8 ||
            key!=(tag=="RSG1"?signal_data::binding(source):source.digest))
            throw std::invalid_argument("signal and profile archives do not match");
        shared=tag=="RSG2";
        file.check_length(head+8*count,sizeof(signal_data::Cell),words);
        directory=reinterpret_cast<const std::uint64_t*>(file.raw+head);
        cells=reinterpret_cast<const signal_data::Cell*>(file.raw+head+8*count);
        for (std::size_t i=0;i<count;++i) {
            auto m=directory[i],v=source.directory[i];
            int width=int(m>>56)-int((m>>48)&255);
            if ((m>>48)!=(v>>48) || (m&signal_data::mask)>words ||
                std::size_t(width)>words-(m&signal_data::mask))
                throw std::invalid_argument("signal rank directory mismatch");
        }
    }
    bool common() const { return shared; }
    signal_data::View view(std::uint64_t rank) const {
        if (rank>=count) throw std::out_of_range("signal rank");
        return signal_data::row(directory[rank],cells);
    }
    profile::Score bonus(std::uint64_t x,std::uint64_t y,bool first,int depth=2) const {
        return signal_data::bonus(view(x),view(y),first,depth);
    }
};
}  // namespace race::internal
