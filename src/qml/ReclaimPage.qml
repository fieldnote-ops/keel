import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    readonly property var rec: backend.reclaim
    readonly property bool zh: translator.isChinese
    readonly property bool narrow: root.width < 880
    property var pendingCleanItem: null

    function navigateUpLens() {
        const p = String(rec.lensPath || "")
        const sl = p.lastIndexOf("/")
        if (sl > 0) rec.scanLens(p.slice(0, sl))
        else if (sl === 0 && p.length > 1) rec.scanLens("/")
    }

    readonly property var pathCrumbs: {
        const p = String(rec.lensPath || "/")
        const parts = p.split("/").filter(function(s) { return s.length > 0 })
        let res = [{ label: "/", fullPath: "/" }]
        let acc = ""
        for (let i = 0; i < parts.length; ++i) {
            acc += "/" + parts[i]
            res.push({ label: parts[i], fullPath: acc })
        }
        return res
    }

    Shortcut {
        sequence: "Backspace"
        enabled: backend.currentWorkspace === 4 && !reclaimConfirm.opened
        onActivated: root.navigateUpLens()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.narrow ? 12 : 16
        spacing: 12

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: topCol.implicitHeight + 22
            radius: Math.min(8, theme.radius)
            color: theme.surface
            border.color: theme.border

            GridLayout {
                id: topCol
                anchors.fill: parent
                anchors.margins: 11
                columns: root.narrow ? 1 : 2
                columnSpacing: 14
                rowSpacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pixelSize: theme.textSize + 1
                        font.bold: true
                        font.features: ({ "tnum": 1 })
                        color: theme.foreground
                        text: qsTr("Safe Zero-Risk: %1 GiB · Rebuildable Dev Caches: %2 GiB")
                                  .arg(rec.reclaimableSafeGiB.toFixed(2))
                                  .arg(rec.reclaimableRebuildGiB.toFixed(2))
                    }
                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pixelSize: theme.textSize - 2
                        color: theme.muted
                        text: root.zh ? rec.fsSummaryZh : rec.fsSummaryEn
                    }
                }

                RowLayout {
                    Layout.fillWidth: root.narrow
                    spacing: 8

                    Rectangle {
                        Layout.preferredWidth: shieldLbl.implicitWidth + 16
                        Layout.preferredHeight: 24
                        radius: 4
                        color: theme.background
                        border.color: theme.ok
                        Label {
                            id: shieldLbl
                            anchors.centerIn: parent
                            textFormat: Text.PlainText
                            font.pixelSize: theme.textSize - 2
                            font.bold: true
                            color: theme.ok
                            text: qsTr("Shader Caches Protected")
                        }
                    }

                    Item { visible: root.narrow; Layout.fillWidth: true }

                    PillButton {
                        compact: root.narrow
                        enabledButton: !rec.scanning
                        text: rec.scanning ? qsTr("Scanning…") : qsTr("Rescan")
                        onClicked: rec.scan()
                    }

                    PillButton {
                        compact: true
                        subtle: true
                        text: "ⓘ"
                        onClicked: backend.openXray("reclaim.btrfs")
                    }
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: root.narrow ? 1 : 2
            columnSpacing: 12
            rowSpacing: 10

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredWidth: root.narrow ? -1 : 640
                Layout.fillHeight: true
                Layout.preferredHeight: root.narrow ? 420 : -1
                radius: Math.min(8, theme.radius)
                color: theme.surface
                border.color: theme.border

                ListView {
                    anchors.fill: parent
                    anchors.margins: 8
                    clip: true
                    spacing: 6
                    model: rec.items
                    ScrollBar.vertical: KeelScrollBar {}

                    delegate: Rectangle {
                        required property var modelData
                        width: ListView.view.width - 10
                        implicitHeight: rowCol.implicitHeight + 18
                        radius: Math.min(6, theme.radius)
                        color: theme.surfaceRaised
                        border.color: theme.border

                        ColumnLayout {
                            id: rowCol
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Rectangle {
                                    Layout.preferredWidth: 68
                                    Layout.preferredHeight: 22
                                    radius: 3
                                    color: modelData.tier === 1 ? theme.ok : (modelData.tier === 2 ? theme.accent : theme.warn)
                                    Label {
                                        anchors.centerIn: parent
                                        textFormat: Text.PlainText
                                        font.pixelSize: theme.textSize - 2
                                        font.bold: true
                                        color: theme.light ? "#faf7f0" : "#11131a"
                                        text: modelData.tier === 1 ? qsTr("SAFE") : (modelData.tier === 2 ? qsTr("REBUILD") : qsTr("AUDIT"))
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    font.bold: true
                                    font.pixelSize: theme.textSize
                                    color: theme.foreground
                                    text: root.zh ? modelData.titleZh : modelData.titleEn
                                }

                                Label {
                                    textFormat: Text.PlainText
                                    font.features: ({ "tnum": 1 })
                                    font.bold: true
                                    color: theme.accent
                                    text: modelData.sizeText
                                }

                                PillButton {
                                    compact: true
                                    text: modelData.tier === 3 ? qsTr("Open Dir") : qsTr("Reclaim")
                                    onClicked: {
                                        if (modelData.tier === 3) {
                                            rec.cleanItem(modelData.id)
                                        } else {
                                            root.pendingCleanItem = modelData
                                            reclaimConfirm.open()
                                        }
                                    }
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font.pixelSize: theme.textSize - 2
                                color: theme.muted
                                text: root.zh ? modelData.costZh : modelData.costEn
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 28
                                radius: Math.min(4, theme.radius)
                                color: theme.background
                                border.color: theme.border

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 4
                                    spacing: 6
                                    Label {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        elide: Text.ElideMiddle
                                        font.family: "monospace"
                                        font.pixelSize: theme.textSize - 2
                                        color: theme.ok
                                        text: "$ " + modelData.command
                                    }
                                    PillButton {
                                        compact: true
                                        subtle: true
                                        text: qsTr("Copy CLI")
                                        onClicked: backend.copyText(String(modelData.command || ""), root.zh)
                                    }
                                }
                            }
                        }
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: !rec.scanning && rec.items.length === 0
                    textFormat: Text.PlainText
                    color: theme.ok
                    text: qsTr("Storage is clean — no stale caches or orphaned archives above threshold.")
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredWidth: root.narrow ? -1 : 380
                Layout.fillHeight: true
                Layout.preferredHeight: root.narrow ? 280 : -1
                radius: Math.min(8, theme.radius)
                color: theme.surface
                border.color: theme.border

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            elide: Text.ElideMiddle
                            font.bold: true
                            font.pixelSize: theme.textSize
                            color: theme.foreground
                            text: qsTr("Disk Lens")
                        }
                        PillButton {
                            compact: true
                            text: qsTr("Up ↑")
                            onClicked: root.navigateUpLens()
                        }
                        PillButton {
                            compact: true
                            text: qsTr("Folio")
                            onClicked: rec.openInFolio(rec.lensPath)
                        }
                    }

                    // Interactive Clickable Directory Breadcrumb Trail
                    Flow {
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: root.pathCrumbs
                            delegate: Row {
                                id: crumbRow
                                required property int index
                                required property var modelData
                                spacing: 4
                                Label {
                                    visible: crumbRow.index > 0
                                    textFormat: Text.PlainText
                                    font.pixelSize: theme.textSize - 2
                                    color: theme.muted
                                    text: "›"
                                }
                                Rectangle {
                                    width: crumbLbl.implicitWidth + 10
                                    height: 20
                                    radius: 3
                                    color: crumbMouse.containsMouse ? theme.surfaceRaised : theme.background
                                    border.color: crumbRow.index === (root.pathCrumbs.length - 1) ? theme.accent : theme.border
                                    Label {
                                        id: crumbLbl
                                        anchors.centerIn: parent
                                        textFormat: Text.PlainText
                                        font.family: "monospace"
                                        font.pixelSize: theme.textSize - 2
                                        color: crumbRow.index === (root.pathCrumbs.length - 1) ? theme.accent : theme.foreground
                                        text: crumbRow.modelData.label
                                    }
                                    MouseArea {
                                        id: crumbMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: rec.scanLens(crumbRow.modelData.fullPath)
                                    }
                                }
                            }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 6
                        model: rec.diskLens
                        ScrollBar.vertical: KeelScrollBar {}
                        delegate: Rectangle {
                            id: lensRow
                            required property var modelData
                            width: ListView.view.width - 10
                            height: 38
                            radius: Math.min(4, theme.radius)
                            clip: true
                            color: lensMouse.containsMouse ? theme.surfaceRaised : theme.background
                            border.color: lensMouse.containsMouse && modelData.isDir ? theme.accent : theme.border

                            // Precision bottom accent rail (zero mid-word contrast cut on directory names!)
                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 2.5
                                color: theme.surfaceRaised
                                Rectangle {
                                    width: parent.width * Math.min(1.0, Number(lensRow.modelData.ratio || 0))
                                    height: parent.height
                                    color: theme.accent
                                    opacity: 0.78
                                }
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                Label {
                                    Layout.fillWidth: true
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    font.pixelSize: theme.textSize - 1
                                    color: theme.foreground
                                    text: (lensRow.modelData.isDir ? "▸ " : "  ") + lensRow.modelData.name
                                }
                                Label {
                                    textFormat: Text.PlainText
                                    font.features: ({ "tnum": 1 })
                                    font.bold: true
                                    font.pixelSize: theme.textSize - 1
                                    color: theme.foreground
                                    text: lensRow.modelData.sizeText
                                }
                            }

                            MouseArea {
                                id: lensMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: lensRow.modelData.isDir ? Qt.PointingHandCursor : Qt.ArrowCursor
                                onClicked: {
                                    if (lensRow.modelData.isDir)
                                        rec.scanLens(lensRow.modelData.path)
                                }
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            visible: rec.diskLens.length === 0
                            textFormat: Text.PlainText
                            color: theme.muted
                            text: qsTr("No large entries (> 512 KiB) in this directory")
                        }
                    }
                }
            }
        }
    }

    // Precision Confirmation Sheet before Executing Storage Reclamation
    Popup {
        id: reclaimConfirm
        anchors.centerIn: Overlay.overlay
        modal: true
        width: Math.min(440, Math.max(320, root.width - 48))
        padding: 18
        background: Rectangle {
            color: theme.surfaceRaised
            border.color: theme.accent
            border.width: 1
            radius: Math.max(4, theme.radius)
        }
        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, 0.52)
        }
        contentItem: ColumnLayout {
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    font.pixelSize: theme.textSize + 1
                    font.bold: true
                    color: theme.foreground
                    text: qsTr("Confirm Storage Reclamation")
                }
                Label {
                    textFormat: Text.PlainText
                    font.features: ({ "tnum": 1 })
                    font.bold: true
                    color: theme.accent
                    text: root.pendingCleanItem ? String(root.pendingCleanItem.sizeText || "") : ""
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                font.pixelSize: theme.textSize - 1
                color: theme.foreground
                text: root.pendingCleanItem ? String(root.zh ? (root.pendingCleanItem.titleZh || "") : (root.pendingCleanItem.titleEn || "")) : ""
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                font.pixelSize: theme.textSize - 2
                color: theme.muted
                text: root.pendingCleanItem ? String(root.zh ? (root.pendingCleanItem.costZh || "") : (root.pendingCleanItem.costEn || "")) : ""
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: cmdConfirmLbl.implicitHeight + 16
                radius: Math.min(4, theme.radius)
                color: theme.background
                border.color: theme.border
                Label {
                    id: cmdConfirmLbl
                    anchors.fill: parent
                    anchors.margins: 8
                    textFormat: Text.PlainText
                    wrapMode: Text.WrapAnywhere
                    font.family: "monospace"
                    font.pixelSize: theme.textSize - 2
                    color: theme.ok
                    text: "$ " + (root.pendingCleanItem ? String(root.pendingCleanItem.command || "") : "")
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                PillButton {
                    subtle: true
                    text: qsTr("Cancel")
                    onClicked: reclaimConfirm.close()
                }
                PillButton {
                    active: true
                    text: qsTr("Confirm Reclaim")
                    onClicked: {
                        if (root.pendingCleanItem)
                            rec.cleanItem(String(root.pendingCleanItem.id || ""))
                        reclaimConfirm.close()
                    }
                }
            }
        }
    }
}
