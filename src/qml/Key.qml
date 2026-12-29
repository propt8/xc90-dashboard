import QtQuick 2.0
Rectangle {
    property string label
    property int size: 25
    property bool selected: false
    property color ink: "#ebf5ff"
    signal tapped()
    radius: 9
    color: touch.pressed ? "#456884" : selected ? "#2e506b" : "#172b3e"
    opacity: enabled ? 1 : 0.4
    Label { anchors.fill: parent; text: parent.label; size: parent.size; color: parent.ink }
    MouseArea { id: touch; anchors.fill: parent; onClicked: parent.tapped() }
}
