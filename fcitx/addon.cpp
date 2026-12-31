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
    std::string replacement(const State &s) const {
        const auto n=autocorrect::input::letter_prefix(s.word);
        return engine_.correct(std::string_view(s.word).substr(0,n)).text+s.word.substr(n);
    }
    void preedit(InputContext *ic,const State &s){
        // Keep the original for further edits, Shift+Space and URL continuation.
        const auto display=autocorrect::input::letter_prefix(s.word)<s.word.size()
            ? replacement(s) : engine_.preview(s.word);
        Text text(display,TextFormatFlag::Underline);
        text.setCursor(display.size());
        ic->inputPanel().setClientPreedit(text);
        ic->updatePreedit();
    }
    void flush(InputContext *ic,State &s,bool commit){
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
        if(!ic->hasFocus()||!ic->isPreeditEnabled()||!autocorrect::input::available(ic->capabilityFlags())||!engine_.ready()){
            if(!s.word.empty())flush(ic,s,false);
            s.literal=false;return;
        }
        if(event.isRelease())return;
        const auto key=event.key();
        const bool literalSpace=key.check(FcitxKey_space,KeyState::Shift);
        const bool space=key.check(FcitxKey_space) || literalSpace;
        const bool enter=key.check(FcitxKey_Return) || key.check(FcitxKey_KP_Enter);
        if(space || enter || key.check(FcitxKey_Tab)){
            s.literal=false;
            if(s.word.empty())return;
            auto text=literalSpace ? s.word : replacement(s);
            s.clear();
            preedit(ic,s);
            if(space){
                text.push_back(' ');
                event.filterAndAccept();
            }
            // Return and Tab belong to the application (submit, newline, focus).
            ic->commitString(text);
            return;
        }
        if(s.literal)return;
        if(key.check(FcitxKey_BackSpace)&&!s.word.empty()){
            s.word.back()=0;s.word.pop_back();preedit(ic,s);
            event.filterAndAccept();return;
        }
        if(key.check(FcitxKey_Escape)&&!s.word.empty()){
            flush(ic,s,false);event.filterAndAccept();return;
        }
        const auto sym=key.sym();
        const bool lower=sym>=FcitxKey_a && sym<=FcitxKey_z && key.isSimple();
        const bool initial=s.word.empty() && sym>=FcitxKey_A && sym<=FcitxKey_Z &&
                           (key.check(sym) || key.check(sym,KeyState::Shift));
        if((lower || initial) && autocorrect::input::append_letter(s.word)){
            s.word.push_back(static_cast<char>(sym));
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
        // Digits, other punctuation, non-ASCII, internal capitals and shortcuts commit raw.
        // Bypass the remainder of that token until a space is received.
        // A pure modifier is handled by the client without disrupting preedit.
        if(key.isModifier())return;
        flush(ic,s,true);
        s.literal=true;
    }
};
class Factory final: public AddonFactory {
    AddonInstance *create(AddonManager *manager) override{
        return new Autocorrect(manager->instance());
    }
};
}
FCITX_ADDON_FACTORY(Factory)
