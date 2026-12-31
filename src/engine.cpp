#include "engine.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <set>
#include <mutex>
#include <stdexcept>
#include <sstream>
#include <openssl/sha.h>
extern "C" {
#include "model.h"
}

namespace autocorrect {
namespace {
constexpr size_t model_size=36060;
constexpr unsigned max_word=24, max_candidates=24, dictionary_rows=15000;
constexpr char cache_header[]="OMAC-SCORES-2\n9e96769b58ec4275e527138c7512c1808ef087e1eb1d74f6c057b5d54565169f\n63e534b6c305df7672bb4dbebc90d137a270da37f5c6429a3779a62474d282ee\n";
constexpr std::array<unsigned char,16> header{77,75,83,49,43,24,5,4,64,64,0,0,0,0,200,66};
constexpr std::string_view model_digest="9e96769b58ec4275e527138c7512c1808ef087e1eb1d74f6c057b5d54565169f";
constexpr std::string_view dictionary_digest="63e534b6c305df7672bb4dbebc90d137a270da37f5c6429a3779a62474d282ee";
constexpr std::string_view known_digest="e1dfbb04c802ffc77a2e926e4053874b8735abc70a278e995f5640be784cfc49";
bool digest_matches(const void *data,size_t size,std::string_view expected){
    unsigned char hash[SHA256_DIGEST_LENGTH];
    if(!SHA256(static_cast<const unsigned char*>(data),size,hash))return false;
    constexpr char hex[]="0123456789abcdef";
    for(size_t i=0;i<sizeof(hash);++i)
        if(expected[2*i]!=hex[hash[i]>>4]||expected[2*i+1]!=hex[hash[i]&15])return false;
    return true;
}
std::string read_bounded(const std::filesystem::path &p,size_t max){
    std::ifstream stream(p,std::ios::binary|std::ios::ate);
    if(!stream||stream.tellg()<=0||stream.tellg()>static_cast<std::streamoff>(max))return {};
    std::string data(static_cast<size_t>(stream.tellg()),'\0');stream.seekg(0);
    if(!stream.read(data.data(),data.size()))return {};
    return data;
}
std::mutex runtime_mutex; // The firmware runtime uses one shared workspace.
bool lowercase(std::string_view s) {
    return std::all_of(s.begin(),s.end(),[](char c){return c>='a'&&c<='z';});
}
bool valid_model(const std::vector<unsigned char> &b) {
    if(b.size()!=model_size || !std::equal(header.begin(),header.end(),b.begin())) return false;
    if constexpr (std::endian::native != std::endian::little) return false;
    size_t offset=16;
    auto table=[&](size_t n) {
        if(offset+4+n>b.size()) return false;
        float s; std::memcpy(&s,b.data()+offset,4);
        offset+=4+n;
        return std::isfinite(s)&&s>0&&s<=10;
    };
    if(!table(43*24)) return false;
    for(int l=0;l<5;++l) {
        if(!table(24)) return false;
        for(int i=0;i<4;++i) if(!table(24*24)) return false;
        if(!table(24)) return false;
        for(int i=0;i<3;++i) if(!table(24*64)) return false;
    }
    return table(24)&&offset==b.size();
}
double slip_weight(std::string_view typed,std::string_view candidate) {
    constexpr std::string_view rows[]{"qwertyuiop","asdfghjkl","zxcvbnm"};
    constexpr double stagger[]{0,0.25,0.75};
    if(typed.size()==candidate.size()){
        std::array<size_t,2> diff{};size_t n=0;
        for(size_t i=0;i<typed.size();++i)if(typed[i]!=candidate[i]){
            if(n==2)return 0.25;
            diff[n++]=i;
        }
        if(n==2&&diff[1]==diff[0]+1&&typed[diff[0]]==candidate[diff[1]]&&typed[diff[1]]==candidate[diff[0]])return 4;
        if(n==1){
            auto point=[&](char c){
                for(size_t r=0;r<3;++r){
                    auto col=rows[r].find(c);
                    if(col!=std::string_view::npos)return std::pair<double,double>{col+stagger[r],double(r)};
                }
                return std::pair<double,double>{100,100};
            };
            auto a=point(typed[diff[0]]),b=point(candidate[diff[0]]);
            return std::hypot(a.first-b.first,a.second-b.second)<=1.5?2.5:0.25;
        }
        return 0.25;
    }
    const auto shorter=typed.size()<candidate.size()?typed:candidate;
    const auto longer=typed.size()<candidate.size()?candidate:typed;
    for(size_t i=0;i<longer.size();++i){
        if(longer.substr(0,i)==shorter.substr(0,i)&&longer.substr(i+1)==shorter.substr(i)){
            if((i&&longer[i]==longer[i-1])||(i+1<longer.size()&&longer[i]==longer[i+1]))return 4;
            return 2.5;
        }
    }
    return 0.25;
}
double score(std::string_view s) {
    float probs[MS_SYMBOLS];
    ms_truncate(0);
    ms_step(1,probs); // Start of a fresh, isolated composition; no prior text.
    double result=0;
    for(char c:s) {
        const auto id=static_cast<uint8_t>(17+c-'a');
        result+=probs[id];
        ms_step(id,probs);
    }
    result+=probs[9]; // End-of-word space.
    ms_truncate(0);
    return result;
}
}

Engine::Engine(const std::filesystem::path &data, const std::filesystem::path &protected_words) {
    std::ifstream model(data/"student.bin",std::ios::binary|std::ios::ate);
    if(!model || model.tellg()!=static_cast<std::streamoff>(model_size)) return;
    model_.resize(model_size);
    model.seekg(0);
    if(!model.read(reinterpret_cast<char*>(model_.data()),model_size)||!digest_matches(model_.data(),model_.size(),model_digest)||!valid_model(model_)) return;
    const auto dictionary_bytes=read_bounded(data/"words.txt",200000);
    if(dictionary_bytes.empty()||!digest_matches(dictionary_bytes.data(),dictionary_bytes.size(),dictionary_digest))return;
    std::istringstream words(dictionary_bytes);
    std::string word;
    unsigned rank=0;
    while(std::getline(words,word)) {
        if(++rank>15000) {words_.clear();return;}
        if(word.size()<=max_word && lowercase(word)&&!word.empty())
            words_.emplace(word,rank);
    }
    ready_=words.eof() && rank==dictionary_rows && words_.size()>=12000;
    if(ready_){
        std::ifstream cache(data/"candidate-scores.bin",std::ios::binary|std::ios::ate);
        constexpr auto cache_size=sizeof(cache_header)+sizeof(double)*dictionary_rows;
        if(cache&&cache.tellg()==static_cast<std::streamoff>(cache_size)){
            cache.seekg(0);char marker[sizeof(cache_header)];
            std::vector<double> values(dictionary_rows);
            if(cache.read(marker,sizeof marker)&&std::equal(std::begin(marker),std::end(marker),std::begin(cache_header))
               &&cache.read(reinterpret_cast<char*>(values.data()),sizeof(double)*dictionary_rows)
               &&std::all_of(values.begin(),values.end(),[](double x){return std::isfinite(x)&&x>=-1000&&x<=0;})){
                candidate_scores_=std::move(values);
            }
        }
    }
    // The full lexicon also supplies unambiguous long-word corrections.
    const auto known_bytes=read_bounded(data/"known-english.txt",3000000);
    if(!known_bytes.empty()&&digest_matches(known_bytes.data(),known_bytes.size(),known_digest)){
        std::istringstream known(known_bytes);
        while(std::getline(known,word)){
            if(word.size()<=max_word&&lowercase(word)&&!word.empty())known_english_.insert(word);
        }
    }
    ready_=ready_&&known_english_.size()>=80000&&known_english_.size()<=100000;
    // Optional user-maintained vocabulary, read only at engine startup.
    if(!protected_words.empty()) {
        std::ifstream custom(protected_words,std::ios::ate);
        if(custom&&custom.tellg()>=0&&custom.tellg()<=65536) {
            custom.seekg(0);
            while(std::getline(custom,word)) {
                if(word.size()<=max_word&&lowercase(word)&&!word.empty())
                    protected_.insert(word);
            }
        }
    }
}
bool Engine::build_score_cache(const std::filesystem::path &output) const {
    if(!ready_)return false;
    const std::lock_guard<std::mutex> lock(runtime_mutex);
    if(!ms_open(model_.data()))return false;
    struct CacheGuard {~CacheGuard(){ms_clear();}} guard;
    std::vector<double> values(dictionary_rows,0);
    for(const auto &[word,rank]:words_){
        const auto s=score(word);
        if(!std::isfinite(s)||s>0||s<-1000)return false;
        values.at(rank-1)=s;
    }
    std::ofstream out(output,std::ios::binary|std::ios::trunc);
    out.write(cache_header,sizeof cache_header)
       .write(reinterpret_cast<const char*>(values.data()),sizeof(double)*values.size());
    out.flush();return bool(out);
}
std::string Engine::preview(std::string_view input) const {
    if(input.size()<3 || input.size()>max_word)return std::string(input);
    std::string prefix(input);
    if(prefix.front()>='A' && prefix.front()<='Z')prefix.front()+='a'-'A';
    // Avoid changing a partial spelling while a dictionary completion exists.
    const auto next=known_english_.lower_bound(prefix);
    if(next!=known_english_.end() && next->starts_with(prefix))return std::string(input);
    return correct(input).text;
}

Result Engine::correct(std::string_view input,Mode mode) const {
    auto result=Result{std::string(input),0,0};
    if(!ready_ || input.size()<3 || input.size()>max_word) return result;
    const bool title=input.front()>='A' && input.front()<='Z';
    if(title) result.text.front()+='a'-'A';
    if(!lowercase(result.text)) return {std::string(input)};
    auto corrected=correct_lower(result.text,mode);
    if(title) corrected.text.front()-='a'-'A';
    return corrected;
}

Result Engine::correct_lower(std::string_view input,Mode mode) const {
    Result result{std::string(input)};
    if(words_.contains(result.text) || protected_.contains(result.text) ||
       (mode!=Mode::LegacyModel && known_english_.contains(result.text))) return result;
    const std::string w(input);
    std::set<std::string> found;
    // Keep the ranked search intact. For longer words, also track whether
    // exactly one spelling across both dictionaries is one edit away.
    const bool expand=w.size()>=7 && (mode==Mode::Model || mode==Mode::UncachedModel);
    std::string unique;
    bool ambiguous=false;
    auto add=[&](const std::string &v) {
        if(v.size()<3 || v.size()>max_word || v.front()!=w.front() || v==w) return;
        const bool ranked=words_.contains(v);
        if(ranked) found.insert(v);
        if(expand && !ambiguous && (ranked || known_english_.contains(v))){
            if(unique.empty()) unique=v;
            else if(unique!=v) ambiguous=true;
        }
    };
    for(size_t i=0;i<w.size();++i) {
        auto v=w;
        v.erase(i,1); add(v);
        if(i+1<w.size()){v=w;std::swap(v[i],v[i+1]);add(v);}
        for(char c='a';c<='z';++c){v=w;v[i]=c;add(v);}
    }
    for(size_t i=0;i<=w.size();++i)
        for(char c='a';c<='z';++c){auto v=w;v.insert(v.begin()+i,c);add(v);}
    result.candidates=found.size();
    if(!ambiguous && !unique.empty()){
        result.text=unique;
        result.candidates=1;
        return result;
    }
    if(found.empty()||found.size()>max_candidates) return result;
    const auto dictionary_best=std::min_element(found.begin(),found.end(),[&](auto &a,auto &b){return words_.at(a)<words_.at(b);});
    if(mode==Mode::Dictionary) {
        result.text=*dictionary_best;return result;
    }
    const std::lock_guard<std::mutex> lock(runtime_mutex);
    if(!ms_open(model_.data())) return result;
    struct CacheGuard { ~CacheGuard() { ms_clear(); } } cache_guard;
    const bool weighted=mode==Mode::WeightedModel;
    const double slip_rate=weighted?0.02:0.01;
    const double keep=score(w)+std::log1p(-slip_rate);
    if(!std::isfinite(keep))return result;
    // An intentionally conservative prior: the entire edit budget is 1%.
    double weight_sum=0;
    for(const auto &c:found)weight_sum+=weighted?slip_weight(w,c):1.;
    const double prior=std::log(slip_rate/weight_sum);
    std::vector<double> scores;
    double max=keep,bestScore=keep;
    std::string best=w;
    for(const auto &c:found){
        const double likelihood=(mode!=Mode::UncachedModel&&cached())?candidate_scores_.at(words_.at(c)-1):score(c);
        const double s=likelihood+prior+(weighted?std::log(slip_weight(w,c)):0.);
        if(!std::isfinite(s))return result;
        scores.push_back(s);max=std::max(max,s);
        if(s>bestScore){best=c;bestScore=s;}
    }
    double denom=std::exp(keep-max);
    for(double s:scores)denom+=std::exp(s-max);
    result.confidence=std::exp(bestScore-max)/denom;
    if(best==w)return result;
    const bool agrees=best==*dictionary_best;
    double threshold=0.9;
    // For short typos, accept a slightly weaker model score only when the
    // two ranked options are far apart and both signals favor a common word.
    if(agrees && w.size()<=5 && found.size()==2 &&
       (mode==Mode::Model || mode==Mode::UncachedModel)){
        const auto &other=best==*found.begin() ? *found.rbegin() : *found.begin();
        const auto rank=words_.at(best);
        if(rank<=500 && words_.at(other)>=10*rank)threshold=0.85;
    }
    if((agrees && result.confidence>=threshold) || (weighted && result.confidence>=0.98))
        result.text=best;
    return result;
}
}
