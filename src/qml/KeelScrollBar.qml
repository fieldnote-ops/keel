import QtQuick
import QtQuick.Controls

ScrollBar {
    id: control
    hoverEnabled: true
    policy: ScrollBar.AsNeeded
    padding: 2
    implicitWidth: 8

    contentItem: Rectangle {
        implicitWidth: control.hovered || control.pressed ? 5 : 3
        implicitHeight: 28
        radius: width / 2
        color: control.pressed
               ? theme.accent
               : (control.hovered ? theme.accent : theme.muted)
        opacity: control.size >= 0.995
                 ? 0.0
                 : (control.pressed ? 0.95 : (control.hovered ? 0.80 : (control.active ? 0.58 : 0.34)))

        Behavior on implicitWidth { NumberAnimation { duration: 100 } }
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }

    background: Item {}
}
