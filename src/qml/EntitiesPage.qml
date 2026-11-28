import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: root
    readonly property var ent: backend.entities
    readonly property bool narrow: root.width < 920
    property bool inputFocused: false
    property int lens: 0 // 0: Coalitions, 1: Processes, 2: Services
    property var selectedItem: null
    property string pendingSignalKind: "kill"

    function isCriticalEntity(item) {
        if (!item) return false
        const pid = Number(lens === 0 ? item.leadPid : item.pid)
        if (pid <= 1) return true
        const tag = (String(item.title || "") + " " + String(item.comm || "") + " " + String(item.unit || "")).toLowerCase()
        return tag.indexOf("hyprland") >= 0 || tag.indexOf("wayland-wm") >= 0
               || tag.indexOf("quickshell") >= 0 || tag.indexOf("systemd") >= 0
               || tag.indexOf("dbus") >= 0 || tag.indexOf("keel") >= 0
    }

    function focusSearch() {
        searchBox.forceInputFocus()
    }

    function autoLoadSelectedLogs() {
        if (!selectedItem) return
        const u = lens === 2 ? String(selectedItem.name || "") : String(selectedItem.unit || "")
        const isUser = lens === 2 ? Boolean(selectedItem.userScope) : !u.endsWith(".service") || u.indexOf("app-") === 0 || u.indexOf("wayland-wm") === 0
        ent.loadUnitLogs(u, isUser)
    }

    function stepSelection(delta) {
        if (activeList.length === 0) return
        let idx = 0
        if (selectedItem) {
            for (let i = 0; i < activeList.length; ++i) {
                const it = activeList[i]
                if ((lens === 0 && it.id === selectedItem.id)
                    || (lens === 1 && it.pid === selectedItem.pid)
                    || (lens === 2 && it.name === selectedItem.name)) {
                    idx = i
                    break
                }
            }
        }
        const nextIdx = Math.max(0, Math.min(activeList.length - 1, idx + delta))
        selectedItem = activeList[nextIdx]
        entityList.positionViewAtIndex(nextIdx, ListView.Contain)
        autoLoadSelectedLogs()
    }

    Shortcut { sequence: "Down"; enabled: backend.currentWorkspace === 1 && !root.inputFocused; onActivated: root.stepSelection(1) }
    Shortcut { sequence: "J"; enabled: backend.currentWorkspace === 1 && !root.inputFocused; onActivated: root.stepSelection(1) }
    Shortcut { sequence: "Up"; enabled: backend.currentWorkspace === 1 && !root.inputFocused; onActivated: root.stepSelection(-1) }
    Shortcut { sequence: "K"; enabled: backend.currentWorkspace === 1 && !root.inputFocused; onActivated: root.stepSelection(-1) }

    readonly property var activeList: lens === 0 ? ent.coalitions : (lens === 1 ? ent.processes : ent.services)

    onActiveListChanged: {
        if (activeList.length === 0) {
            selectedItem = null
            return
        }
        if (!selectedItem) {
            selectedItem = activeList[0]
            autoLoadSelectedLogs()
            return
        }
        // Keep right-hand inspector live-synced with the latest refreshed metrics for the selected entity
        for (let i = 0; i < activeList.length; ++i) {
            const it = activeList[i]
            if ((lens === 0 && it.id === selectedItem.id)
                || (lens === 1 && it.pid === selectedItem.pid)
                || (lens === 2 && it.name === selectedItem.name)) {
                selectedItem = it
                return
            }
        }
        selectedItem = activeList[0]
        autoLoadSelectedLogs()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.narrow ? 12 : 16
        spacing: 10

        // Responsive Instrument Search & Lens Bar (wraps into 2 crisp rows in split-screen!)
        GridLayout {
            Layout.fillWidth: true
            columns: root.narrow ? 1 : 2
            columnSpacing: 8
            rowSpacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                SearchBox {
                    id: searchBox
                    Layout.fillWidth: true
                    text: ent.filterQuery
                    placeholderText: qsTr("Locate app, PID, :port (e.g. :8080), /mount, or systemd unit…")
                    onTextEdited: function(q) { ent.filterQuery = q }
                }

                PillButton {
                    compact: root.narrow
                    text: qsTr("Pick Window")
                    onClicked: ent.pickActiveWindow()
                }
            }

            RowLayout {
                Layout.fillWidth: root.narrow
                spacing: 6

                Repeater {
                    model: [
                        qsTr("Apps & Coalitions (%1)").arg(ent.coalitions.length),
                        qsTr("Processes (%1)").arg(ent.totalProcessCount),
                        qsTr("Services (%1%2)").arg(ent.services.length).arg(ent.failedUnitCount > 0 ? (" · " + ent.failedUnitCount + "!") : "")
                    ]
                    delegate: PillButton {
                        required property int index
                        required property string modelData
                        compact: root.narrow
                        Layout.fillWidth: root.narrow
                        active: root.lens === index
                        text: modelData
                        onClicked: {
                            root.lens = index
                            root.selectedItem = root.activeList.length > 0 ? root.activeList[0] : null
                            root.autoLoadSelectedLogs()
                        }
                    }
                }

                PillButton {
                    compact: true
                    subtle: true
                    text: "ⓘ"
                    onClicked: backend.openXray("entity.coalition")
                }
            }
        }

        // Responsive Master-Detail Split (side-by-side on wide, vertical stack on 50/50 split!)
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: root.narrow ? 1 : 2
            columnSpacing: 12
            rowSpacing: 10

            // Master List with Column Header Strip
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredWidth: root.narrow ? -1 : 660
                Layout.fillHeight: true
                Layout.preferredHeight: root.narrow ? 420 : -1
                radius: Math.min(8, theme.radius)
                color: theme.surface
                border.color: theme.border
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    // Table Header
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        color: theme.surfaceRaised
                        radius: Math.min(6, theme.radius)

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 10

                            Label {
                                Layout.preferredWidth: 52
                                textFormat: Text.PlainText
                                font.pixelSize: theme.textSize - 2
                                font.bold: true
                                color: theme.muted
                                text: qsTr("SCOPE")
                            }
                            Item {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Label {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                    font.pixelSize: theme.textSize - 2
                                    font.bold: true
                                    color: ent.sortBy === "name" ? theme.accent : theme.muted
                                    text: qsTr("ENTITY · CGROUP SLICE · PORTS")
                                          + (ent.sortBy === "name" ? (ent.sortAsc ? " ▲" : " ▼") : "")
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: ent.toggleSort("name")
                                }
                            }
                            Item {
                                Layout.preferredWidth: 66
                                Layout.fillHeight: true
                                Label {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.right: parent.right
                                    textFormat: Text.PlainText
                                    font.pixelSize: theme.textSize - 2
                                    font.bold: true
                                    color: ent.sortBy === "cpu" ? theme.accent : theme.muted
                                    text: "CPU" + (ent.sortBy === "cpu" ? (ent.sortAsc ? " ▲" : " ▼") : "")
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: ent.toggleSort("cpu")
                                }
                            }
                            Item {
                                Layout.preferredWidth: 86
                                Layout.fillHeight: true
                                Label {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.right: parent.right
                                    textFormat: Text.PlainText
                                    font.pixelSize: theme.textSize - 2
                                    font.bold: true
                                    color: ent.sortBy === "pss" ? theme.accent : theme.muted
                                    text: "PSS RAM" + (ent.sortBy === "pss" ? (ent.sortAsc ? " ▲" : " ▼") : "")
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: ent.toggleSort("pss")
                                }
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.border }

                    ListView {
                        id: entityList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.margins: 6
                        clip: true
                        spacing: 2
                        model: root.activeList
                        ScrollBar.vertical: KeelScrollBar {}

                        delegate: Rectangle {
                            required property int index
                            required property var modelData
                            width: ListView.view.width - 10
                            height: 44
                            radius: Math.min(4, theme.radius)
                            readonly property bool isSel: root.selectedItem && (
                                (root.lens === 0 && root.selectedItem.id === modelData.id) ||
                                (root.lens === 1 && root.selectedItem.pid === modelData.pid) ||
                                (root.lens === 2 && root.selectedItem.name === modelData.name)
                            )
                            color: isSel ? (theme.colors.selection || theme.surfaceRaised)
                                         : (rowMouse.containsMouse ? theme.surfaceRaised : "transparent")

                            // Crisp 3px left accent spine on selected entity
                            Rectangle {
                                visible: parent.isSel
                                anchors.left: parent.left
                                anchors.top: parent.top
                                anchors.bottom: parent.bottom
                                anchors.topMargin: 6
                                anchors.bottomMargin: 6
                                width: 3
                                radius: 1.5
                                color: theme.accent
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                spacing: 10

                                Rectangle {
                                    Layout.preferredWidth: 52
                                    Layout.preferredHeight: 22
                                    radius: 3
                                    color: {
                                        if (root.lens === 2 && modelData.activeState === "failed") return theme.bad
                                        if (root.lens === 0 && modelData.frozen) return theme.warn
                                        return theme.background
                                    }
                                    border.color: theme.border
                                    Label {
                                        anchors.centerIn: parent
                                        textFormat: Text.PlainText
                                        font.pixelSize: theme.textSize - 2
                                        font.bold: true
                                        color: (root.lens === 2 && modelData.activeState === "failed")
                                               ? (theme.light ? "#faf7f0" : "#11131a")
                                               : theme.muted
                                        text: {
                                            if (root.lens === 0) return modelData.frozen ? "STOP" : (modelData.procCount + "×")
                                            if (root.lens === 1) return modelData.coreTier + "·" + modelData.state
                                            return modelData.scopeLabel
                                        }
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1
                                    Label {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.pixelSize: theme.textSize
                                        font.bold: true
                                        color: theme.foreground
                                        text: root.lens === 0 ? modelData.title : (root.lens === 1 ? (modelData.comm + "  #" + modelData.pid) : modelData.name)
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.family: "monospace"
                                        font.pixelSize: theme.textSize - 2
                                        color: theme.muted
                                        text: {
                                            if (root.lens === 0) {
                                                let parts = [String(modelData.unitDisplay || modelData.unit || "")]
                                                if (modelData.workspacesText) parts.push(modelData.workspacesText)
                                                if (modelData.portsText) parts.push(modelData.portsText)
                                                return parts.join(" · ")
                                            }
                                            if (root.lens === 1) return (modelData.portsText ? ("[" + modelData.portsText + "] ") : "") + modelData.cmdline
                                            return modelData.activeState + " (" + modelData.subState + ") · " + modelData.description
                                        }
                                    }
                                }

                                Label {
                                    Layout.preferredWidth: 62
                                    horizontalAlignment: Text.AlignRight
                                    textFormat: Text.PlainText
                                    font.features: ({ "tnum": 1 })
                                    font.pixelSize: theme.textSize - 1
                                    color: (modelData.cpuPct || 0) >= 25.0 ? theme.accent : theme.foreground
                                    text: Number(modelData.cpuPct || 0).toFixed(1) + "%"
                                }

                                Label {
                                    Layout.preferredWidth: 82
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
                                id: rowMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.selectedItem = modelData
                                    root.autoLoadSelectedLogs()
                                }
                            }
                        }
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: root.activeList.length === 0
                    textFormat: Text.PlainText
                    text: qsTr("No matching entities for current filter")
                    color: theme.muted
                }
            }

            // Right / Bottom Inspector & Tactile Action Keys
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredWidth: root.narrow ? -1 : 380
                Layout.fillHeight: true
                Layout.preferredHeight: root.narrow ? 300 : -1
                radius: Math.min(8, theme.radius)
                color: theme.surface
                border.color: theme.border
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10
                    visible: root.selectedItem !== null

                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pixelSize: theme.textSize + 2
                        font.bold: true
                        color: theme.foreground
                        text: !root.selectedItem ? "" : (root.lens === 0 ? String(root.selectedItem.title || "") : (root.lens === 1 ? String(root.selectedItem.comm || "") : String(root.selectedItem.name || "")))
                    }

                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        wrapMode: Text.WrapAnywhere
                        font.family: "monospace"
                        font.pixelSize: theme.textSize - 2
                        color: theme.muted
                        text: !root.selectedItem ? "" : (
                            root.lens === 0 ? (String(root.selectedItem.unitDisplay || root.selectedItem.unit || "") + " · PID " + root.selectedItem.leadPid)
                            : (root.lens === 1 ? String(root.selectedItem.cmdline || "") : String(root.selectedItem.description || ""))
                        )
                    }

                    // Compact 3-cell Inspector Telemetry Strip
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        visible: root.selectedItem !== null

                        Repeater {
                            model: root.selectedItem ? [
                                {
                                    k: "CPU",
                                    v: Number(root.selectedItem.cpuPct || 0).toFixed(1) + "%"
                                },
                                {
                                    k: "PSS RAM",
                                    v: Number(root.selectedItem.pssMiB || 0) >= 1024
                                       ? (Number(root.selectedItem.pssMiB) / 1024.0).toFixed(2) + " GiB"
                                       : Number(root.selectedItem.pssMiB || 0).toFixed(0) + " MiB"
                                },
                                {
                                    k: root.lens === 2 ? qsTr("STATE") : qsTr("THREADS"),
                                    v: root.lens === 2
                                       ? String(root.selectedItem.subState || root.selectedItem.activeState || "—")
                                       : (root.lens === 0
                                          ? (String(root.selectedItem.procCount || 1) + "p / " + String(root.selectedItem.threadCount || 1) + "t")
                                          : (String(root.selectedItem.threads || 1) + "t · " + String(root.selectedItem.coreTier || "")))
                                }
                            ] : []
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 40
                                radius: Math.min(5, theme.radius)
                                color: theme.background
                                border.color: theme.border
                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    anchors.topMargin: 5
                                    anchors.bottomMargin: 5
                                    spacing: 1
                                    Label {
                                        textFormat: Text.PlainText
                                        font.pixelSize: theme.textSize - 3
                                        font.bold: true
                                        color: theme.muted
                                        text: modelData.k
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                        textFormat: Text.PlainText
                                        font.features: ({ "tnum": 1 })
                                        font.pixelSize: theme.textSize - 1
                                        font.bold: true
                                        color: theme.foreground
                                        text: modelData.v
                                    }
                                }
                            }
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        visible: root.lens !== 2 && root.selectedItem !== null

                        readonly property int targetPid: root.selectedItem ? Number(root.lens === 0 ? root.selectedItem.leadPid : root.selectedItem.pid) : 0

                        PillButton {
                            compact: true
                            visible: root.selectedItem && (Number(root.selectedItem.winCount || 0) > 0 || Number(root.selectedItem.workspace || 0) > 0)
                            text: qsTr("Focus Window")
                            onClicked: ent.focusHyprlandWindow(parent.targetPid)
                        }
                        PillButton {
                            compact: true
                            text: qsTr("Profile PID [3]")
                            onClicked: {
                                backend.currentWorkspace = 2
                                backend.trace.capturePerfPid(parent.targetPid, 5)
                            }
                        }
                        PillButton {
                            compact: true
                            text: qsTr("Freeze (SIGSTOP)")
                            onClicked: ent.sendProcessSignal(parent.targetPid, "freeze")
                        }
                        PillButton {
                            compact: true
                            text: qsTr("Resume (SIGCONT)")
                            onClicked: ent.sendProcessSignal(parent.targetPid, "resume")
                        }
                        PillButton {
                            compact: true
                            text: qsTr("Stop (SIGTERM)")
                            onClicked: {
                                if (root.isCriticalEntity(root.selectedItem)) {
                                    root.pendingSignalKind = "term"
                                    killConfirm.open()
                                } else {
                                    ent.sendProcessSignal(parent.targetPid, "term")
                                }
                            }
                        }
                        PillButton {
                            compact: true
                            danger: true
                            text: qsTr("Force Kill")
                            onClicked: {
                                root.pendingSignalKind = "kill"
                                killConfirm.open()
                            }
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        visible: root.lens === 2 && root.selectedItem !== null && Boolean(root.selectedItem.userScope)

                        PillButton {
                            compact: true
                            text: qsTr("Restart Unit")
                            onClicked: ent.controlUserService(root.selectedItem.name, "restart")
                        }
                        PillButton {
                            compact: true
                            text: qsTr("Stop Unit")
                            onClicked: ent.controlUserService(root.selectedItem.name, "stop")
                        }
                        PillButton {
                            compact: true
                            text: qsTr("Start Unit")
                            onClicked: ent.controlUserService(root.selectedItem.name, "start")
                        }
                    }

                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.border }

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: qsTr("Live sd-journal Tail")
                            font.pixelSize: theme.textSize - 1
                            font.bold: true
                            color: theme.muted
                        }
                        PillButton {
                            compact: true
                            subtle: true
                            text: qsTr("Refresh")
                            onClicked: root.autoLoadSelectedLogs()
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: Math.min(5, theme.radius)
                        color: theme.background
                        border.color: theme.border

                        ListView {
                            anchors.fill: parent
                            anchors.margins: 8
                            clip: true
                            spacing: 4
                            model: ent.selectedLogs
                            ScrollBar.vertical: KeelScrollBar {}
                            delegate: Rectangle {
                                id: logItem
                                required property var modelData
                                width: ListView.view.width
                                implicitHeight: logRow.implicitHeight + 4
                                radius: 3
                                color: logMouse.containsMouse ? theme.surfaceRaised : "transparent"

                                readonly property string msgUpper: String(modelData.message || "").toUpperCase()
                                readonly property bool isErr: msgUpper.indexOf("ERROR") >= 0 || msgUpper.indexOf("ERR ") >= 0
                                                              || msgUpper.indexOf("CRIT") >= 0 || msgUpper.indexOf("FATAL") >= 0
                                                              || msgUpper.indexOf("FAILED") >= 0
                                readonly property bool isWarn: !isErr && (msgUpper.indexOf("WARN") >= 0)

                                RowLayout {
                                    id: logRow
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.leftMargin: 3
                                    anchors.rightMargin: 3
                                    spacing: 6
                                    Label {
                                        Layout.alignment: Qt.AlignTop
                                        textFormat: Text.PlainText
                                        font.family: "monospace"
                                        font.features: ({ "tnum": 1 })
                                        font.pixelSize: theme.textSize - 2
                                        color: logItem.isErr ? theme.bad : (logItem.isWarn ? theme.warn : theme.accent)
                                        text: logItem.modelData.time
                                    }
                                    Label {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        wrapMode: Text.Wrap
                                        font.family: "monospace"
                                        font.pixelSize: theme.textSize - 2
                                        color: logItem.isErr ? theme.bad : (logItem.isWarn ? theme.warn : theme.foreground)
                                        text: logItem.modelData.message
                                    }
                                }

                                MouseArea {
                                    id: logMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.copyText("[" + logItem.modelData.time + "] " + logItem.modelData.message, translator.isChinese)
                                }
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            visible: ent.selectedLogs.length === 0
                            textFormat: Text.PlainText
                            font.pixelSize: theme.textSize - 2
                            color: theme.muted
                            text: qsTr("No journal entries recorded for this scope")
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: killConfirm
        anchors.centerIn: Overlay.overlay
        modal: true
        width: Math.min(420, Math.max(320, root.width - 48))
        padding: 16
        background: Rectangle {
            color: theme.surfaceRaised
            border.color: theme.bad
            border.width: 1
            radius: Math.max(4, theme.radius)
        }
        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, 0.52)
        }
        contentItem: ColumnLayout {
            spacing: 10
            Label {
                textFormat: Text.PlainText
                font.pixelSize: theme.textSize + 1
                font.weight: Font.Bold
                color: theme.bad
                text: root.pendingSignalKind === "term" ? qsTr("Confirm SIGTERM on Session Component") : qsTr("Confirm SIGKILL")
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: tgtLbl.implicitHeight + 12
                radius: 4
                color: theme.background
                border.color: theme.border
                Label {
                    id: tgtLbl
                    anchors.fill: parent
                    anchors.margins: 6
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: "monospace"
                    font.pixelSize: theme.textSize - 2
                    color: theme.foreground
                    text: root.selectedItem
                          ? ((root.lens === 0 ? String(root.selectedItem.title || "") : String(root.selectedItem.comm || ""))
                             + " · PID " + String(root.lens === 0 ? root.selectedItem.leadPid : root.selectedItem.pid))
                          : ""
                }
            }
            Label {
                visible: root.isCriticalEntity(root.selectedItem)
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                font.pixelSize: theme.textSize - 2
                font.bold: true
                color: theme.warn
                text: qsTr("Warning: This target is part of your active Wayland / desktop session. Terminating it may close all open windows.")
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                font.pixelSize: theme.textSize - 1
                lineHeight: 1.25
                text: root.pendingSignalKind === "term"
                      ? qsTr("Send graceful SIGTERM (15) to this core session process?")
                      : qsTr("Send immediate SIGKILL (9)? Unsaved state in the target process will be lost.")
                color: theme.foreground
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                PillButton {
                    subtle: true
                    text: qsTr("Cancel")
                    onClicked: killConfirm.close()
                }
                PillButton {
                    danger: true
                    text: root.pendingSignalKind === "term" ? qsTr("Send SIGTERM") : qsTr("Send SIGKILL")
                    onClicked: {
                        if (root.selectedItem) {
                            const pid = Number(root.lens === 0 ? root.selectedItem.leadPid : root.selectedItem.pid)
                            ent.sendProcessSignal(pid, root.pendingSignalKind)
                        }
                        killConfirm.close()
                    }
                }
            }
        }
    }
}
