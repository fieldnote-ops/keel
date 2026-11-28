import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    property string text: ""
    property string placeholderText: ""
    property string keyHint: "/"
    signal textEdited(string newText)

    function forceInputFocus() {
        input.forceActiveFocus()
    }

    implicitHeight: 32
    radius: Math.min(5, theme.radius)
    color: theme.background
    border.width: 1
    border.color: input.activeFocus ? theme.accent : theme.border

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 8
        spacing: 8

        Label {
            textFormat: Text.PlainText
            text: "⌕"
            font.pixelSize: theme.textSize
            color: input.activeFocus ? theme.accent : theme.muted
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            TextInput {
                id: input
                objectName: "keelSearchInput"
                anchors.fill: parent
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                color: theme.foreground
                selectionColor: theme.accent
                selectedTextColor: theme.accentForeground
                font.pixelSize: theme.textSize - 1
                text: root.text
                onTextEdited: {
                    root.text = input.text
                    root.textEdited(input.text)
                }
                Keys.onEscapePressed: {
                    input.focus = false
                }
            }

            Label {
                anchors.fill: parent
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                visible: input.text.length === 0
                textFormat: Text.PlainText
                text: root.placeholderText
                font.pixelSize: theme.textSize - 1
                color: theme.muted
            }
        }

        Rectangle {
            visible: input.text.length === 0 && root.keyHint.length > 0 && !input.activeFocus
            Layout.preferredWidth: hintLbl.implicitWidth + 10
            Layout.preferredHeight: 18
            radius: 3
            color: theme.surface
            border.color: theme.border
            Label {
                id: hintLbl
                anchors.centerIn: parent
                textFormat: Text.PlainText
                font.family: "monospace"
                font.pixelSize: theme.textSize - 3
                color: theme.muted
                text: root.keyHint
            }
        }

        Rectangle {
            visible: input.text.length > 0
            Layout.preferredWidth: 20
            Layout.preferredHeight: 20
            radius: 3
            color: theme.surfaceRaised
            Label {
                anchors.centerIn: parent
                textFormat: Text.PlainText
                font.pixelSize: theme.textSize - 2
                color: theme.muted
                text: "✕"
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    input.text = ""
                    root.text = ""
                    root.textEdited("")
                }
            }
        }
    }
}
