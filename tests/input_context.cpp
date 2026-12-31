#include <fcitx/addonmanager.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <iostream>
#include <stdexcept>

using namespace fcitx;

class Editor final : public InputContext {
public:
    explicit Editor(InputContextManager &manager) : InputContext(manager, "synthetic") {
        created();
    }
    ~Editor() override { destroy(); }
    const char *frontend() const override { return "test"; }
    std::string committed;
    std::string composition;
    bool press(Key key) {
        KeyEvent event(this,key);
        return keyEvent(event);
    }
    void type(std::string_view text) {
        for(char c:text){
            Key key(static_cast<KeySym>(c),c>='A' && c<='Z' ? KeyStates(KeyState::Shift) : KeyStates());
            if(!press(key))committed.push_back(c);
        }
    }
    void commitStringImpl(const std::string &text) override { committed+=text; }
    void deleteSurroundingTextImpl(int,unsigned) override {}
    void forwardKeyImpl(const ForwardKeyEvent &) override {}
    void updatePreeditImpl() override { composition=inputPanel().clientPreedit().toString(); }
};

void require(bool ok,const char *message){
    if(!ok)throw std::runtime_error(message);
}

int main(int argc,char **argv){
    Instance instance(argc,argv);
    instance.addonManager().registerDefaultLoader(nullptr);
    instance.initialize();
    Editor editor(instance.inputContextManager());
    editor.setCapabilityFlags(CapabilityFlag::Preedit);
    editor.focusIn();
    instance.setCurrentInputMethod(&editor,"omarchy-autocorrect",true);
    require(instance.inputMethod(&editor)=="omarchy-autocorrect","input method unavailable");
    editor.type("neme Neme, name nome meme ");
    require(editor.committed=="name Name, name nome meme ","short-word correction failed");
    editor.committed.clear();
    editor.type("neme");
    editor.press(Key(FcitxKey_space,KeyState::Shift));
    require(editor.committed=="neme ","short-word literal bypass failed");
    editor.committed.clear();
    editor.type("percaptive");
    require(editor.composition=="perceptive","inline composition failed");
    editor.type(".");
    require(editor.composition=="perceptive.","sentence preview failed");
    editor.type(" Percaptive teh, recieve ");
    require(editor.committed=="perceptive. Perceptive the, receive ","word boundary failed");
    editor.committed.clear();
    editor.type("teh.com foo_teh TeH TEH teh");
    editor.press(Key(FcitxKey_space,KeyState::Shift));
    require(editor.committed=="teh.com foo_teh TeH TEH teh ","literal bypass failed");
    editor.committed.clear();
    editor.type("percaptive");
    editor.press(Key(FcitxKey_BackSpace));
    require(editor.composition=="percaptiv" || editor.composition=="perceptiv","Backspace lost original");
    editor.type("e.com ");
    require(editor.committed=="percaptive.com ","preview changed domain");
    editor.committed.clear();
    editor.type("tehx");
    editor.press(Key(FcitxKey_BackSpace));
    require(!editor.press(Key(FcitxKey_Return)) && editor.committed=="the","Return failed");
    editor.type("teh");
    require(!editor.press(Key(FcitxKey_Tab)) && editor.committed=="thethe","Tab failed");
    editor.type("teh");
    editor.setCapabilityFlags(CapabilityFlags(CapabilityFlag::Preedit)|CapabilityFlag::Password);
    // Fcitx can finalize the old composition before notifying the addon.
    require(editor.composition.empty(),"stale composition after field change");
    editor.committed.clear();
    editor.type("teh ");
    require(editor.composition.empty() && editor.committed=="teh ","password bypass failed");
    editor.setCapabilityFlags(CapabilityFlags(CapabilityFlag::Preedit)|CapabilityFlag::Multiline);
    editor.committed.clear();
    editor.type("teh");
    editor.press(Key(FcitxKey_Escape));
    editor.type("percaptive ");
    require(editor.committed=="perceptive ","multiline composition failed");
    editor.focusOut();
    std::cout<<"Synthetic Fcitx composition passed\n";
}
