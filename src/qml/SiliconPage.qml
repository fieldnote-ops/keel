import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    readonly property var hw: backend.hardware
    readonly property bool zh: translator.isChinese
    readonly property int subTab: backend.siliconSubTab
    readonly property bool narrow: root.width < 880
    readonly property bool shortPane: root.height < 620

    Shortcut {
        sequence: "B"
        enabled: backend.currentWorkspace === 3
        onActivated: backend.siliconSubTab = (backend.siliconSubTab === 0 ? 1 : 0)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.narrow ? 12 : 16
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            PillButton {
                compact: root.narrow
                active: root.subTab === 0
                text: root.width < 640 ? qsTr("4A · Silicon") : qsTr("4A · Core Silicon, Battery & Thermals")
                onClicked: backend.siliconSubTab = 0
            }

            PillButton {
                compact: root.narrow
                active: root.subTab === 1
                text: (root.width < 640 ? qsTr("4B · Bus (%1%2)") : qsTr("4B · Peripherals & Hotplug (%1%2)"))
                          .arg(hw.peripherals.length)
                          .arg(hw.peripheralAlertCount > 0 ? (" · " + hw.peripheralAlertCount + "!") : "")
                onClicked: backend.siliconSubTab = 1
            }

            Item { Layout.fillWidth: true }

            PillButton {
                compact: root.narrow
                text: qsTr("Refresh")
                onClicked: hw.refresh()
            }

            PillButton {
                compact: true
                subtle: true
                text: "ⓘ"
                onClicked: backend.openXray("hw.peripherals")
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.subTab

            // 4A: Responsive Core Silicon, NVMe, GPU Scanout & Thermals (stacks cleanly on split tiles!)
            Flickable {
                id: scroll4a
                clip: true
                contentWidth: width
                contentHeight: grid4a.height
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: KeelScrollBar {}

                GridLayout {
                    id: grid4a
                    width: scroll4a.width
                    height: (!root.narrow && !root.shortPane) ? Math.max(scroll4a.height, implicitHeight) : implicitHeight
                    columns: root.narrow ? 1 : 2
                    columnSpacing: 12
                    rowSpacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: root.narrow ? -1 : 520
                        Layout.fillHeight: !root.narrow && !root.shortPane
                        spacing: 12

                        // Card 1: Battery Longevity & ACPI Profile
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: batCol.implicitHeight + 28
                            radius: Math.min(8, theme.radius)
                            color: theme.surface
                            border.color: theme.border

                            ColumnLayout {
                                id: batCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                RowLayout {
                                    Layout.fillWidth: true
                                    Label {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        font.pixelSize: theme.textSize + 1
                                        font.bold: true
                                        color: theme.foreground
                                        text: qsTr("Battery Longevity & Power Profile")
                                    }
                                    Label {
                                        textFormat: Text.PlainText
                                        font.features: ({ "tnum": 1 })
                                        font.bold: true
                                        color: theme.ok
                                        text: Boolean(hw.battery.present)
                                              ? String(root.zh
                                                       ? (hw.battery.headlineRightZh || (hw.battery.capacityPct + "%"))
                                                       : (hw.battery.headlineRightEn || (hw.battery.capacityPct + "%")))
                                              : qsTr("Desktop AC")
                                    }
                                }

                                Label {
                                    visible: Boolean(hw.battery.present)
                                    Layout.fillWidth: true
                                    textFormat: Text.PlainText
                                    wrapMode: Text.Wrap
                                    font.features: ({ "tnum": 1 })
                                    font.pixelSize: theme.textSize - 1
                                    color: theme.muted
                                    text: qsTr("Full %1 Wh / Design %2 Wh · Wear %3% · Cycles %4 · %5")
                                              .arg(Number(hw.battery.fullWh || 0).toFixed(1))
                                              .arg(Number(hw.battery.designWh || 0).toFixed(1))
                                              .arg(Number(hw.battery.wearPct || 0).toFixed(1))
                                              .arg(Number(hw.battery.cycles || 0))
                                              .arg(String(root.zh ? (hw.battery.statusZh || hw.battery.status || "") : (hw.battery.status || "")))
                                }

                                // Battery Chemical Health Capacity Bar
                                Rectangle {
                                    visible: Boolean(hw.battery.present)
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 6
                                    radius: 3
                                    color: theme.surfaceRaised
                                    readonly property double healthFrac: {
                                        const fw = Number(hw.battery.fullWh || 0)
                                        const dw = Number(hw.battery.designWh || 0)
                                        return dw > 1.0 ? Math.min(1.0, Math.max(0.05, fw / dw)) : 1.0
                                    }
                                    Rectangle {
                                        width: parent.width * parent.healthFrac
                                        height: parent.height
                                        radius: 3
                                        color: parent.healthFrac >= 0.85 ? theme.ok : (parent.healthFrac >= 0.70 ? theme.warn : theme.bad)
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Label {
                                        textFormat: Text.PlainText
                                        font.pixelSize: theme.textSize - 1
                                        color: theme.muted
                                        text: qsTr("Power Profile:")
                                    }
                                    Repeater {
                                        model: [
                                            { id: "power-saver", label: qsTr("Power Saver") },
                                            { id: "balanced", label: qsTr("Balanced") },
                                            { id: "performance", label: qsTr("Performance") }
                                        ]
                                        delegate: PillButton {
                                            required property var modelData
                                            compact: true
                                            active: hw.powerProfile === modelData.id
                                            text: modelData.label
                                            onClicked: hw.setPowerProfile(modelData.id)
                                        }
                                    }
                                }
                            }
                        }

                        // Card 2: Dual NVMe & PCIe Link Audit
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: nvmeCol.implicitHeight + 28
                            radius: Math.min(8, theme.radius)
                            color: theme.surface
                            border.color: theme.border

                            ColumnLayout {
                                id: nvmeCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                Label {
                                    Layout.fillWidth: true
                                    textFormat: Text.PlainText
                                    font.pixelSize: theme.textSize + 1
                                    font.bold: true
                                    color: theme.foreground
                                    text: qsTr("NVMe Storage & PCIe Tunnel Link Audit")
                                }

                                Repeater {
                                    model: hw.nvmeDrives
                                    delegate: Rectangle {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        implicitHeight: 58
                                        radius: Math.min(6, theme.radius)
                                        color: theme.surfaceRaised
                                        border.color: Boolean(modelData.degraded) ? theme.warn : theme.border

                                        ColumnLayout {
                                            anchors.fill: parent
                                            anchors.margins: 10
                                            spacing: 2
                                            RowLayout {
                                                Layout.fillWidth: true
                                                Label {
                                                    Layout.fillWidth: true
                                                    textFormat: Text.PlainText
                                                    font.bold: true
                                                    elide: Text.ElideRight
                                                    color: theme.foreground
                                                    text: modelData.name + " · " + modelData.model
                                                          + (Number(modelData.sizeGiB || 0) > 1 ? (" (" + Number(modelData.sizeGiB).toFixed(0) + " GiB)") : "")
                                                }
                                                Label {
                                                    textFormat: Text.PlainText
                                                    font.features: ({ "tnum": 1 })
                                                    font.bold: true
                                                    color: Number(modelData.tempC) >= 65 ? theme.warn : theme.ok
                                                    text: Number(modelData.tempC).toFixed(0) + "°C"
                                                }
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                textFormat: Text.PlainText
                                                elide: Text.ElideRight
                                                font.family: "monospace"
                                                font.pixelSize: theme.textSize - 2
                                                color: Boolean(modelData.degraded) ? theme.warn : theme.muted
                                                text: (root.zh ? modelData.linkTextZh : modelData.linkTextEn) + " · FW " + modelData.firmware
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // Card 3: Graphics, VA-API Media Engine & Wayland Scanout
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: !root.narrow && !root.shortPane
                            implicitHeight: gfxCol.implicitHeight + 28
                            radius: Math.min(8, theme.radius)
                            color: theme.surface
                            border.color: theme.border

                            ColumnLayout {
                                id: gfxCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                Label {
                                    Layout.fillWidth: true
                                    textFormat: Text.PlainText
                                    font.pixelSize: theme.textSize + 1
                                    font.bold: true
                                    color: theme.foreground
                                    text: qsTr("Graphics & Hardware Media Pipeline")
                                }

                                Repeater {
                                    model: [
                                        { k: qsTr("DRM Driver"), v: String(hw.graphicsScanout.driver || "DRM KMS") },
                                        { k: qsTr("DRM Render Node"), v: String(hw.graphicsScanout.renderNode || "/dev/dri/renderD128") },
                                        { k: qsTr("Active Scanout Output"), v: String(hw.graphicsScanout.activeOutput || "Wayland KMS") },
                                        { k: qsTr("GPU Clock Window"), v: String(root.zh ? (hw.graphicsScanout.freqTextZh || "动态调频") : (hw.graphicsScanout.freqTextEn || "Dynamic")) },
                                        { k: qsTr("VA-API Video Decode"), v: Boolean(hw.graphicsScanout.vaapiReady) ? qsTr("Hardware Ready") : qsTr("Software") },
                                        { k: qsTr("Thermal Throttles"), v: qsTr("%1 events").arg(Number(hw.graphicsScanout.throttleEvents || 0).toLocaleString(Qt.locale(), 'f', 0)) }
                                    ]
                                    delegate: RowLayout {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        Label {
                                            Layout.fillWidth: true
                                            textFormat: Text.PlainText
                                            font.pixelSize: theme.textSize - 1
                                            color: theme.muted
                                            text: modelData.k
                                        }
                                        Label {
                                            textFormat: Text.PlainText
                                            font.features: ({ "tnum": 1 })
                                            font.pixelSize: theme.textSize - 1
                                            color: theme.foreground
                                            text: modelData.v
                                        }
                                    }
                                }

                                Item { Layout.fillHeight: !root.narrow && !root.shortPane }
                            }
                        }
                    }

                    // Right / Bottom: Multi-Zone Thermals & Disambiguated Dual Fans
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredWidth: root.narrow ? -1 : 480
                        Layout.fillHeight: !root.narrow && !root.shortPane
                        Layout.preferredHeight: (root.narrow || root.shortPane) ? Math.max(240, 108 + hw.thermalZones.length * 24) : -1
                        radius: Math.min(8, theme.radius)
                        color: theme.surface
                        border.color: theme.border

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 10

                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                font.pixelSize: theme.textSize + 1
                                font.bold: true
                                color: theme.foreground
                                text: qsTr("Thermal Zones & Cooling Fans")
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                visible: hw.fans.length > 0
                                spacing: 10
                                Repeater {
                                    model: hw.fans
                                    delegate: Rectangle {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        implicitHeight: 38
                                        radius: Math.min(5, theme.radius)
                                        color: theme.surfaceRaised
                                        border.color: theme.border
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 10
                                            spacing: 6
                                            Label {
                                                Layout.fillWidth: true
                                                elide: Text.ElideRight
                                                textFormat: Text.PlainText
                                                color: theme.muted
                                                font.pixelSize: theme.textSize - 1
                                                text: root.zh ? modelData.nameZh : modelData.nameEn
                                            }
                                            Label {
                                                textFormat: Text.PlainText
                                                font.features: ({ "tnum": 1 })
                                                font.bold: true
                                                color: theme.foreground
                                                text: modelData.rpm + " RPM"
                                            }
                                        }
                                    }
                                }
                            }

                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 5
                                model: hw.thermalZones
                                ScrollBar.vertical: KeelScrollBar {}
                                delegate: RowLayout {
                                    required property var modelData
                                    width: ListView.view.width - 10
                                    spacing: 10

                                    Label {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.pixelSize: theme.textSize - 1
                                        color: theme.foreground
                                        text: modelData.sensor
                                    }
                                    Rectangle {
                                        Layout.preferredWidth: 130
                                        Layout.preferredHeight: 6
                                        radius: 3
                                        color: theme.surfaceRaised
                                        Rectangle {
                                            width: parent.width * Math.min(1.0, Number(modelData.tempC) / 100.0)
                                            height: parent.height
                                            radius: 3
                                            color: Number(modelData.tempC) >= 85 ? theme.bad : (Number(modelData.tempC) >= 70 ? theme.warn : theme.accent)
                                        }
                                    }
                                    Label {
                                        Layout.preferredWidth: 48
                                        horizontalAlignment: Text.AlignRight
                                        textFormat: Text.PlainText
                                        font.features: ({ "tnum": 1 })
                                        font.pixelSize: theme.textSize - 1
                                        color: theme.foreground
                                        text: Number(modelData.tempC).toFixed(1) + "°C"
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // 4B: Responsive 8-Family Peripherals & Noise-Free udev Hotplug Flight Recorder
            GridLayout {
                columns: root.narrow ? 1 : 2
                columnSpacing: 12
                rowSpacing: 10

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: root.narrow ? -1 : 660
                    Layout.fillHeight: true
                    Layout.preferredHeight: root.narrow ? 470 : -1
                    radius: Math.min(8, theme.radius)
                    color: theme.surface
                    border.color: theme.border

                        ListView {
                            anchors.fill: parent
                            anchors.margins: 8
                            clip: true
                            spacing: 6
                            model: hw.peripherals
                            ScrollBar.vertical: KeelScrollBar {}

                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width - 10
                                height: 60
                                radius: Math.min(6, theme.radius)
                                color: theme.surfaceRaised
                                border.color: modelData.status === "action" ? theme.bad : (modelData.status === "watch" ? theme.warn : theme.border)

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    spacing: 10

                                    Rectangle {
                                        Layout.preferredWidth: 68
                                        Layout.preferredHeight: 24
                                        radius: 4
                                        color: modelData.status === "watch" ? theme.warn : theme.background
                                        border.color: theme.border
                                        Label {
                                            anchors.centerIn: parent
                                            textFormat: Text.PlainText
                                            font.pixelSize: theme.textSize - 2
                                            font.bold: true
                                            color: modelData.status === "watch" ? (theme.light ? "#faf7f0" : "#11131a") : theme.accent
                                            text: root.zh ? modelData.familyZh : modelData.familyEn
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            Label {
                                                Layout.fillWidth: true
                                                textFormat: Text.PlainText
                                                elide: Text.ElideRight
                                                font.bold: true
                                                font.pixelSize: theme.textSize
                                                color: theme.foreground
                                                text: root.zh ? modelData.nameZh : modelData.nameEn
                                            }
                                            Label {
                                                Layout.maximumWidth: root.narrow ? 260 : 320
                                                elide: Text.ElideRight
                                                textFormat: Text.PlainText
                                                font.family: "monospace"
                                                font.pixelSize: theme.textSize - 2
                                                color: theme.accent
                                                text: modelData.bus + " · " + (root.zh ? modelData.protocolZh : modelData.protocolEn)
                                            }
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            textFormat: Text.PlainText
                                            elide: Text.ElideRight
                                            font.pixelSize: theme.textSize - 2
                                            color: modelData.status === "watch" ? theme.warn : theme.muted
                                            text: root.zh ? modelData.noteZh : modelData.noteEn
                                        }
                                    }

                                    PillButton {
                                        compact: true
                                        visible: String(modelData.actionKey || "").length > 0
                                        text: modelData.actionKey === "eject"
                                              ? qsTr("Safe Eject")
                                              : (modelData.actionKey === "restart-trackpad"
                                                 ? qsTr("Reset Trackpad")
                                                 : (modelData.actionKey === "restart-wifi"
                                                    ? qsTr("Reset Wi-Fi")
                                                    : (modelData.actionKey === "restart-bluetooth"
                                                       ? qsTr("Reset Bluetooth")
                                                       : qsTr("Reset Audio"))))
                                        onClicked: {
                                            if (modelData.actionKey === "eject")
                                                hw.safeEjectBlock(modelData.actionTarget)
                                            else
                                                hw.restartSubsystem(modelData.actionTarget)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredWidth: root.narrow ? -1 : 350
                        Layout.fillHeight: true
                        Layout.preferredHeight: root.narrow ? 230 : -1
                        radius: Math.min(8, theme.radius)
                        color: theme.surface
                        border.color: theme.border

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 8

                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                font.pixelSize: theme.textSize + 1
                                font.bold: true
                                color: theme.foreground
                                text: qsTr("Hotplug Flight Recorder (udev)")
                            }
                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                font.pixelSize: theme.textSize - 2
                                color: theme.muted
                                text: qsTr("Pure AF_NETLINK KOBJECT_UEVENT stream · 0.00% CPU when idle; plug or unplug any USB/Type-C/display/input device to observe live kernel binding.")
                            }

                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 6
                                model: hw.hotplugEvents
                                ScrollBar.vertical: KeelScrollBar {}
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    implicitHeight: evCol.implicitHeight + 14
                                    radius: Math.min(5, theme.radius)
                                    color: theme.surfaceRaised
                                    border.color: theme.border

                                    ColumnLayout {
                                        id: evCol
                                        anchors.fill: parent
                                        anchors.margins: 7
                                        spacing: 2
                                        Label {
                                            Layout.fillWidth: true
                                            textFormat: Text.PlainText
                                            font.family: "monospace"
                                            font.pixelSize: theme.textSize - 2
                                            color: theme.accent
                                            text: modelData.time + " · " + modelData.subsystem
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            textFormat: Text.PlainText
                                            wrapMode: Text.Wrap
                                            font.pixelSize: theme.textSize - 2
                                            color: theme.foreground
                                            text: root.zh ? modelData.summaryZh : modelData.summaryEn
                                        }
                                    }
                                }
                            }
                        }
                    }
            }
        }
    }
}
