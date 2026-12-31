import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons

Item {
    id: root
    property var pluginRegistry: null
    property var manifest: null
    readonly property string setupPath: manifest ? manifest.__sourceDir + "/scripts/setup.py" : ""
    readonly property string removalPath: Quickshell.env("HOME") + "/.local/lib/omarchy-autocorrect/setup.py"
    function launch(path, action) {
        return ["/usr/bin/bash", "-c", 'py="$HOME/.venv/bin/python"; [[ -x "$py" ]] || py=/usr/bin/python3; exec "$py" -I "$1" "$2"', "autocorrect", path, action]
    }
    Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

    // Services run once per shell, independent of bar placement and monitors.
    Process {
        id: setup
        command: root.launch(root.setupPath, "install")
        stdout: SplitParser { onRead: line => console.info("[autocorrect]", line) }
        stderr: SplitParser { onRead: line => console.warn("[autocorrect]", line) }
        onExited: function(code) {
            if (code === 0) {
                InputMethodState.refreshProfilePath()
            } else {
                Quickshell.execDetached(["/usr/bin/notify-send", "Omarchy Autocorrect", strings.t("failed")])
            }
        }
    }

    // The shell injects the registry after construction. A preview has no registry.
    Component.onCompleted: Qt.callLater(function() {
        if (root.pluginRegistry && root.pluginRegistry.enabled && root.manifest && root.manifest.__sourceDir)
            setup.running = true
    })
    Connections {
        target: root.pluginRegistry
        function onEnabledChanged() {
            if (root.pluginRegistry && !root.pluginRegistry.enabled)
                Quickshell.execDetached(root.launch(root.removalPath, "remove"))
        }
    }
}
