// Original bounded shifted-substring edit mechanism, FLTZED01 research only.
// No new persisted envelope, product, I/O, native, GPU or corpus claim.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzfs::clean_shift_edit_research {
using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;
using View = std::span<const Byte>;
using U32 = std::uint32_t;
inline constexpr std::size_t chunk_bytes=65536U;
inline constexpr std::size_t max_symbols=2U*chunk_bytes+1U;
inline constexpr std::size_t max_script=chunk_bytes+3U;
inline constexpr std::size_t min_copy=8U;
inline constexpr std::size_t max_suffix_storage=30U*max_symbols+8U+771U;
inline constexpr std::size_t max_match_storage=8U*chunk_bytes;
inline constexpr std::size_t max_dp_storage=4U*(chunk_bytes+1U)+5U*chunk_bytes+8U*262144U;
inline constexpr std::size_t named_bytes=max_suffix_storage+max_match_storage;
static_assert(max_suffix_storage==3932969U && max_match_storage==524288U &&
              max_dp_storage==2686980U && named_bytes==4457257U &&
              max_dp_storage+max_match_storage+max_script<named_bytes);
static_assert(sizeof(Byte)==1U && sizeof(U32)==4U && sizeof(std::uint16_t)==2U);
inline constexpr U32 missing=(std::numeric_limits<U32>::max)();
enum class Fault { budget, extent, work, cancelled, token_header, token_kind, target_remain,
                   literal_truncated, copy_minimum, token_truncated, copy_base, decode_end, canonical };
class Refusal final:public std::runtime_error {
public:
    explicit Refusal(Fault fault):std::runtime_error("shift edit mechanism refusal"),why_(fault){}
    [[nodiscard]] Fault why()const noexcept{return why_;}
private:
    Fault why_;
};
inline void require(bool good,Fault f){if(!good)throw Refusal(f);}
inline void stopped(const std::atomic_bool* stop){require(stop==nullptr||!stop->load(std::memory_order_relaxed),Fault::cancelled);}
struct Work {
    std::uint64_t dense_symbols{},sort_clear{},sort_hist{},sort_prefix{},sort_scatter{},rank_pass{};
    std::uint64_t lcp_equal{},lcp_failed{},nearest{},tree_nodes{},tree_updates{},literal_steps{};
    U32 rounds{};
    bool operator==(const Work&)const=default;
};
struct Match {
    U32 length{},offset{missing};
    bool operator==(const Match&)const=default;
};
struct Analysis {
    U32 cost{};
    Bytes wire;
    Work work;
    bool materialized{};
};
struct Offer {
    U32 cost{};
    Bytes wire;
    Work work;
    bool offered{};
};

