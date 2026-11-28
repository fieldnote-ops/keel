import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Keel.Visuals 1.0

Item {
    id: root
    readonly property var trc: backend.trace
    readonly property bool zh: translator.isChinese
    readonly property bool narrow: root.width < 920
    readonly property bool shortPane: root.height < 620

    Flickable {
        id: traceScroll
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: traceRoot.height + (root.narrow ? 24 : 32)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: KeelScrollBar {}

        ColumnLayout {
            id: traceRoot
            x: root.narrow ? 12 : 16
            y: root.narrow ? 12 : 16
            width: traceScroll.width - (root.narrow ? 24 : 32)
            height: (!root.narrow && !root.shortPane)
                    ? Math.max(traceScroll.height - 32, implicitHeight)
                    : implicitHeight
            spacing: 10

            // Responsive Capture Controls & Search Toolbar (2 crisp rows on split-screen!)
            GridLayout {
                Layout.fillWidth: true
                columns: root.narrow ? 1 : 2
                columnSpacing: 8
                rowSpacing: 8

                RowLayout {
                    Layout.fillWidth: root.narrow
                    spacing: 6

                    PillButton {
                        compact: root.narrow
                        enabledButton: !trc.capturing
                        active: true
                        text: qsTr("Instant Kernel Census")
                        onClicked: trc.captureLiveSnapshotFlame()
                    }
                    PillButton {
                        compact: root.narrow
                        enabledButton: !trc.capturing && Boolean(trc.toolsAvailable.perf)
                        text: qsTr("On-CPU 5s (Polkit)")
                        onClicked: trc.captureSystemPrivileged("oncpu", 5)
                    }
                    PillButton {
                        compact: root.narrow
                        enabledButton: !trc.capturing && Boolean(trc.toolsAvailable.bpftrace)
                        text: qsTr("Off-CPU eBPF 5s (Polkit)")
                        onClicked: trc.captureSystemPrivileged("offcpu", 5)
                    }
                    Item { visible: root.narrow; Layout.fillWidth: true }
                    PillButton {
                        visible: root.narrow && flameCanvas.zoomed
                        compact: true
                        text: qsTr("Reset Zoom")
                        onClicked: flameCanvas.resetZoom()
                    }
                    PillButton {
                        visible: root.narrow
                        compact: true
                        subtle: true
                        text: "ⓘ"
                        onClicked: backend.openXray("trace.flame")
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    SearchBox {
                        id: flameSearchBox
                        Layout.fillWidth: true
                        keyHint: ""
                        placeholderText: qsTr("Highlight symbol in flame graph (e.g. epoll, futex, nvme, quickshell)…")
                        onTextEdited: function(q) { flameCanvas.searchQuery = q }
                    }

                    PillButton {
                        visible: !root.narrow && flameCanvas.zoomed
                        text: qsTr("Reset Zoom")
                        onClicked: flameCanvas.resetZoom()
                    }

                    PillButton {
                        visible: !root.narrow
                        compact: true
                        subtle: true
                        text: "ⓘ"
                        onClicked: backend.openXray("trace.flame")
                    }
                }
            }

        // Status & Transparent Command Strip
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: cmdRow.implicitHeight + 14
            radius: Math.min(6, theme.radius)
            color: theme.surface
            border.color: theme.border

            RowLayout {
                id: cmdRow
                anchors.fill: parent
                anchors.margins: 7
                spacing: 12

                Label {
                    Layout.maximumWidth: root.narrow ? Math.round(root.width * 0.54) : -1
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    font.pixelSize: theme.textSize - 1
                    font.bold: true
                    color: trc.capturing ? theme.warn : theme.ok
                    text: root.zh ? trc.statusTextZh : trc.statusText
                }
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignRight
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    font.family: "monospace"
                    font.pixelSize: theme.textSize - 2
                    color: flameCanvas.hoveredName.length > 0 ? theme.accent : theme.muted
                    text: flameCanvas.hoveredName.length > 0
                          ? qsTr("%1 — %2% (%3 samples)")
                                .arg(flameCanvas.hoveredName)
                                .arg(flameCanvas.hoveredPct.toFixed(2))
                                .arg(flameCanvas.hoveredSamples)
                          : trc.previewCommand
                }
            }
        }

        // Interactive Flame Graph with Header Legend (eliminates dead top space)
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 270
            radius: Math.min(8, theme.radius)
            color: theme.surface
            border.color: theme.border
            clip: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 28
                    color: theme.surfaceRaised
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 6

                        Label {
                            visible: !flameCanvas.zoomed
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            font.pixelSize: theme.textSize - 2
                            color: theme.muted
                            text: qsTr("FLAME GRAPH · Double-click frame to zoom · Right-click to reset · X-width = population weight (not time)")
                        }

                        // Interactive zoom breadcrumb trail when zoomed into a subtree
                        Row {
                            visible: flameCanvas.zoomed
                            Layout.fillWidth: true
                            spacing: 4
                            clip: true
                            Repeater {
                                model: flameCanvas.zoomBreadcrumb
                                delegate: Row {
                                    id: flameCrumbRow
                                    required property int index
                                    required property var modelData
                                    spacing: 4
                                    Label {
                                        visible: flameCrumbRow.index > 0
                                        textFormat: Text.PlainText
                                        font.pixelSize: theme.textSize - 2
                                        color: theme.muted
                                        text: "›"
                                    }
                                    Label {
                                        textFormat: Text.PlainText
                                        font.family: "monospace"
                                        font.pixelSize: theme.textSize - 2
                                        font.bold: flameCrumbRow.index === (flameCanvas.zoomBreadcrumb.length - 1)
                                        color: flameCrumbRow.index === (flameCanvas.zoomBreadcrumb.length - 1) ? theme.accent : theme.foreground
                                        text: flameCrumbRow.modelData.name
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                if (flameCrumbRow.index === 0)
                                                    flameCanvas.resetZoom()
                                                else
                                                    flameCanvas.zoomToFrame(flameCrumbRow.modelData.x0, flameCrumbRow.modelData.w, flameCrumbRow.modelData.depth)
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Label {
                            textFormat: Text.PlainText
                            font.features: ({ "tnum": 1 })
                            font.pixelSize: theme.textSize - 2
                            color: theme.accent
                            text: qsTr("%1 frames").arg(trc.frameCount)
                        }
                    }
                }

                FlameGraphItem {
                    id: flameCanvas
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.margins: 6
                    engine: backend.trace
                    bgColor: theme.surface
                    baseColor: theme.light ? "#3f6a8a" : "#35508c"
                    accentColor: theme.warn
                    warnColor: theme.warn
                    okColor: theme.ok
                    textColor: theme.light ? "#ffffff" : "#eef1f8"
                }
            }
        }

        // Responsive Forensics Grid (3-col on wide; 2-col top + full-width boot/coredumps bottom on split!)
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: !root.narrow && !root.shortPane
            columns: root.narrow ? 2 : 3
            columnSpacing: 10
            rowSpacing: 10

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: !root.narrow && !root.shortPane
                Layout.preferredHeight: (root.narrow || root.shortPane) ? 236 : -1
                radius: Math.min(8, theme.radius)
                color: theme.surface
                border.color: theme.border

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6

                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        font.bold: true
                        font.pixelSize: theme.textSize
                        color: theme.foreground
                        text: qsTr("Top Leaf Functions / Wait Channels")
                    }
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: trc.topFunctions
                        ScrollBar.vertical: KeelScrollBar {}
                        delegate: Rectangle {
                            id: leafRow
                            required property var modelData
                            width: ListView.view.width - 10
                            height: 26
                            radius: 3
                            clip: true
                            readonly property bool isHighlighted: flameCanvas.searchQuery.length > 0
                                                                  && flameCanvas.searchQuery === String(modelData.symbol || "")
                            color: isHighlighted ? theme.surfaceRaised : (leafMouse.containsMouse ? theme.surfaceRaised : "transparent")
                            border.width: isHighlighted ? 1 : 0
                            border.color: theme.warn

                            // Precision bottom accent rail (zero mid-word vertical cut!)
                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 2
                                color: theme.surfaceRaised
                                Rectangle {
                                    width: parent.width * Math.min(1.0, Number(leafRow.modelData.pct || 0) / 100.0)
                                    height: parent.height
                                    color: theme.warn
                                    opacity: leafRow.isHighlighted ? 0.95 : 0.72
                                }
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 6
                                Label {
                                    Layout.fillWidth: true
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    font.family: "monospace"
                                    font.pixelSize: theme.textSize - 2
                                    color: theme.foreground
                                    text: modelData.symbol
                                }
                                Label {
                                    textFormat: Text.PlainText
                                    font.features: ({ "tnum": 1 })
                                    font.pixelSize: theme.textSize - 2
                                    font.bold: true
                                    color: theme.accent
                                    text: Number(modelData.pct).toFixed(1) + "%"
                                }
                            }

                            MouseArea {
                                id: leafMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    const sym = String(modelData.symbol || "")
                                    const next = (flameCanvas.searchQuery === sym) ? "" : sym
                                    flameSearchBox.text = next
                                    flameCanvas.searchQuery = next
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: !root.narrow && !root.shortPane
                Layout.preferredHeight: (root.narrow || root.shortPane) ? 236 : -1
                radius: Math.min(8, theme.radius)
                color: theme.surface
                border.color: theme.border

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6

                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        font.bold: true
                        font.pixelSize: theme.textSize
                        color: theme.foreground
                        text: qsTr("Cumulative Wakeup & Switch Leaders")
                    }
                    ListView {
                        id: wakeupList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: trc.wakeups
                        ScrollBar.vertical: KeelScrollBar {}
                        readonly property double maxSw: trc.wakeups.length > 0 ? Math.max(1.0, Number(trc.wakeups[0].switches || 1)) : 1.0
                        delegate: Rectangle {
                            id: wakeRow
                            required property var modelData
                            width: ListView.view.width - 10
                            height: 26
                            radius: 3
                            clip: true
                            color: "transparent"

                            // Precision bottom accent rail (keeps process name 100% crisp!)
                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 2
                                color: theme.surfaceRaised
                                Rectangle {
                                    width: parent.width * Math.min(1.0, Number(wakeRow.modelData.switches || 0) / wakeupList.maxSw)
                                    height: parent.height
                                    color: theme.accent
                                    opacity: 0.72
                                }
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 6
                                Label {
                                    Layout.fillWidth: true
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    font.pixelSize: theme.textSize - 2
                                    color: theme.foreground
                                    text: modelData.comm + " (#" + modelData.pid + ")"
                                }
                                Label {
                                    textFormat: Text.PlainText
                                    font.features: ({ "tnum": 1 })
                                    font.pixelSize: theme.textSize - 2
                                    color: theme.muted
                                    text: Number(modelData.switches).toLocaleString(Qt.locale(), 'f', 0)
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.columnSpan: root.narrow ? 2 : 1
                Layout.fillHeight: !root.narrow && !root.shortPane
                Layout.preferredHeight: (root.narrow || root.shortPane)
                                        ? Math.max(176, 108 + Math.min(4, Math.max(1, trc.crashes.length)) * 32)
                                        : -1
                radius: Math.min(8, theme.radius)
                color: theme.surface
                border.color: theme.border

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6

                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        font.bold: true
                        font.pixelSize: theme.textSize
                        color: theme.foreground
                        text: qsTr("Boot Chain & Coredump Forensics")
                    }

                    // 4-color proportional boot waterfall bar (automatically excludes laptop suspend clock drift)
                    Rectangle {
                        id: bootBar
                        Layout.fillWidth: true
                        Layout.preferredHeight: 7
                        radius: 3
                        color: theme.surfaceRaised
                        clip: true
                        visible: trc.bootStages.length > 0

                        Row {
                            anchors.fill: parent
                            Repeater {
                                model: trc.bootStages
                                delegate: Rectangle {
                                    required property var modelData
                                    width: Boolean(modelData.drifted) ? 0 : (bootBar.width * Number(modelData.ratio || 0))
                                    height: parent.height
                                    color: modelData.stage === "firmware" ? theme.muted
                                         : (modelData.stage === "loader" ? theme.warn
                                         : (modelData.stage === "kernel" ? theme.ok : theme.accent))
                                }
                            }
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        visible: trc.bootStages.length > 0
                        Repeater {
                            model: trc.bootStages
                            delegate: Label {
                                required property var modelData
                                textFormat: Text.PlainText
                                font.features: ({ "tnum": 1 })
                                font.pixelSize: theme.textSize - 2
                                color: Boolean(modelData.drifted) ? theme.muted
                                     : (modelData.stage === "userspace" ? theme.accent : theme.foreground)
                                text: Boolean(modelData.drifted)
                                      ? qsTr("%1: suspend drift").arg(modelData.stage)
                                      : (modelData.stage + ": " + modelData.duration)
                            }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: trc.crashes
                        ScrollBar.vertical: KeelScrollBar {}
                        delegate: RowLayout {
                            required property var modelData
                            width: ListView.view.width - 10
                            height: 28
                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font.pixelSize: theme.textSize - 2
                                color: theme.bad
                                text: modelData.time + " · " + modelData.exe + " (SIG " + modelData.signal + ")"
                            }
                            PillButton {
                                compact: true
                                text: qsTr("Copy CLI")
                                onClicked: backend.copyText(modelData.hintCmd, root.zh)
                            }
                        }
                    }

                    Label {
                        visible: trc.crashes.length === 0
                        textFormat: Text.PlainText
                        font.pixelSize: theme.textSize - 2
                        color: theme.ok
                        text: qsTr("Zero recent systemd-coredump records")
                    }
                }
            }
        }
    }
    }
}
