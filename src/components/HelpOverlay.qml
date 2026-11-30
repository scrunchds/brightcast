import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    signal close()
    color: Qt.rgba(0,0,0,0.72)
    MouseArea { anchors.fill: parent; onClicked: root.close() }
    Rectangle {
        width: 520
        height: 430
        anchors.centerIn: parent
        radius: theme.radius
        color: theme.bgColor
        border.color: theme.accent
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            Label { text: translator.t("Shortcuts"); font.pixelSize: 22; font.bold: true }
            Repeater {
                model: ["? — Help", "Q — Quit", "Space — Record", "Ctrl+Z — Undo", "Ctrl+Shift+Z — Redo", "1-9 — Switch scene", "F — Fullscreen preview"]
                Label { text: modelData; Layout.fillWidth: true }
            }
            Button { text: translator.t("Close"); Layout.alignment: Qt.AlignRight; onClicked: root.close() }
        }
    }
}
