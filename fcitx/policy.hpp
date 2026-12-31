#pragma once
#include <fcitx-utils/capabilityflags.h>
#include <initializer_list>
#include <string_view>
namespace autocorrect::input {
constexpr std::size_t max_letters=24;
inline std::size_t letter_prefix(std::string_view token) {
    const auto start=!token.empty() && token.front()>='A' && token.front()<='Z' ? 1u : 0u;
    const auto end=token.find_first_not_of("abcdefghijklmnopqrstuvwxyz",start);
    return end==std::string_view::npos ? token.size() : end;
}
inline bool punct(char c){return std::string_view(".,!?;:").find(c)!=std::string_view::npos;}
inline bool append_letter(std::string_view token) {
    return token.size()<max_letters&&letter_prefix(token)==token.size();
}
inline bool append_punctuation(std::string_view token,char c) {
    const auto n=letter_prefix(token);
    if(!punct(c)||n==0||n>max_letters||token.size()-n>=2)return false;
    for(char ch:token.substr(n))if(!punct(ch))return false;
    return true;
}

inline bool available(fcitx::CapabilityFlags f) {
    using fcitx::CapabilityFlag;
    // Plain single-line editors often provide only inline composition.
    if(!f.test(CapabilityFlag::Preedit)) return false;
    for(auto flag:{CapabilityFlag::Password,CapabilityFlag::Sensitive,CapabilityFlag::Disable,
                   CapabilityFlag::NoSpellCheck,CapabilityFlag::Terminal,CapabilityFlag::Email,
                   CapabilityFlag::Url,CapabilityFlag::Digit,CapabilityFlag::Number,
                   CapabilityFlag::Dialable,CapabilityFlag::Name,CapabilityFlag::Date,CapabilityFlag::Time,
                   CapabilityFlag::Uppercase})if(f.test(flag))return false;
    return true;
}
}
