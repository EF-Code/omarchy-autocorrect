import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
ApplicationWindow {
    id: root
    visible: true
    width: 760
    height: 470
    title: "Omarchy Autocorrect Native QA"
    property string lastResult: ""
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 12
        Label { text: "Omarchy Autocorrect"; font.pixelSize: 28; font.bold: true }
        Label { text: "Local English input method · native application validation"; font.pixelSize: 14 }
        Label { text: "Normal writing field"; font.bold: true }
        TextArea {
            id: editor
            Layout.fillWidth: true
            Layout.fillHeight: true
            placeholderText: "Type a misspelled word followed by a space"
            inputMethodHints: Qt.ImhMultiLine
            wrapMode: TextEdit.Wrap
            font.pixelSize: 20
        }
        Label { text: "Sensitive field (synthetic QA only)"; font.bold: true }
        TextField {
            id: secret
            Layout.fillWidth: true
            echoMode: TextInput.Password
            inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData
            placeholderText: "Synthetic bypass fixture"
        }
        Label {
            text: "Normal field: " + (editor.text === "the, receive teh teh.com " ? "PASS" : "Waiting")
                  + "   Sensitive bypass: " + (secret.text === "teh " ? "PASS" : "Waiting")
            font.bold: true
        }
    }
    Shortcut { sequence: "Ctrl+1"; onActivated: editor.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+2"; onActivated: secret.forceActiveFocus() }
    // Synthetic test result only. Do not log contents of the sensitive field.
    Timer {
        interval: 750
        running: true
        repeat: true
        onTriggered: {
            var s = "QA_RESULT plain_exact=" + (editor.text === "the, receive teh teh.com ")
                    + " sensitive_exact=" + (secret.text === "teh ")
                    + " plain=" + JSON.stringify(editor.text)
                    + " sensitive_length=" + secret.text.length
            if (s !== root.lastResult) {
                root.lastResult = s
                console.log(s)
            }
        }
    }
    Component.onCompleted: editor.forceActiveFocus()
}