namespace detail {
template<class T>std::vector<T> array(std::size_t n,std::size_t cap){
    require(n<=cap,Fault::budget);
    std::vector<T> result(n);
    require(result.capacity()<=n,Fault::budget);
    return result;
}
inline void extents(View a,View b,std::size_t budget,const std::atomic_bool* stop){
    require(budget>=named_bytes,Fault::budget);
    require(!a.empty()&&!b.empty()&&a.size()<=chunk_bytes&&b.size()<=chunk_bytes,Fault::extent);
    stopped(stop);
}
inline std::vector<Match> matches(View a,View b,Work& w,const std::atomic_bool* stop){
    const auto n=a.size()+1U+b.size();
    require(n>=3U&&n<=max_symbols,Fault::extent);
    auto sym=array<std::uint16_t>(n,max_symbols);
    auto sa=array<U32>(n,max_symbols),temp=array<U32>(n,max_symbols),
        rank=array<U32>(n,max_symbols),next=array<U32>(n,max_symbols),
        inverse=array<U32>(n,max_symbols),lcp=array<U32>(n,max_symbols);
    auto counts=array<U32>(n+2U,max_symbols+2U);
    for(std::size_t i=0U;i<a.size();++i)sym[i]=static_cast<std::uint16_t>(a[i]+1U);
    sym[a.size()]=0U;
    for(std::size_t i=0U;i<b.size();++i)sym[a.size()+1U+i]=static_cast<std::uint16_t>(b[i]+1U);
    std::array<Byte,257U> used{};
    std::array<std::uint16_t,257U> dense{};
    for(auto x:sym){require(x<=256U,Fault::work);used[x]=1U;}
    U32 classes=0U;
    for(std::size_t i=0U;i<used.size();++i)if(used[i])dense[i]=static_cast<std::uint16_t>(classes++);
    require(classes>0U&&classes<=n,Fault::work);
    for(std::size_t i=0U;i<n;++i){rank[i]=dense[sym[i]];sa[i]=static_cast<U32>(i);}
    w.dense_symbols=2U*n+used.size();
    auto key=[&](U32 s,std::size_t delta){
        const auto i=static_cast<std::size_t>(s);
        require(i<n,Fault::work);
        const U32 k=delta<n-i?rank[i+delta]+1U:0U;
        require(k<=classes&&k<counts.size(),Fault::work);
        return static_cast<std::size_t>(k);
    };
    auto stable=[&](const std::vector<U32>& in,std::vector<U32>& out,std::size_t delta){
        stopped(stop);std::fill(counts.begin(),counts.end(),0U);w.sort_clear+=counts.size();
        for(U32 x:in){++counts[key(x,delta)];++w.sort_hist;}
        U32 prefix=0U;
        for(auto& c:counts){const auto z=c;c=prefix;require(z<=n-prefix,Fault::work);prefix+=z;++w.sort_prefix;}
        require(prefix==n,Fault::work);
        for(U32 x:in){auto& slot=counts[key(x,delta)];require(slot<n,Fault::work);out[slot++]=x;++w.sort_scatter;}
    };
    // A dense rank may already distinguish all suffixes; still order once.
    std::size_t k=1U;
    do{
        require(w.rounds<18U&&k<n,Fault::work);++w.rounds;
        stable(sa,temp,k);stable(temp,sa,0U);
        U32 nc=1U;next[sa.front()]=0U;++w.rank_pass;
        for(std::size_t i=1;i<n;++i){
            const auto prior=sa[i-1U],now=sa[i];
            if(key(prior,0U)!=key(now,0U)||key(prior,k)!=key(now,k))++nc;
            next[now]=nc-1U;++w.rank_pass;
        }
        require(nc>=classes&&nc<=n,Fault::work);rank.swap(next);classes=nc;
        if(classes==n)break;
        require(k<=max_symbols/2U,Fault::work);k*=2U;
    }while(k<n);
    require(classes==n,Fault::work);
    for(std::size_t i=0U;i<n;++i){
        require(sa[i]<n&&rank[sa[i]]==i,Fault::work);inverse[sa[i]]=static_cast<U32>(i);
    }
    std::size_t carry=0U;
    for(std::size_t i=0U;i<n;++i){
        if(i%1024U==0U)stopped(stop);
        const auto p=static_cast<std::size_t>(inverse[i]);
        if(p==0U){carry=0U;continue;}
        const auto j=static_cast<std::size_t>(sa[p-1U]);
        require(carry<=n-i&&carry<=n-j,Fault::work);
        while(carry<n-i&&carry<n-j){
            if(sym[i+carry]!=sym[j+carry]){++w.lcp_failed;break;}
            ++carry;++w.lcp_equal;
        }
        lcp[p]=static_cast<U32>(carry);if(carry)--carry;
    }
    require(w.lcp_equal<=2U*n&&w.lcp_failed<=n,Fault::work);
    auto out=array<Match>(b.size(),chunk_bytes);
    auto record=[&](U32 start,U32 length,U32 base){
        if(start<=a.size()||length==0U)return;
        const auto off=static_cast<std::size_t>(start)-a.size()-1U;
        require(off<b.size()&&base<a.size()&&length<=a.size()-base&&length<=b.size()-off,Fault::work);
        auto& m=out[off];
        if(length>m.length||(length==m.length&&base<m.offset))m={length,base};
    };
    U32 left=missing,m=missing;
    for(std::size_t p=0U;p<n;++p){
        if(p%1024U==0U)stopped(stop);
        ++w.nearest;const auto start=sa[p];
        if(left!=missing)m=(std::min)(m,lcp[p]);
        if(start<a.size()){left=start;m=missing;}
        else if(left!=missing)record(start,m,left);
    }
    U32 right=missing;m=missing;
    for(std::size_t p=n;p>0U;){
        --p;if(p%1024U==0U)stopped(stop);
        ++w.nearest;const auto start=sa[p];
        if(right!=missing){require(p+1U<n,Fault::work);m=(std::min)(m,lcp[p+1U]);}
        if(start<a.size()){right=start;m=missing;}
        else if(right!=missing)record(start,m,right);
    }
    require(w.nearest==2U*n&&w.rank_pass==static_cast<std::uint64_t>(w.rounds)*n&&
            w.sort_hist==2U*w.rank_pass&&w.sort_scatter==2U*w.rank_pass&&
            w.sort_clear==2U*static_cast<std::uint64_t>(w.rounds)*(n+2U)&&
            w.sort_prefix==w.sort_clear,Fault::work);
    stopped(stop);return out;
}
static_assert(sizeof(Match)==8U);
struct Node {U32 cost{missing},end{};};
static_assert(sizeof(Node)==8U);
inline Node better(Node a,Node b)noexcept{
    if(a.cost!=b.cost)return a.cost<b.cost?a:b;
    return a.end>b.end?a:b;
}
inline void push16(Bytes& wire,std::size_t v){
    require(v<=65535U&&wire.size()<=max_script-2U,Fault::work);
    wire.push_back(static_cast<Byte>(v&255U));wire.push_back(static_cast<Byte>(v>>8U));
}
inline Analysis plan(View a,View b,const std::vector<Match>& match,Work work,
                     bool materialize,const std::atomic_bool* stop){
    const auto n=b.size();
    require(match.size()==n,Fault::work);
    auto dp=array<U32>(n+1U,chunk_bytes+1U),end=array<U32>(n,chunk_bytes);
    auto kind=array<Byte>(n,chunk_bytes);
    std::size_t power=1U;
    while(power<n+1U){require(power<=65536U,Fault::work);power*=2U;}
    auto tree=array<Node>(2U*power,262144U);
    auto update=[&](std::size_t i,U32 score){
        require(i<=n,Fault::work);
        auto p=power+i;tree[p]={score,static_cast<U32>(i)};++work.tree_updates;
        while(p>1U){p/=2U;tree[p]=better(tree[2U*p],tree[2U*p+1U]);++work.tree_updates;}
    };
    auto query=[&](std::size_t lo,std::size_t hi){
        require(lo<=hi&&hi<=n,Fault::work);
        auto l=lo+power,r=hi+1U+power;Node best{};
        while(l<r){
            if(l&1U){best=better(best,tree[l++]);++work.tree_nodes;}
            if(r&1U){best=better(best,tree[--r]);++work.tree_nodes;}
            l/=2U;r/=2U;
        }
        require(best.cost!=missing&&best.end>=lo&&best.end<=hi,Fault::work);return best;
    };
    update(n,0U);Node lit{static_cast<U32>(n),static_cast<U32>(n)};
    for(std::size_t i=n;i>0U;){
        --i;if(i%1024U==0U)stopped(stop);
        require(lit.end>i&&lit.end<=n&&lit.cost>=i&&lit.cost<=2U*n+3U,Fault::work);
        U32 cost=lit.cost-static_cast<U32>(i)+3U;U32 endpoint=lit.end;Byte choice=0U;
        const auto m=match[i];
        if(m.length>=min_copy){
            require(m.offset<a.size()&&m.length<=a.size()-m.offset&&m.length<=n-i,Fault::work);
            const auto cp=query(i+min_copy,i+m.length);
            require(cp.cost<=n+3U,Fault::work);
            if(cp.cost+5U<cost){cost=cp.cost+5U;endpoint=cp.end;choice=1U;}
        }
        require(cost<=n-i+3U&&endpoint>i&&endpoint<=n,Fault::work);
        dp[i]=cost;end[i]=endpoint;kind[i]=choice;
        update(i,cost);
        lit=better(lit,{static_cast<U32>(i)+cost,static_cast<U32>(i)});++work.literal_steps;
    }
    require(work.literal_steps==n&&work.tree_nodes<=36U*n&&work.tree_updates<=18U*(n+1U),Fault::work);
    Analysis answer{dp.front(),{},work,materialize};
    require(answer.cost>0U&&answer.cost<=n+3U,Fault::work);
    if(materialize){
        answer.wire.reserve(answer.cost);require(answer.wire.capacity()<=answer.cost,Fault::budget);
        for(std::size_t i=0U;i<n;){
            stopped(stop);const auto j=static_cast<std::size_t>(end[i]),length=j-i;
            require(j>i&&j<=n&&length<=chunk_bytes&&kind[i]<=1U,Fault::work);
            require(answer.wire.size()<=answer.cost&&3U<=answer.cost-answer.wire.size(),Fault::work);
            answer.wire.push_back(kind[i]);push16(answer.wire,length-1U);
            if(kind[i]==0U){
                require(length<=answer.cost-answer.wire.size(),Fault::work);
                const auto literal=b.subspan(i,length);
                answer.wire.insert(answer.wire.end(),literal.begin(),literal.end());
            }else{
                require(length>=min_copy&&length<=match[i].length&&2U<=answer.cost-answer.wire.size(),Fault::work);
                push16(answer.wire,match[i].offset);
            }
            i=j;
        }
        require(answer.wire.size()==answer.cost,Fault::work);
    }
    stopped(stop);return answer;
}
inline std::size_t get16(View w,std::size_t p){
    require(p<=w.size()&&w.size()-p>=2U,Fault::token_truncated);
    return static_cast<std::size_t>(w[p])+(static_cast<std::size_t>(w[p+1U])<<8U);
}
} // namespace detail

