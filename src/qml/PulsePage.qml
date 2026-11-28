import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Keel.Visuals 1.0

Item {
    id: root
    readonly property var sys: backend.sys
    readonly property bool zh: translator.isChinese
    readonly property bool narrow: root.width < 880
    readonly property bool shortPane: root.height < 620

    Flickable {
        id: pulseScroll
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: pulseRoot.height + (root.narrow ? 24 : 32)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: KeelScrollBar {}

        ColumnLayout {
            id: pulseRoot
            x: root.narrow ? 12 : 16
            y: root.narrow ? 12 : 16
            width: pulseScroll.width - (root.narrow ? 24 : 32)
            height: (!root.narrow && !root.shortPane)
                    ? Math.max(pulseScroll.height - 32, implicitHeight)
                    : implicitHeight
            spacing: 12

            // 1. Exception-First Verdict Hero Strip
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: heroRow.implicitHeight + 20
                radius: Math.min(8, theme.radius)
                color: theme.surface
                border.color: sys.level === "action" ? theme.bad : (sys.level === "watch" ? theme.warn : theme.border)
                border.width: sys.level === "nominal" ? 1 : 2

                RowLayout {
                    id: heroRow
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 10

                    Rectangle {
                        Layout.preferredWidth: statusTag.implicitWidth + 16
                        Layout.preferredHeight: 26
                        radius: Math.min(4, theme.radius)
                        color: sys.level === "action" ? theme.bad : (sys.level === "watch" ? theme.warn : theme.ok)

                        Label {
                            id: statusTag
                            anchors.centerIn: parent
                            textFormat: Text.PlainText
                            text: sys.level === "action" ? qsTr("ACTION") : (sys.level === "watch" ? qsTr("WATCH") : qsTr("NOMINAL"))
                            font.pixelSize: theme.textSize - 1
                            font.bold: true
                            color: theme.light ? "#faf7f0" : "#11131a"
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            text: root.zh ? sys.headlineZh : sys.headlineEn
                            font.pixelSize: root.narrow ? (theme.textSize + 1) : (theme.textSize + 2)
                            font.bold: true
                            font.features: ({ "tnum": 1 })
                            color: theme.foreground
                        }
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            text: root.zh ? sys.detailZh : sys.detailEn
                            font.pixelSize: theme.textSize - 1
                            font.features: ({ "tnum": 1 })
                            color: theme.muted
                        }
                    }

                    PillButton {
                        compact: root.narrow
                        visible: sys.level !== "nominal"
                        active: true
                        text: qsTr("Inspect Culprit")
                        onClicked: backend.currentWorkspace = sys.suggestedWorkspace
                    }

                    PillButton {
                        compact: root.narrow
                        text: qsTr("Why PSI? [I]")
                        onClicked: backend.openXray("pulse.psi")
                    }
                }
            }

            // 2. Responsive Metrology Grid (2 cols on fullscreen, 1 full-width col on Hyprland split tiles!)
            GridLayout {
                Layout.fillWidth: true
                Layout.fillHeight: !root.narrow && !root.shortPane
                columns: root.narrow ? 1 : 2
                columnSpacing: 12
                rowSpacing: 12

                // Left / Top Card: Hybrid CPU Per-Thread Signal Field + PSI Bars
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: root.narrow ? -1 : 540
                    Layout.fillHeight: !root.narrow && !root.shortPane
                    Layout.preferredHeight: (root.narrow || root.shortPane) ? 330 : -1
                    implicitHeight: 330
                    radius: Math.min(8, theme.radius)
                    color: theme.surface
                    border.color: theme.border
                    border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            text: qsTr("Compute Field")
                            font.pixelSize: theme.textSize + 1
                            font.bold: true
                            color: theme.foreground
                        }

                        Label {
                            textFormat: Text.PlainText
                            font.features: ({ "tnum": 1 })
                            font.pixelSize: theme.textSize - 1
                            font.bold: true
                            color: theme.accent
                            text: qsTr("%1% · %2 GHz · Load %3/%4")
                                      .arg(sys.cpuBusyPct.toFixed(0))
                                      .arg(sys.maxFreqGHz.toFixed(2))
                                      .arg(sys.load1.toFixed(2))
                                      .arg(sys.logicalCores)
                        }

                        PillButton {
                            compact: true
                            subtle: true
                            text: "ⓘ"
                            onClicked: backend.openXray("pulse.cpu")
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        Layout.topMargin: -4
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        text: sys.cpuModel.replace(/\(R\)|\(TM\)/g, "") + " · " + sys.topologySummary
                        font.pixelSize: theme.textSize - 2
                        color: theme.muted
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: sys.hasHybridCores
                        spacing: 14

                        Label {
                            textFormat: Text.PlainText
                            font.features: ({ "tnum": 1 })
                            font.pixelSize: theme.textSize - 1
                            color: theme.accent
                            text: qsTr("P-Cores: %1%").arg(sys.pCoreBusyPct.toFixed(1))
                        }
                        Label {
                            textFormat: Text.PlainText
                            font.features: ({ "tnum": 1 })
                            font.pixelSize: theme.textSize - 1
                            color: theme.colors.cyan || theme.foreground
                            text: qsTr("E-Cores: %1%").arg(sys.eCoreBusyPct.toFixed(1))
                        }
                        Label {
                            visible: sys.hasLpeCores
                            textFormat: Text.PlainText
                            font.features: ({ "tnum": 1 })
                            font.pixelSize: theme.textSize - 1
                            color: theme.muted
                            text: qsTr("LP-E Island: %1%").arg(sys.lpeCoreBusyPct.toFixed(1))
                        }
                    }

                    SignalFieldItem {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        series: sys.threadSeries
                        accentColor: theme.accent
                        secondaryColor: theme.colors.cyan || theme.ok
                        mutedColor: theme.muted
                        gridColor: theme.border
                        textColor: theme.foreground
                    }

                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.border }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        Repeater {
                            model: [
                                { label: qsTr("CPU Stall"), val: sys.psiCpuSome10, warnAt: 15.0 },
                                { label: qsTr("Mem Stall"), val: sys.psiMemFull10, warnAt: 5.0 },
                                { label: qsTr("I/O Stall"), val: sys.psiIoFull10, warnAt: 8.0 }
                            ]
                            delegate: ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 4

                                RowLayout {
                                    Layout.fillWidth: true
                                    Label {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        text: modelData.label
                                        font.pixelSize: theme.textSize - 2
                                        color: theme.muted
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        textFormat: Text.PlainText
                                        font.features: ({ "tnum": 1 })
                                        font.pixelSize: theme.textSize - 1
                                        font.bold: true
                                        color: modelData.val >= modelData.warnAt ? theme.warn : theme.foreground
                                        text: modelData.val.toFixed(1) + "%"
                                    }
                                }
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 5
                                    radius: 2
                                    color: theme.surfaceRaised
                                    Rectangle {
                                        width: parent.width * Math.min(1.0, modelData.val / 35.0)
                                        height: parent.height
                                        radius: 2
                                        color: modelData.val >= modelData.warnAt ? theme.warn : theme.ok
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Right / Bottom Column: Memory Anatomy + Storage/Network/Session + Top Coalitions
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: root.narrow ? -1 : 460
                Layout.fillHeight: !root.narrow && !root.shortPane
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: memCol.implicitHeight + 28
                    radius: Math.min(8, theme.radius)
                    color: theme.surface
                    border.color: theme.border
                    border.width: 1

                    ColumnLayout {
                        id: memCol
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                text: qsTr("Memory Anatomy")
                                font.pixelSize: theme.textSize + 1
                                font.bold: true
                                color: theme.foreground
                            }
                            Label {
                                textFormat: Text.PlainText
                                font.features: ({ "tnum": 1 })
                                font.pixelSize: theme.textSize
                                font.bold: true
                                color: theme.ok
                                text: qsTr("%1 / %2 GiB Avail").arg(sys.memAvailGiB.toFixed(1)).arg(sys.memTotalGiB.toFixed(1))
                            }
                            PillButton {
                                compact: true
                                subtle: true
                                text: "ⓘ"
                                onClicked: backend.openXray("pulse.mem")
                            }
                        }

                        Rectangle {
                            id: memBar
                            Layout.fillWidth: true
                            Layout.preferredHeight: 16
                            radius: Math.min(4, theme.radius)
                            color: theme.surfaceRaised
                            clip: true

                            readonly property double tot: Math.max(0.1, sys.memTotalGiB)

                            Row {
                                anchors.fill: parent
                                Rectangle { width: memBar.width * (sys.memAnonGiB / memBar.tot); height: parent.height; color: theme.accent }
                                Rectangle { width: memBar.width * (sys.memZswapGiB / memBar.tot); height: parent.height; color: theme.colors.magenta || "#bb9af7" }
                                Rectangle { width: memBar.width * (sys.memSlabGiB / memBar.tot); height: parent.height; color: theme.warn }
                                Rectangle { width: memBar.width * (sys.memPageCacheGiB / memBar.tot); height: parent.height; color: theme.ok; opacity: 0.72 }
                            }
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            rowSpacing: 6
                            columnSpacing: 14

                            Repeater {
                                model: [
                                    { k: qsTr("Anon App"), v: sys.memAnonGiB.toFixed(2) + " GiB", c: theme.accent },
                                    { k: qsTr("Page Cache"), v: sys.memPageCacheGiB.toFixed(2) + " GiB", c: theme.ok },
                                    { k: qsTr("Kernel Slab"), v: sys.memSlabGiB.toFixed(2) + " GiB", c: theme.warn },
                                    { k: qsTr("Swap / Zram"), v: sys.swapUsedGiB.toFixed(2) + " / " + sys.swapTotalGiB.toFixed(0) + " GiB", c: theme.muted }
                                ]
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Rectangle { Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 2; color: modelData.c }
                                    Label {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        text: modelData.k
                                        font.pixelSize: theme.textSize - 1
                                        color: theme.muted
                                    }
                                    Label {
                                        textFormat: Text.PlainText
                                        font.features: ({ "tnum": 1 })
                                        font.pixelSize: theme.textSize - 1
                                        font.bold: true
                                        text: modelData.v
                                        color: theme.foreground
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: !root.narrow && !root.shortPane
                    implicitHeight: storageCol.implicitHeight + 28
                    radius: Math.min(8, theme.radius)
                    color: theme.surface
                    border.color: theme.border
                    border.width: 1

                    ColumnLayout {
                        id: storageCol
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 10

                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: qsTr("Storage · Network · Session")
                            font.pixelSize: theme.textSize + 1
                            font.bold: true
                            color: theme.foreground
                        }

                        Repeater {
                            model: [
                                {
                                    k: qsTr("Block I/O"),
                                    v: "R " + sys.diskReadMBs.toFixed(1) + " · W " + sys.diskWriteMBs.toFixed(1) + " MB/s"
                                },
                                {
                                    k: qsTr("Root (%1)").arg(sys.rootFsType),
                                    v: qsTr("%1 GiB free / %2 GiB").arg(sys.rootFreeGiB.toFixed(1)).arg(sys.rootTotalGiB.toFixed(0))
                                },
                                {
                                    k: qsTr("Network"),
                                    v: "↓ " + sys.netRxMBs.toFixed(2) + " · ↑ " + sys.netTxMBs.toFixed(2) + " MB/s"
                                       + (sys.activeTunnel.length > 0 ? (" [" + sys.activeTunnel + "]") : "")
                                },
                                {
                                    k: qsTr("Thermals"),
                                    v: (sys.hasBattery ? ((root.zh ? sys.powerBriefZh : sys.powerBriefEn) + " · ") : "")
                                       + "CPU " + sys.cpuTempC.toFixed(0) + "°C · NVMe " + sys.nvmeTempC.toFixed(0) + "°C"
                                },
                                {
                                    k: qsTr("Cooling & Stack"),
                                    v: (sys.fanRpm > 0 ? (sys.fanRpm + " RPM · ") : "") + sys.desktopPosture
                                }
                            ]
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 8
                                Label {
                                    Layout.preferredWidth: 108
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    text: modelData.k
                                    font.pixelSize: theme.textSize - 1
                                    color: theme.muted
                                }
                                Label {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignRight
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                    font.features: ({ "tnum": 1 })
                                    font.pixelSize: theme.textSize - 1
                                    text: modelData.v
                                    color: theme.foreground
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            Layout.topMargin: 4
                            Layout.bottomMargin: 2
                            color: theme.border
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                font.pixelSize: theme.textSize - 1
                                font.bold: true
                                color: theme.foreground
                                text: qsTr("Top Active Coalitions")
                            }
                            PillButton {
                                compact: true
                                subtle: true
                                text: qsTr("All [2] →")
                                onClicked: backend.currentWorkspace = 1
                            }
                        }

                        Repeater {
                            model: backend.entities.coalitions.slice(0, 4)
                            delegate: Rectangle {
                                id: coalCard
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 34
                                radius: Math.min(5, theme.radius)
                                color: coalMouse.containsMouse ? theme.surfaceRaised : theme.background
                                border.color: coalMouse.containsMouse ? theme.accent : theme.border
                                clip: true

                                readonly property double maxPss: Math.max(256.0, Number(backend.entities.coalitions.length > 0 ? backend.entities.coalitions[0].pssMiB : 512.0))

                                // Precision bottom accent rail (zero mid-digit contrast cut!)
                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: 2.5
                                    color: theme.surfaceRaised
                                    Rectangle {
                                        width: parent.width * Math.min(1.0, Number(coalCard.modelData.pssMiB || 0) / coalCard.maxPss)
                                        height: parent.height
                                        color: theme.accent
                                        opacity: 0.78
                                    }
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    spacing: 8

                                    Rectangle {
                                        Layout.preferredWidth: 32
                                        Layout.preferredHeight: 18
                                        radius: 3
                                        color: theme.surface
                                        border.color: theme.border
                                        Label {
                                            anchors.centerIn: parent
                                            textFormat: Text.PlainText
                                            font.features: ({ "tnum": 1 })
                                            font.pixelSize: theme.textSize - 3
                                            font.bold: true
                                            color: theme.muted
                                            text: modelData.procCount + "×"
                                        }
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.pixelSize: theme.textSize - 1
                                        font.bold: true
                                        color: theme.foreground
                                        text: String(modelData.title || "")
                                    }

                                    Label {
                                        textFormat: Text.PlainText
                                        font.features: ({ "tnum": 1 })
                                        font.pixelSize: theme.textSize - 2
                                        color: Number(modelData.cpuPct || 0) >= 25.0 ? theme.accent : theme.muted
                                        text: Number(modelData.cpuPct || 0).toFixed(1) + "%"
                                    }

                                    Label {
                                        Layout.preferredWidth: 64
                                        horizontalAlignment: Text.AlignRight
                                        textFormat: Text.PlainText
                                        font.features: ({ "tnum": 1 })
                                        font.pixelSize: theme.textSize - 1
                                        font.bold: true
                                        color: theme.foreground
                                        text: Number(modelData.pssMiB || 0) >= 1024
                                              ? (Number(modelData.pssMiB) / 1024.0).toFixed(2) + " GiB"
                                              : Number(modelData.pssMiB || 0).toFixed(0) + " MiB"
                                    }
                                }

                                MouseArea {
                                    id: coalMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.focusEntity(String(modelData.title || ""))
                                }
                            }
                        }

                        Item { Layout.fillHeight: !root.narrow && !root.shortPane }
                    }
                }
            }
        }
    }
    }
}
