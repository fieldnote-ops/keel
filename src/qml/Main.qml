import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1220
    height: 800
    minimumWidth: 520
    minimumHeight: 420
    visible: true
    title: qsTr("Keel · System Steward")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool ultraCompact: win.width < 600
    readonly property bool compactWidth: win.width < 980
    readonly property bool overlayXray: win.width < 1040
    readonly property bool textInputFocused: win.activeFocusItem && (
        win.activeFocusItem.toString().indexOf("TextInput") >= 0 ||
        win.activeFocusItem.toString().indexOf("TextField") >= 0
    )

    onActiveChanged: backend.windowActive = win.active

    Shortcut { sequence: "1"; enabled: !win.textInputFocused; onActivated: backend.currentWorkspace = 0 }
    Shortcut { sequence: "2"; enabled: !win.textInputFocused; onActivated: backend.currentWorkspace = 1 }
    Shortcut { sequence: "3"; enabled: !win.textInputFocused; onActivated: backend.currentWorkspace = 2 }
    Shortcut { sequence: "4"; enabled: !win.textInputFocused; onActivated: backend.currentWorkspace = 3 }
    Shortcut { sequence: "5"; enabled: !win.textInputFocused; onActivated: backend.currentWorkspace = 4 }
    Shortcut { sequence: "6"; enabled: !win.textInputFocused; onActivated: backend.currentWorkspace = 5 }
    Shortcut {
        sequence: "/"
        enabled: !win.textInputFocused
        onActivated: {
            backend.currentWorkspace = 1
            entitiesPage.focusSearch()
        }
    }
    Shortcut {
        sequence: "Ctrl+K"
        onActivated: {
            backend.currentWorkspace = 1
            entitiesPage.focusSearch()
        }
    }
    Shortcut {
        sequence: "Ctrl+F"
        onActivated: {
            backend.currentWorkspace = 1
            entitiesPage.focusSearch()
        }
    }
    Shortcut { sequence: "I"; enabled: !win.textInputFocused; onActivated: backend.xrayOpen = !backend.xrayOpen }
    Shortcut { sequence: "Y"; enabled: !win.textInputFocused; onActivated: backend.copyText(String(backend.atlas.activeCard.cli || ""), translator.isChinese) }
    Shortcut { sequence: "R"; enabled: !win.textInputFocused; onActivated: backend.forceRefreshCurrent() }
    Shortcut { sequence: "Space"; enabled: !win.textInputFocused; onActivated: backend.paused = !backend.paused }
    Shortcut { sequence: "Ctrl+L"; onActivated: translator.cycleLanguage() }
    Shortcut { sequence: "?"; enabled: !win.textInputFocused; onActivated: shortcutsPopup.opened ? shortcutsPopup.close() : shortcutsPopup.open() }
    Shortcut { sequence: "F1"; onActivated: shortcutsPopup.opened ? shortcutsPopup.close() : shortcutsPopup.open() }
    Shortcut {
        sequence: "Escape"
        enabled: !win.textInputFocused
        onActivated: {
            if (shortcutsPopup.opened) shortcutsPopup.close()
            else if (backend.xrayOpen) backend.xrayOpen = false
        }
    }
    Shortcut { sequence: "Q"; enabled: !win.textInputFocused && !shortcutsPopup.opened; onActivated: Qt.quit() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Top Precision Instrument Rail (responsive for fullscreen & Hyprland 50/50 split tiles!)
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: win.compactWidth ? 44 : 48
                color: theme.surface
                border.color: theme.border
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: win.compactWidth ? 10 : 16
                    anchors.rightMargin: win.compactWidth ? 10 : 16
                    spacing: win.compactWidth ? 4 : 6

                    // Geometric 3-spine Keel brand mark
                    Row {
                        spacing: 2
                        Layout.alignment: Qt.AlignVCenter
                        Layout.rightMargin: win.compactWidth ? 2 : 4
                        Rectangle { width: 2.5; height: 11; y: 3; radius: 1; color: theme.muted }
                        Rectangle { width: 3; height: 17; radius: 1.5; color: theme.accent }
                        Rectangle { width: 2.5; height: 11; y: 3; radius: 1; color: theme.ok }
                    }

                    Label {
                        visible: !win.compactWidth
                        textFormat: Text.PlainText
                        text: qsTr("KEEL · 龙骨")
                        font.pixelSize: theme.textSize + 1
                        font.bold: true
                        color: theme.foreground
                    }

                    Rectangle {
                        visible: !win.compactWidth
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: 18
                        color: theme.border
                        Layout.leftMargin: 4
                        Layout.rightMargin: 4
                    }

                    Repeater {
                        model: win.ultraCompact ? [
                            "1", "2", "3", "4", "5", "6"
                        ] : (win.compactWidth ? [
                            qsTr("1 Pulse"),
                            qsTr("2 Find"),
                            qsTr("3 Trace"),
                            qsTr("4 HW"),
                            qsTr("5 Clean"),
                            qsTr("6 Atlas")
                        ] : [
                            qsTr("1 · Pulse"),
                            qsTr("2 · Entities"),
                            qsTr("3 · Trace"),
                            qsTr("4 · Silicon & Bus"),
                            qsTr("5 · Reclaim"),
                            qsTr("6 · Atlas")
                        ])
                        delegate: Item {
                            required property int index
                            required property string modelData
                            implicitWidth: wsBtn.implicitWidth
                            implicitHeight: wsBtn.implicitHeight

                            PillButton {
                                id: wsBtn
                                compact: win.compactWidth
                                subtle: backend.currentWorkspace !== index
                                active: backend.currentWorkspace === index
                                text: modelData
                                onClicked: backend.currentWorkspace = index
                            }

                            Rectangle {
                                visible: (index === 0 && backend.sys.level !== "nominal")
                                         || (index === 3 && backend.hardware.peripheralAlertCount > 0)
                                width: 6
                                height: 6
                                radius: 3
                                anchors.top: parent.top
                                anchors.right: parent.right
                                anchors.topMargin: 2
                                anchors.rightMargin: 2
                                color: (index === 0 && backend.sys.level === "action") ? theme.bad : theme.warn
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    PillButton {
                        compact: win.compactWidth
                        active: backend.xrayOpen
                        text: win.ultraCompact ? "I" : (win.compactWidth ? qsTr("X-Ray") : qsTr("X-Ray [I]"))
                        onClicked: backend.xrayOpen = !backend.xrayOpen
                    }

                    PillButton {
                        compact: win.compactWidth
                        subtle: true
                        text: win.compactWidth
                              ? (translator.isChinese ? "EN" : "中")
                              : (translator.isChinese ? "EN [Ctrl+L]" : "中文 [Ctrl+L]")
                        onClicked: translator.cycleLanguage()
                    }

                    PillButton {
                        compact: true
                        subtle: true
                        text: "?"
                        onClicked: shortcutsPopup.open()
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                RowLayout {
                    anchors.fill: parent
                    spacing: 0

                    StackLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: backend.currentWorkspace

                        PulsePage { id: pulsePage }
                        EntitiesPage { id: entitiesPage; inputFocused: win.textInputFocused }
                        TracePage { id: tracePage }
                        SiliconPage { id: siliconPage }
                        ReclaimPage { id: reclaimPage }
                        AtlasPage { id: atlasPage }
                    }

                    XRayDrawer {
                        visible: backend.xrayOpen && !win.overlayXray
                        Layout.preferredWidth: 356
                        Layout.fillHeight: true
                    }
                }

                // Floating Overlay Scrim + Right-Edge X-Ray Drawer in Split-Screen (<1040px)
                Rectangle {
                    anchors.fill: parent
                    visible: backend.xrayOpen && win.overlayXray
                    color: Qt.rgba(0, 0, 0, 0.48)
                    z: 20

                    MouseArea {
                        anchors.fill: parent
                        onClicked: backend.xrayOpen = false
                    }

                    XRayDrawer {
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.right: parent.right
                        width: Math.min(356, Math.max(290, parent.width - 44))
                        MouseArea {
                            anchors.fill: parent
                            z: -1
                            onClicked: {}
                        }
                    }
                }
            }

            // Honest Self-Footprint Status Rail (compact on split tiles!)
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 28
                color: theme.surface
                border.color: theme.border
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: win.compactWidth ? 10 : 16
                    anchors.rightMargin: win.compactWidth ? 10 : 16
                    spacing: 10

                    Label {
                        textFormat: Text.PlainText
                        font.features: ({ "tnum": 1 })
                        font.pixelSize: theme.textSize - 2
                        color: backend.paused || !backend.windowActive ? theme.warn : theme.ok
                        text: {
                            if (win.compactWidth) {
                                return !backend.windowActive ? "● 0 Hz"
                                     : (backend.paused ? "❚❚ 0 Hz" : "● 1 Hz")
                            }
                            return !backend.windowActive
                                  ? qsTr("● 0 Hz (Window unfocused — zero background polling)")
                                  : (backend.paused ? qsTr("❚❚ Paused [Space]") : qsTr("● 1 Hz Zero-Fork Persistent-FD Telemetry"))
                        }
                    }

                    Label {
                        visible: backend.toast.length > 0
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font.pixelSize: theme.textSize - 2
                        color: theme.accent
                        text: backend.toast
                    }

                    Item {
                        visible: backend.toast.length === 0
                        Layout.fillWidth: true
                    }

                    Label {
                        textFormat: Text.PlainText
                        font.features: ({ "tnum": 1 })
                        font.family: "monospace"
                        font.pixelSize: theme.textSize - 2
                        color: theme.muted
                        text: win.compactWidth
                              ? qsTr("Self: %1% · %2 MiB")
                                    .arg(backend.sys.selfCpuPct.toFixed(1))
                                    .arg(backend.sys.selfUssMiB.toFixed(1))
                              : qsTr("Keel Self: %1% CPU · %2 MiB USS · %3 pread/s · 0 fork/s")
                                    .arg(backend.sys.selfCpuPct.toFixed(2))
                                    .arg(backend.sys.selfUssMiB.toFixed(1))
                                    .arg(backend.sys.selfReadsPerTick)
                    }
                }
            }
        }
    }

    // Linear-style Tactile Keycap Shortcut Sheet (?)
    Popup {
        id: shortcutsPopup
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 20
        background: Rectangle {
            color: theme.surface
            border.color: theme.accent
            border.width: 1
            radius: Math.min(8, theme.radius)
        }

        contentItem: ColumnLayout {
            implicitWidth: Math.min(480, Math.max(360, win.width - 72))
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    font.pixelSize: theme.textSize + 2
                    font.bold: true
                    color: theme.foreground
                    text: qsTr("Keyboard Shortcuts")
                }
                PillButton {
                    compact: true
                    text: "Esc"
                    onClicked: shortcutsPopup.close()
                }
            }

            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.border }

            Repeater {
                model: [
                    { k: "1 .. 6", d: qsTr("Switch workspace (Pulse / Entities / Trace / Silicon / Reclaim / Atlas)") },
                    { k: "/ , Ctrl+K", d: qsTr("Locate port (:8080), /mount, PID, app, or systemd unit") },
                    { k: "J / K · ↑↓", d: qsTr("Step through coalitions, processes, or services in [2] Entities") },
                    { k: "B", d: qsTr("Toggle Core Silicon (4A) ↔ Peripherals & Hotplug (4B)") },
                    { k: "I", d: qsTr("Toggle 3-Axis Kernel & CLI X-Ray Drawer") },
                    { k: "Y", d: qsTr("Copy active X-Ray / Atlas CLI command to clipboard") },
                    { k: "Ctrl+L", d: qsTr("Instant live switch between 中文 and English") },
                    { k: "Space", d: qsTr("Pause / resume live telemetry sampling") },
                    { k: "R", d: qsTr("Force immediate refresh of active workspace") },
                    { k: "Q , Ctrl+Q", d: qsTr("Quit Keel (0 MB background footprint when closed)") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 12
                    Rectangle {
                        Layout.preferredWidth: 104
                        Layout.preferredHeight: 24
                        radius: 4
                        color: theme.background
                        border.color: theme.border
                        Label {
                            anchors.centerIn: parent
                            textFormat: Text.PlainText
                            font.family: "monospace"
                            font.pixelSize: theme.textSize - 2
                            font.bold: true
                            color: theme.accent
                            text: modelData.k
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pixelSize: theme.textSize - 1
                        color: theme.foreground
                        text: modelData.d
                    }
                }
            }
        }
    }
}
