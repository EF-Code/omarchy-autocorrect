import QtQuick
import Quickshell
import Quickshell.Io
import qs.Ui
import qs.Commons
BarWidget {
    id: root
    moduleName: "io.github.ef-code.omarchy-autocorrect"
    implicitWidth: button.implicitWidth
    implicitHeight: button.implicitHeight
    readonly property var profile: InputMethodState.state
    readonly property bool registered: methods.includes("omarchy-autocorrect")
    readonly property bool selected: profile.current === "omarchy-autocorrect"
    readonly property var methods: profile.methods || []
    property string previous: ""
    Translations { id: strings; directory: Qt.resolvedUrl("i18n") }
    Process { id: configTool; command: ["/usr/bin/fcitx5-configtool"] }
    BarIconButton {
        id: button
        anchors.fill: parent
        bar: root.bar
        text: root.vertical ? "A" : "Ab"
        active: root.selected
        tooltipText: !root.registered ? strings.t("setup") : root.selected ? strings.t("active") : strings.t("inactive")
        onPressed: function(buttonCode) {
            if (buttonCode === Qt.RightButton || !root.methods.includes("omarchy-autocorrect")) {
                configTool.running = true
            } else if (buttonCode === Qt.LeftButton) {
                // Omarchy queues a cycle until an editor has focus.
                if (root.methods.length === 2 && root.methods.some(name => name.startsWith("keyboard-"))) {
                    InputMethodState.cycle()
                    return
                }
                if (!root.selected)
                    root.previous = root.profile.current || ""
                const fallback = root.methods.find(name => name.startsWith("keyboard-"))
                const target = root.selected ? (root.methods.includes(root.previous) ? root.previous : fallback) : "omarchy-autocorrect"
                if (target)
                    Quickshell.execDetached(["/usr/bin/fcitx5-remote", "-s", target])
                else
                    configTool.running = true
            }
        }
    }
}
