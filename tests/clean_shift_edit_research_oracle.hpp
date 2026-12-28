// Deliberately small independent direct suffix-order / exhaustive path oracle.
// No primary suffix ranks, LCP carry, tree, encoder, or decoder reused.
#pragma once
#include "clean_shift_edit_research.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace flitzfs::clean_shift_edit_research::oracle {
struct Result { std::vector<Match> matches; Bytes wire; };
inline void check(bool valid){if(!valid)throw std::runtime_error("small shifted edit oracle");}
inline Result exhaustive(View a,View b){
    check(!a.empty()&&!b.empty()&&a.size()<=64U&&b.size()<=64U);
    const auto n=b.size(),separator=a.size();
    std::vector<std::uint16_t> symbols;
    for(Byte x:a)symbols.push_back(static_cast<std::uint16_t>(static_cast<unsigned>(x)+1U));
    symbols.push_back(0U);
    for(Byte x:b)symbols.push_back(static_cast<std::uint16_t>(static_cast<unsigned>(x)+1U));
    std::vector<std::size_t> order;
    for(std::size_t i=0U;i<symbols.size();++i)order.push_back(i);
    std::sort(order.begin(),order.end(),[&](std::size_t i,std::size_t j){
        return std::lexicographical_compare(symbols.begin()+static_cast<std::ptrdiff_t>(i),symbols.end(),
              symbols.begin()+static_cast<std::ptrdiff_t>(j),symbols.end());
    });
    auto prefix=[&](std::size_t from,std::size_t to){
        check(from<a.size()&&to<n);std::size_t j=0U;
        while(j<a.size()-from&&j<n-to&&a[from+j]==b[to+j])++j;
        return j;
    };
    Result result;result.matches.resize(n);
    for(std::size_t i=0U;i<n;++i){
        std::size_t max_length=0U;
        for(std::size_t base=0U;base<a.size();++base)max_length=(std::max)(max_length,prefix(base,i));
        const auto place=std::find(order.begin(),order.end(),separator+1U+i);
        check(place!=order.end());
        std::size_t canonical=missing,nearest_length=0U;
        auto inspect=[&](std::size_t base){
            const auto length=prefix(base,i);
            if(length>nearest_length||(length==nearest_length&&length>0U&&base<canonical)){
                canonical=base;nearest_length=length;
            }
        };
        for(auto p=place;p!=order.begin();){--p;if(*p<separator){inspect(*p);break;}}
        for(auto p=place+1;p!=order.end();++p)if(*p<separator){inspect(*p);break;}
        check(nearest_length==max_length);
        result.matches[i]={static_cast<U32>(max_length),static_cast<U32>(canonical)};
    }
    struct Path {std::size_t cost{},j{};bool copy{};};
    std::vector<Path> paths(n+1U);
    for(std::size_t i=n;i>0U;){
        --i;Path p{n-i+3U,n,false};
        auto consider=[&](std::size_t j,std::size_t cost,bool copy){
            if(cost<p.cost||(cost==p.cost&&((!copy&&p.copy)||(copy==p.copy&&j>p.j))))p={cost,j,copy};
        };
        for(std::size_t j=i+1U;j<=n;++j)consider(j,j-i+3U+paths[j].cost,false);
        for(std::size_t from=0U;from<a.size();++from){
            const auto length=prefix(from,i);
            for(std::size_t k=8U;k<=length;++k)consider(i+k,5U+paths[i+k].cost,true);
        }
        paths[i]=p;
    }
    auto u16=[&](std::size_t x){check(x<=65535U);result.wire.push_back(static_cast<Byte>(x%256U));result.wire.push_back(static_cast<Byte>(x/256U));};
    for(std::size_t i=0U;i<n;){
        const auto p=paths[i];check(p.j>i&&p.j<=n);
        result.wire.push_back(p.copy?Byte{1U}:Byte{0U});u16(p.j-i-1U);
        if(p.copy){check(p.j-i>=8U&&p.j-i<=result.matches[i].length);u16(result.matches[i].offset);}
        else for(auto k=i;k<p.j;++k)result.wire.push_back(b[k]);
        i=p.j;
    }
    check(result.wire.size()==paths.front().cost);
    return result;
}
} // namespace flitzfs::clean_shift_edit_research::oracle
