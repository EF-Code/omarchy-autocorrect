import QtQuick
import Quickshell
import Quickshell.Io
import qs.Ui
BarWidget {
    id: root
    moduleName: "io.github.ef-code.omarchy-autocorrect"
    implicitWidth: button.implicitWidth
    implicitHeight: button.implicitHeight
    Process { id: configTool; command: ["/usr/bin/fcitx5-configtool"] }
    BarIconButton {
        id: button
        anchors.fill: parent
        bar: root.bar
        text: root.vertical ? "A" : "Ab"
        tooltipText: "Autocorrect · Configure input method"
        onPressed: function(buttonCode) {
            if (buttonCode === Qt.LeftButton && !configTool.running)
                configTool.running = true
        }
    }
}
