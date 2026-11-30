import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    property string label
    property alias model: combo.model
    property string currentText
    signal activatedText(string activatedText)
    Label { text: root.label }
    ComboBox {
        id: combo
        Layout.fillWidth: true
        currentIndex: Math.max(0, find(root.currentText))
        onActivated: root.activatedText(currentText)
    }
}
