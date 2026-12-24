#pragma once
#include <fcitx-utils/capabilityflags.h>
#include <initializer_list>
#include <string_view>
namespace autocorrect::input {
constexpr std::size_t max_letters=24;
inline std::size_t letter_prefix(std::string_view token) {
    return token.find_first_not_of("abcdefghijklmnopqrstuvwxyz")==std::string_view::npos
        ? token.size() : token.find_first_not_of("abcdefghijklmnopqrstuvwxyz");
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
    // Require an explicitly spell-check-enabled or multiline text context.
    // Unknown/sensitive/special-purpose fields always receive original keys.
    if(!f.test(CapabilityFlag::Preedit) ||
       !(f.test(CapabilityFlag::SpellCheck)||f.test(CapabilityFlag::Multiline)))return false;
    for(auto flag:{CapabilityFlag::Password,CapabilityFlag::Sensitive,CapabilityFlag::Disable,
                   CapabilityFlag::NoSpellCheck,CapabilityFlag::Terminal,CapabilityFlag::Email,
                   CapabilityFlag::Url,CapabilityFlag::Digit,CapabilityFlag::Number,
                   CapabilityFlag::Dialable,CapabilityFlag::Name,CapabilityFlag::Date,CapabilityFlag::Time,
                   CapabilityFlag::Uppercase})if(f.test(flag))return false;
    return true;
}
}
