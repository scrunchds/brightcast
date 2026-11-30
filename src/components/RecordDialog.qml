import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog
    title: translator.t("Recording Settings")
    modal: true
    standardButtons: Dialog.Ok | Dialog.Cancel
    width: 520
    ColumnLayout {
        anchors.fill: parent
        TextField { id: output; Layout.fillWidth: true; placeholderText: "~/Videos/procamstudio.mp4" }
        ComboBox { Layout.fillWidth: true; model: ["mp4", "mkv", "mov"] }
        ComboBox { Layout.fillWidth: true; model: ["h264", "hevc", "vp9"] }
        Slider { Layout.fillWidth: true; from: 1; to: 100; value: 80 }
    }
    onAccepted: backend.startRecording(output.text)
}
