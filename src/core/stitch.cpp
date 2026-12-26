#include "core/stitch.hpp"
#include <algorithm>
namespace capsnag {
// KMP prefix function: the suffix of previous matching a prefix of next is the
// longest overlap. Follow its prefix borders to detect ambiguity in linear time.
std::size_t uniqueVerticalOverlap(const std::vector<std::uint64_t>& previous,
                                  const std::vector<std::uint64_t>& next,
                                  std::size_t minRows) noexcept {
    if(minRows==0||next.size()<2||previous.size()<minRows||next.size()<=minRows)return 0;
    try{
        std::vector<std::size_t> prefix(next.size(),0);
        for(std::size_t i=1,k=0;i<next.size();++i){
            while(k&&next[i]!=next[k])k=prefix[k-1];
            if(next[i]==next[k])++k;
            prefix[i]=k;
        }
        std::size_t k=0;
        // Earlier rows cannot affect an overlap longer than the next frame.
        const auto start=previous.size()>next.size()?previous.size()-next.size():0;
        for(std::size_t i=start;i<previous.size();++i){
            while(k&&(k==next.size()||previous[i]!=next[k]))k=prefix[k-1];
            if(previous[i]==next[k])++k;
        }
        if(k==next.size())return 0; // no new content; never append a periodic repeat
        if(k<minRows)return 0;
        if(prefix[k-1]>=minRows)return 0; // second valid overlap is ambiguous
        return k;
    }catch(...){return 0;}
}
}
