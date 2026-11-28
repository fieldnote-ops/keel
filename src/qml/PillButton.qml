import QtQuick
import QtQuick.Controls

Rectangle {
    id: root
    property string text: ""
    property bool active: false
    property bool subtle: false
    property bool danger: false
    property bool compact: false
    property bool enabledButton: true
    signal clicked()

    implicitWidth: label.implicitWidth + (compact ? 16 : 22)
    implicitHeight: compact ? 26 : 30
    opacity: enabledButton ? 1.0 : 0.42
    radius: Math.min(5, theme.radius)

    color: {
        if (active) return theme.accent
        if (danger && mouse.containsMouse && enabledButton) return theme.bad
        if (mouse.containsMouse && enabledButton) return theme.surfaceRaised
        return subtle ? "transparent" : theme.background
    }
    Behavior on color { ColorAnimation { duration: 90 } }
    border.width: subtle && !active && !mouse.containsMouse ? 0 : 1
    border.color: {
        if (active) return theme.accent
        if (danger) return theme.bad
        if (mouse.containsMouse && enabledButton) return theme.muted
        return theme.border
    }
    Behavior on border.color { ColorAnimation { duration: 90 } }

    Label {
        id: label
        anchors.centerIn: parent
        textFormat: Text.PlainText
        text: root.text
        font.pixelSize: root.compact ? (theme.textSize - 2) : (theme.textSize - 1)
        font.bold: root.active
        color: {
            if (root.active) return theme.accentForeground
            if (root.danger && mouse.containsMouse && root.enabledButton) return theme.light ? "#faf7f0" : "#11131a"
            if (root.danger) return theme.bad
            return theme.foreground
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabledButton
        cursorShape: root.enabledButton ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.clicked()
    }
}
