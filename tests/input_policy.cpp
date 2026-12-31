#include "policy.hpp"
#include <iostream>
using fcitx::CapabilityFlag;
using fcitx::CapabilityFlags;
using autocorrect::input::available;
int main(){
    unsigned tests=0;
    auto check=[&](CapabilityFlags flags,bool expected){++tests;return available(flags)==expected;};
    auto multiline=CapabilityFlags(CapabilityFlag::Preedit)|CapabilityFlag::Multiline;
    auto spell=CapabilityFlags(CapabilityFlag::Preedit)|CapabilityFlag::SpellCheck;
    if(!check(multiline,true)||!check(spell,true)||!check(CapabilityFlag::Preedit,true)
       ||!check(CapabilityFlag::Multiline,false)||!check(CapabilityFlag::NoFlag,false))return 1;
    for(auto flag:{CapabilityFlag::Password,CapabilityFlag::Sensitive,CapabilityFlag::Disable,
                   CapabilityFlag::NoSpellCheck,CapabilityFlag::Terminal,CapabilityFlag::Email,
                   CapabilityFlag::Url,CapabilityFlag::Digit,CapabilityFlag::Number,
                   CapabilityFlag::Dialable,CapabilityFlag::Name,CapabilityFlag::Date,CapabilityFlag::Time,
                   CapabilityFlag::Uppercase}){
        if(!check(multiline|flag,false)||!check(spell|flag,false)||!check(CapabilityFlags(CapabilityFlag::Preedit)|flag,false))return 1;
    }
    using namespace autocorrect::input;
    if(letter_prefix("Teh,")!=3||letter_prefix("hello")!=5||
       !append_letter("teh")||append_letter("teh,")||
       !append_punctuation("teh",',')||!append_punctuation("teh.",'!')||
       append_punctuation("teh..",'!')||append_punctuation("",'.')||
       append_punctuation("teh",'@')||append_punctuation("teh@",'.'))return 2;
    std::cout<<tests<<" input capability cases and 10 token-boundary checks passed\n";
}
