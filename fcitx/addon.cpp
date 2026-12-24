// SPDX-License-Identifier: MIT
// Opt-in Fcitx input method, not a global input event monitor.
#include "engine.hpp"
#include "policy.hpp"
#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <fcitx/text.h>
#include <fcitx-utils/capabilityflags.h>
#include <fcitx-utils/key.h>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {
using namespace fcitx;


std::filesystem::path protectedPath(){
    if(const char *p=std::getenv("XDG_CONFIG_HOME");p&&*p)
        return std::filesystem::path(p)/"omarchy-autocorrect/protected-words.txt";
    if(const char *p=std::getenv("HOME");p&&*p)
        return std::filesystem::path(p)/".config/omarchy-autocorrect/protected-words.txt";
    return {};
}
struct State final: InputContextProperty {
    std::string word;
    bool literal=false;
    void clear() {
        volatile char *p=word.data();
        for(size_t i=0;i<word.size();++i)p[i]=0;
        word.clear();
    }
    ~State() override {clear();}
};
class Autocorrect final: public InputMethodEngineV2 {
    SimpleInputContextPropertyFactory<State> stateFactory_;
    autocorrect::Engine engine_;
    std::unique_ptr<HandlerTableEntry<EventHandler>> capabilityHandler_;
    static void preedit(InputContext *ic,const State &s){
        Text text(s.word,TextFormatFlag::Underline);
        text.setCursor(s.word.size());
        ic->inputPanel().setClientPreedit(text);
        ic->updatePreedit();
    }
    static void flush(InputContext *ic,State &s,bool commit){
        if(s.word.empty())return;
        auto raw=s.word; s.clear();preedit(ic,s);
        if(commit)ic->commitString(raw);
    }
public:
    explicit Autocorrect(Instance *instance):
        engine_(AUTOCORRECT_DATA_DIR,protectedPath()) {
        instance->inputContextManager().registerProperty("omarchy-autocorrect-state",&stateFactory_);
        // Lifecycle only: discard our own composition before its field stops
        // being eligible. This does not observe keys in other input methods.
        capabilityHandler_=instance->watchEvent<EventType::InputContextCapabilityAboutToChange>(
            EventWatcherPhase::PreInputMethod,[this,instance](CapabilityAboutToChangeEvent &e){
                auto *ic=e.inputContext();
                if(instance->inputMethod(ic)!="omarchy-autocorrect"||
                   autocorrect::input::available(e.newFlags()))return;
                auto &s=*ic->propertyFor(&stateFactory_);
                flush(ic,s,false);s.literal=false;
            });
    }
    void activate(const InputMethodEntry &,InputContextEvent &e) override {
        auto *ic=e.inputContext();auto &s=*ic->propertyFor(&stateFactory_);
        s.clear();s.literal=false;
    }
    void reset(const InputMethodEntry &,InputContextEvent &e) override {
        auto *ic=e.inputContext();auto &s=*ic->propertyFor(&stateFactory_);
        flush(ic,s,ic->hasFocus()&&autocorrect::input::available(ic->capabilityFlags()));
        s.literal=false;
    }
    void deactivate(const InputMethodEntry &entry,InputContextEvent &e) override {
        reset(entry,e);
    }
    void keyEvent(const InputMethodEntry &,KeyEvent &event) override {
        auto *ic=event.inputContext();auto &s=*ic->propertyFor(&stateFactory_);
        if(!ic->hasFocus()||!autocorrect::input::available(ic->capabilityFlags())||!engine_.ready()){
            if(!s.word.empty())flush(ic,s,false);
            s.literal=false;return;
        }
        if(event.isRelease())return;
        const auto key=event.key();
        if(key.check(FcitxKey_space,KeyState::Shift)&&!s.literal&&!s.word.empty()){
            auto raw=s.word; s.clear();preedit(ic,s);ic->commitString(raw+" ");
            event.filterAndAccept();return;
        }
        if(key.check(FcitxKey_space)){
            if(s.literal){s.literal=false;return;}
            if(s.word.empty())return;
            const auto n=autocorrect::input::letter_prefix(s.word);
            auto replacement=engine_.correct(std::string_view(s.word).substr(0,n)).text+s.word.substr(n);
            s.clear();preedit(ic,s);ic->commitString(replacement+" ");
            event.filterAndAccept();return;
        }
        if(s.literal) {
            if(key.check(FcitxKey_Return)||key.check(FcitxKey_KP_Enter)||key.check(FcitxKey_Tab))s.literal=false;
            return;
        }
        if(key.check(FcitxKey_BackSpace)&&!s.word.empty()){
            s.word.back()=0;s.word.pop_back();preedit(ic,s);
            event.filterAndAccept();return;
        }
        if(key.check(FcitxKey_Escape)&&!s.word.empty()){
            flush(ic,s,false);event.filterAndAccept();return;
        }
        const auto sym=key.sym();
        if(sym>=FcitxKey_a&&sym<=FcitxKey_z&&key.isSimple()&&autocorrect::input::append_letter(s.word)){
            s.word.push_back(static_cast<char>('a'+sym-FcitxKey_a));
            preedit(ic,s);event.filterAndAccept();return;
        }
        // Defer up to two sentence marks until a following space confirms a
        // word boundary. If more token material follows, commit raw instead:
        // URL fragments and identifiers must not be changed mid-token.
        const auto c=static_cast<char>(sym);
        if(sym>=FcitxKey_space&&sym<=FcitxKey_asciitilde&&
           (key.check(sym)||key.check(sym,KeyState::Shift))&&
           autocorrect::input::append_punctuation(s.word,c)){
            s.word.push_back(c);preedit(ic,s);event.filterAndAccept();return;
        }
        // Digits, other punctuation, non-ASCII, capitals and shortcuts commit raw.
        // Bypass the remainder of that token until a space is received.
        // A pure modifier is handled by the client without disrupting preedit.
        if(key.isModifier())return;
        flush(ic,s,true);
        s.literal=!(key.check(FcitxKey_Return)||key.check(FcitxKey_KP_Enter)||key.check(FcitxKey_Tab));
    }
};
class Factory final: public AddonFactory {
    AddonInstance *create(AddonManager *manager) override{
        return new Autocorrect(manager->instance());
    }
};
}
FCITX_ADDON_FACTORY(Factory)
