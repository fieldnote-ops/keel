import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    readonly property var atl: backend.atlas
    readonly property var card: atl.activeCard
    readonly property bool zh: translator.isChinese
    readonly property bool narrow: root.width < 900

    GridLayout {
        anchors.fill: parent
        anchors.margins: root.narrow ? 12 : 16
        columns: root.narrow ? 1 : 2
        columnSpacing: 14
        rowSpacing: 10

        // Chapter Index: Full sidebar on wide desktop; sleek compact 2x3 chapter grid on split-screen!
        Rectangle {
            Layout.fillWidth: root.narrow
            Layout.preferredWidth: root.narrow ? -1 : 440
            Layout.fillHeight: !root.narrow
            implicitHeight: root.narrow ? (narrowChapGrid.implicitHeight + 24) : -1
            radius: Math.min(8, theme.radius)
            color: theme.surface
            border.color: theme.border

            // Wide Desktop Full Sidebar
            ColumnLayout {
                visible: !root.narrow
                anchors.fill: parent
                anchors.margins: 14
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    font.pixelSize: theme.textSize + 2
                    font.bold: true
                    color: theme.foreground
                    text: qsTr("Atlas · Live OS & Omarchy Fieldbook")
                }
                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    font.pixelSize: theme.textSize - 2
                    color: theme.muted
                    text: qsTr("Every chapter binds directly to this machine's live kernel state and teaches the exact CLI idiom.")
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    model: atl.chapters
                    ScrollBar.vertical: KeelScrollBar {}

                    delegate: Rectangle {
                        required property var modelData
                        width: ListView.view.width
                        implicitHeight: chCol.implicitHeight + 16
                        radius: Math.min(6, theme.radius)
                        readonly property bool sel: atl.currentTopic === modelData.topic
                        color: sel ? (theme.colors.selection || theme.surfaceRaised)
                                   : (chMouse.containsMouse ? theme.surfaceRaised : theme.background)
                        border.color: sel ? theme.accent : theme.border

                        Rectangle {
                            visible: parent.sel
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.topMargin: 8
                            anchors.bottomMargin: 8
                            width: 3
                            radius: 1.5
                            color: theme.accent
                        }

                        ColumnLayout {
                            id: chCol
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 3

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    textFormat: Text.PlainText
                                    font.family: "monospace"
                                    font.pixelSize: theme.textSize - 2
                                    font.bold: true
                                    color: theme.accent
                                    text: modelData.tag
                                }
                                Item { Layout.fillWidth: true }
                                Label {
                                    textFormat: Text.PlainText
                                    font.features: ({ "tnum": 1 })
                                    font.pixelSize: theme.textSize - 2
                                    color: theme.ok
                                    text: root.zh ? modelData.liveMetricZh : modelData.liveMetricEn
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                font.bold: true
                                font.pixelSize: theme.textSize
                                color: theme.foreground
                                text: root.zh ? modelData.titleZh : modelData.titleEn
                            }

                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                font.pixelSize: theme.textSize - 2
                                color: theme.muted
                                text: root.zh ? modelData.subZh : modelData.subEn
                            }
                        }

                        MouseArea {
                            id: chMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: atl.currentTopic = modelData.topic
                        }
                    }
                }
            }

            // Split-Screen Compact 2-Column Chapter Selector Grid
            GridLayout {
                id: narrowChapGrid
                visible: root.narrow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 10
                columns: 2
                columnSpacing: 6
                rowSpacing: 6

                Repeater {
                    model: atl.chapters
                    delegate: Rectangle {
                        id: miniCard
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: 46
                        radius: Math.min(5, theme.radius)
                        readonly property bool sel: atl.currentTopic === modelData.topic
                        color: sel ? (theme.colors.selection || theme.surfaceRaised)
                                   : (miniMouse.containsMouse ? theme.surfaceRaised : theme.background)
                        border.color: sel ? theme.accent : theme.border

                        Rectangle {
                            visible: miniCard.sel
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.topMargin: 6
                            anchors.bottomMargin: 6
                            width: 3
                            radius: 1.5
                            color: theme.accent
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 9
                            anchors.rightMargin: 8
                            anchors.topMargin: 5
                            anchors.bottomMargin: 5
                            spacing: 1

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Label {
                                    textFormat: Text.PlainText
                                    font.family: "monospace"
                                    font.pixelSize: theme.textSize - 3
                                    font.bold: true
                                    color: theme.accent
                                    text: miniCard.modelData.tag
                                }
                                Item { Layout.fillWidth: true }
                                Label {
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                    font.features: ({ "tnum": 1 })
                                    font.pixelSize: theme.textSize - 3
                                    color: theme.ok
                                    text: root.zh ? miniCard.modelData.liveMetricZh : miniCard.modelData.liveMetricEn
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                                font.bold: true
                                font.pixelSize: theme.textSize - 1
                                color: theme.foreground
                                text: root.zh ? (miniCard.modelData.shortTitleZh || miniCard.modelData.titleZh)
                                              : (miniCard.modelData.shortTitleEn || miniCard.modelData.titleEn)
                            }
                        }

                        MouseArea {
                            id: miniMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: atl.currentTopic = miniCard.modelData.topic
                        }
                    }
                }
            }
        }

        // Right / Bottom Scrollable Fieldbook Reading Pane (100% full width in split-screen, never clips!)
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Math.min(8, theme.radius)
            color: theme.surface
            border.color: theme.border
            clip: true

            Flickable {
                id: atlasReadScroll
                anchors.fill: parent
                clip: true
                contentWidth: width
                contentHeight: readCol.implicitHeight + (root.narrow ? 32 : 48)
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: KeelScrollBar {}

                ColumnLayout {
                    id: readCol
                    x: root.narrow ? 16 : 24
                    y: root.narrow ? 16 : 24
                    width: atlasReadScroll.width - (root.narrow ? 32 : 48)
                    spacing: root.narrow ? 12 : 16

                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pixelSize: root.narrow ? (theme.textSize + 4) : (theme.textSize + 6)
                    font.bold: true
                    color: theme.foreground
                    text: String(root.zh ? (root.card.titleZh || "") : (root.card.titleEn || ""))
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: liveBox.implicitHeight + 20
                    radius: Math.min(6, theme.radius)
                    color: theme.surfaceRaised
                    border.color: theme.accent

                    ColumnLayout {
                        id: liveBox
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 4
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            font.bold: true
                            font.pixelSize: theme.textSize - 1
                            color: theme.accent
                            text: qsTr("LIVE EVIDENCE ON THIS MACHINE")
                        }
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            font.features: ({ "tnum": 1 })
                            font.pixelSize: theme.textSize + 1
                            color: theme.foreground
                            text: String(root.zh ? (root.card.liveZh || "") : (root.card.liveEn || ""))
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        font.bold: true
                        font.pixelSize: theme.textSize
                        color: theme.muted
                        text: qsTr("KERNEL CONTRACT · EXECUTION PATH · COST")
                    }
                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        lineHeight: 1.38
                        font.pixelSize: theme.textSize + 1
                        color: theme.foreground
                        text: String(root.zh ? (root.card.mechanismZh || "") : (root.card.mechanismEn || ""))
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: threshCol.implicitHeight + 20
                    radius: Math.min(6, theme.radius)
                    color: theme.surfaceRaised
                    border.color: theme.border
                    visible: String(root.zh ? (root.card.thresholdsZh || "") : (root.card.thresholdsEn || "")).length > 0

                    ColumnLayout {
                        id: threshCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 4
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            font.bold: true
                            font.pixelSize: theme.textSize - 1
                            color: theme.warn
                            text: qsTr("OPERATIONAL THRESHOLDS & HEURISTICS")
                        }
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            lineHeight: 1.32
                            font.pixelSize: theme.textSize
                            color: theme.foreground
                            text: String(root.zh ? (root.card.thresholdsZh || "") : (root.card.thresholdsEn || ""))
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: cmdBox.implicitHeight + 20
                    radius: Math.min(6, theme.radius)
                    color: theme.background
                    border.color: theme.border

                    ColumnLayout {
                        id: cmdBox
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                font.bold: true
                                font.pixelSize: theme.textSize - 1
                                color: theme.muted
                                text: qsTr("REPRODUCIBLE TERMINAL & OMARCHY SKILL")
                            }
                            PillButton {
                                compact: true
                                active: true
                                text: qsTr("Copy Command [Y]")
                                onClicked: backend.copyText(String(root.card.cli || ""), root.zh)
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            wrapMode: Text.WrapAnywhere
                            font.family: "monospace"
                            font.pixelSize: theme.textSize
                            color: theme.ok
                            text: "$ " + String(root.card.cli || "")
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: String(root.zh ? (root.card.jumpLabelZh || "") : (root.card.jumpLabelEn || "")).length > 0
                    Item { Layout.fillWidth: true }
                    PillButton {
                        text: String(root.zh ? (root.card.jumpLabelZh || "") : (root.card.jumpLabelEn || ""))
                        onClicked: backend.jumpTo(Number(root.card.jumpWorkspace || 0), Number(root.card.jumpSubTab || 0))
                    }
                }

                Item { Layout.fillHeight: true }
            }
            }
        }
    }
}
