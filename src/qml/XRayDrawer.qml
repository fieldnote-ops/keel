import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: theme.surface
    border.color: theme.border
    border.width: 1

    readonly property var card: backend.atlas.activeCard
    readonly property bool zh: translator.isChinese

    Flickable {
        id: xrayScroll
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: xrayCol.implicitHeight + 32
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: KeelScrollBar {}

        ColumnLayout {
            id: xrayCol
            x: 16
            y: 16
            width: xrayScroll.width - 32
            spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                Layout.preferredWidth: 8
                Layout.preferredHeight: 8
                radius: 4
                color: theme.accent
            }

            Label {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: qsTr("X-Ray · Kernel & CLI Note")
                font.pixelSize: theme.textSize - 1
                font.bold: true
                color: theme.accent
                elide: Text.ElideRight
            }

            PillButton {
                compact: true
                subtle: true
                text: "✕"
                onClicked: backend.xrayOpen = false
            }
        }

        Label {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: String(root.zh ? (root.card.titleZh || "") : (root.card.titleEn || ""))
            font.pixelSize: theme.textSize + 2
            font.bold: true
            color: theme.foreground
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: liveCol.implicitHeight + 16
            radius: Math.min(6, theme.radius)
            color: theme.surfaceRaised
            border.color: theme.border
            border.width: 1

            ColumnLayout {
                id: liveCol
                anchors.fill: parent
                anchors.margins: 8
                spacing: 4

                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: qsTr("1 · LIVE MACHINE READING")
                    font.pixelSize: theme.textSize - 2
                    font.bold: true
                    color: theme.accent
                }
                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    text: String(root.zh ? (root.card.liveZh || "") : (root.card.liveEn || ""))
                    font.pixelSize: theme.textSize - 1
                    font.features: ({ "tnum": 1 })
                    color: theme.foreground
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Label {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: qsTr("2 · KERNEL CONTRACT & COST")
                font.pixelSize: theme.textSize - 2
                font.bold: true
                color: theme.muted
            }
            Label {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                lineHeight: 1.28
                text: String(root.zh ? (root.card.mechanismZh || "") : (root.card.mechanismEn || ""))
                font.pixelSize: theme.textSize - 1
                color: theme.foreground
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: cliCol.implicitHeight + 16
            radius: Math.min(6, theme.radius)
            color: theme.background
            border.color: theme.border
            border.width: 1

            ColumnLayout {
                id: cliCol
                anchors.fill: parent
                anchors.margins: 8
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: qsTr("3 · EQUIVALENT CLI")
                        font.pixelSize: theme.textSize - 2
                        font.bold: true
                        color: theme.muted
                    }
                    PillButton {
                        compact: true
                        text: qsTr("Copy [Y]")
                        onClicked: backend.copyText(String(root.card.cli || ""), root.zh)
                    }
                }

                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    wrapMode: Text.WrapAnywhere
                    font.family: "monospace"
                    font.pixelSize: theme.textSize - 1
                    text: "$ " + String(root.card.cli || "")
                    color: theme.ok
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: threshCardCol.implicitHeight + 16
            radius: Math.min(6, theme.radius)
            color: theme.surfaceRaised
            border.color: theme.border
            visible: String(root.zh ? (root.card.thresholdsZh || "") : (root.card.thresholdsEn || "")).length > 0

            ColumnLayout {
                id: threshCardCol
                anchors.fill: parent
                anchors.margins: 8
                spacing: 4
                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: qsTr("4 · OPERATIONAL THRESHOLDS")
                    font.pixelSize: theme.textSize - 2
                    font.bold: true
                    color: theme.warn
                }
                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    lineHeight: 1.25
                    font.pixelSize: theme.textSize - 1
                    color: theme.foreground
                    text: String(root.zh ? (root.card.thresholdsZh || "") : (root.card.thresholdsEn || ""))
                }
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: [
                    { k: "pulse.psi", l: "PSI" },
                    { k: "pulse.mem", l: qsTr("Memory") },
                    { k: "pulse.cpu", l: qsTr("Hybrid CPU") },
                    { k: "entity.coalition", l: "PSS / Cgroup" },
                    { k: "trace.flame", l: qsTr("Flame Graph") },
                    { k: "hw.peripherals", l: qsTr("udev / Bus") },
                    { k: "reclaim.btrfs", l: "Btrfs CoW" }
                ]
                delegate: PillButton {
                    required property var modelData
                    compact: true
                    active: backend.atlas.currentTopic === modelData.k
                    text: modelData.l
                    onClicked: backend.atlas.currentTopic = modelData.k
                }
            }
        }

        PillButton {
            Layout.fillWidth: true
            compact: true
            text: qsTr("Open Full Chapter in [6] Atlas →")
            onClicked: {
                backend.currentWorkspace = 5
                backend.xrayOpen = false
            }
        }

        Item { Layout.fillHeight: true }
    }
    }
}
