import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    property string name
    property bool selected
    signal choose()
    signal remove()
    height: 44
    radius: theme.radius
    color: selected ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22) : "transparent"
    RowLayout {
        anchors.fill: parent
        anchors.margins: 6
        Label { text: root.name; Layout.fillWidth: true; elide: Text.ElideRight }
        ToolButton { text: "×"; onClicked: root.remove() }
    }
    MouseArea { anchors.fill: parent; onClicked: root.choose(); z: -1 }
}
