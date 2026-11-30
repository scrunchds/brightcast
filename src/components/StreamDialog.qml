import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog
    title: translator.t("Stream Settings")
    modal: true
    standardButtons: Dialog.Ok | Dialog.Cancel
    width: 520
    ColumnLayout {
        anchors.fill: parent
        TextField { id: url; Layout.fillWidth: true; placeholderText: "rtmp://server/app" }
        TextField { id: key; Layout.fillWidth: true; placeholderText: translator.t("Stream key"); echoMode: TextInput.Password }
        ComboBox { Layout.fillWidth: true; model: ["Custom", "Twitch", "YouTube", "Facebook"] }
        RowLayout {
            Layout.fillWidth: true
            SpinBox { id: bitrate; Layout.fillWidth: true; from: 500; to: 20000; value: 6000; editable: true }
            Label { text: "kbps" }
        }
    }
    onAccepted: backend.startStream(url.text, key.text)
}
