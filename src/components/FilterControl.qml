import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    property string title
    property real from: 0
    property real to: 1
    property real value: 0
    signal changed(real value)
    Label { text: root.title + ": " + slider.value.toFixed(2) }
    Slider { id: slider; Layout.fillWidth: true; from: root.from; to: root.to; value: root.value; onMoved: root.changed(value) }
}