inline Analysis analyze(View a,View b,std::size_t budget,bool materialize,
                        const std::atomic_bool* stop=nullptr){
    detail::extents(a,b,budget,stop);
    Work work{};
    // Only the two-coordinate match vector survives; all suffix arrays
    // are destroyed inside matches before the DP arrays are acquired.
    const auto match=detail::matches(a,b,work,stop);
    return detail::plan(a,b,match,work,materialize,stop);
}
inline Offer probe(View a,View b,std::size_t ordinary_price,std::size_t budget,
                   const std::atomic_bool* stop=nullptr){
    detail::extents(a,b,budget,stop);
    require(ordinary_price>0U&&ordinary_price<=b.size(),Fault::extent);
    const auto price=analyze(a,b,budget,false,stop);
    return {price.cost,{},price.work,price.cost<ordinary_price};
}
inline Offer materialize_selected(View a,View b,U32 expected_price,std::size_t ordinary_price,
                                  std::size_t budget,const std::atomic_bool* stop=nullptr){
    detail::extents(a,b,budget,stop);
    require(expected_price>0U&&expected_price<ordinary_price&&ordinary_price<=b.size(),Fault::extent);
    auto selected=analyze(a,b,budget,true,stop);
    require(selected.cost==expected_price&&selected.wire.size()==expected_price,Fault::canonical);
    return {selected.cost,std::move(selected.wire),selected.work,true};
}
inline Bytes decode(View base,View wire,std::size_t target_bytes,std::size_t budget,
                    const std::atomic_bool* stop=nullptr){
    require(budget>=named_bytes,Fault::budget);
    require(!base.empty()&&base.size()<=chunk_bytes&&target_bytes>0U&&target_bytes<=chunk_bytes&&
            wire.size()>=3U&&wire.size()<=max_script,Fault::extent);stopped(stop);
    auto target=detail::array<Byte>(target_bytes,chunk_bytes);
    std::size_t at=0U,out=0U;
    while(at<wire.size()){
        stopped(stop);
        require(wire.size()-at>=3U,Fault::token_header);
        const auto tag=wire[at];const auto n=1U+detail::get16(wire,at+1U);at+=3U;
        require(tag<=1U,Fault::token_kind);
        require(n<=target_bytes-out,Fault::target_remain);
        if(tag==0U){
            require(n<=wire.size()-at,Fault::literal_truncated);
            const auto part=wire.subspan(at,n);
            std::copy(part.begin(),part.end(),target.begin()+static_cast<std::ptrdiff_t>(out));at+=n;
        }else{
            require(n>=min_copy,Fault::copy_minimum);
            require(wire.size()-at>=2U,Fault::token_truncated);
            const auto off=detail::get16(wire,at);at+=2U;
            require(off<base.size()&&n<=base.size()-off,Fault::copy_base);
            const auto part=base.subspan(off,n);
            std::copy(part.begin(),part.end(),target.begin()+static_cast<std::ptrdiff_t>(out));
        }
        out+=n;
    }
    require(at==wire.size()&&out==target_bytes,Fault::decode_end);stopped(stop);return target;
}
inline Bytes decode_canonical(View base,View wire,std::size_t target_bytes,std::size_t budget,
                              const std::atomic_bool* stop=nullptr){
    auto target=decode(base,wire,target_bytes,budget,stop);
    // Target and script are caller/return data; budget is named mechanism
    // internal work only, not a whole process allocation/RSS limit.
    const auto canonical=analyze(base,View(target),budget,true,stop);
    require(canonical.cost==wire.size()&&std::ranges::equal(canonical.wire,wire),Fault::canonical);
    stopped(stop);return target;
}
} // namespace flitzfs::clean_shift_edit_research
