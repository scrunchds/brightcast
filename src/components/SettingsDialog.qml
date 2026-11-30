import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    title: translator.t("Settings")
    modal: true
    standardButtons: Dialog.Close
    width: 560
    ColumnLayout {
        anchors.fill: parent
        CheckBox { text: translator.t("Follow Omarchy theme"); checked: true }
        ComboBox { Layout.fillWidth: true; model: [translator.t("System language"), "English", "Dansk"] }
        ComboBox { Layout.fillWidth: true; model: ["VA-API", "AMF", "CPU"] }
        Label { text: translator.t("AI models") + ": " + backend.check().modelDirectory; wrapMode: Text.Wrap }
    }
}
