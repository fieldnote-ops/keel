import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui

BarWidget {
  id: root
  moduleName: "io.github.fieldnote-ops.keel"

  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  property var snapshot: ({})
  property bool popupOpen: false
  property bool probing: false
  property bool binaryMissing: false

  function close() { popupOpen = false }

  function sanitize(value) {
    return String(value === undefined || value === null ? "" : value).replace(/[<>&]/g, "")
  }

  Commons.Translations {
    id: strings
    directory: Qt.resolvedUrl("i18n")
  }

  readonly property string runtimePath: {
    var xdg = Quickshell.env("XDG_RUNTIME_DIR")
    return (xdg && xdg.length > 0) ? (xdg + "/keel/bar.json") : ""
  }

  Commons.WatchedFile {
    id: liveStateFile
    path: root.runtimePath
    onTextChanged: {
      var raw = String(liveStateFile.text || "").trim()
      if (raw.length > 2 && raw.charAt(0) === "{") {
        try {
          var parsed = JSON.parse(raw)
          if (parsed && parsed.level) root.snapshot = parsed
        } catch (e) {}
      }
    }
  }

  readonly property string level: snapshot && snapshot.level ? String(snapshot.level) : "nominal"
  readonly property string levelLabel: {
    if (level === "action") return strings.t("action")
    if (level === "watch") return strings.t("watch")
    return strings.t("nominal")
  }
  readonly property string summaryText: {
    if (binaryMissing && (!snapshot || !snapshot.level)) return strings.t("binary_missing")
    var isZh = Commons.I18n && String(Commons.I18n.language || "").indexOf("zh") === 0
    if (isZh && snapshot && snapshot.summaryZh) return sanitize(snapshot.summaryZh)
    if (snapshot && snapshot.summaryEn) return sanitize(snapshot.summaryEn)
    if (snapshot && snapshot.summary) return sanitize(snapshot.summary)
    return strings.t("waiting")
  }
  readonly property string glyph: sanitize(setting("glyph", "󰘚"))
  readonly property int baseRefreshMs: {
    var sec = Number(setting("refreshSec", 30))
    if (!isFinite(sec) || sec <= 0) sec = 30
    return Math.max(10, Math.min(300, Math.round(sec))) * 1000
  }
  readonly property int adaptiveIntervalMs: (level === "nominal") ? baseRefreshMs : Math.min(baseRefreshMs, 12000)

  function refresh() {
    if (probeProc.running) return
    // Skip fork when the live workbench updated bar.json within the last 5 seconds
    if (snapshot && snapshot.tsMs) {
      var age = Date.now() - Number(snapshot.tsMs)
      if (age >= 0 && age < 5000) return
    }
    probing = true
    probeProc.running = true
  }

  function launchKeel(page) {
    root.popupOpen = false
    if (!root.bar) return
    if (page === 2) root.bar.run("keel --page 2")
    else if (page === 3) root.bar.run("keel --page 3")
    else if (page === 5) root.bar.run("keel --page 5")
    else root.bar.run("keel")
  }

  Component.onCompleted: {
    if (root.bar) root.refresh()
  }

  Timer {
    interval: root.adaptiveIntervalMs
    running: root.bar !== null
    repeat: true
    onTriggered: root.refresh()
  }

  Process {
    id: probeProc
    command: ["keel", "status", "--bar-json"]
    stdout: StdioCollector { id: probeOut; waitForEnd: true }
    stderr: StdioCollector { id: probeErr; waitForEnd: true }
    onRunningChanged: {
      if (!running && root.probing) {
        root.probing = false
        root.binaryMissing = true
      }
    }
    onExited: function(code) {
      root.probing = false
      var raw = String(probeOut.text || "").trim()
      if (code === 0 && raw.charAt(0) === "{") {
        root.binaryMissing = false
        try {
          var parsed = JSON.parse(raw)
          if (parsed) root.snapshot = parsed
        } catch (e) {}
      } else if (code !== 0) {
        root.binaryMissing = true
      }
    }
  }

  BarIconButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: root.glyph
    tooltipText: strings.t("tooltip_fmt").arg(root.levelLabel).arg(root.summaryText)
    active: root.level !== "nominal" || root.popupOpen
    activeColor: root.level === "action" ? Commons.Color.urgent : Commons.Color.accent
    onPressed: function(mouseButton) {
      if (mouseButton === Qt.RightButton) {
        root.launchKeel(0)
      } else {
        root.popupOpen = !root.popupOpen
        if (root.popupOpen) root.refresh()
      }
    }
  }

  Loader {
    active: root.bar !== null && root.popupOpen
    sourceComponent: PopupCard {
      id: popup
      anchorItem: root
      bar: root.bar
      owner: root
      open: root.popupOpen
      contentWidth: popup.fittedContentWidth(Style.space(320))
      contentHeight: popup.fittedContentHeight(cardCol.implicitHeight)

      Column {
        id: cardCol
        width: parent.width
        spacing: Style.space(8)

        Item {
          width: parent.width
          height: Math.max(titleLbl.implicitHeight, statusPill.height)

          Text {
            id: titleLbl
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: strings.t("title")
            color: Commons.Color.popups.text
            font.family: Style.font.family
            font.pixelSize: Style.font.subtitle
            font.bold: true
          }

          Rectangle {
            id: statusPill
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            radius: Math.max(2, Style.space(4))
            color: root.level === "action"
              ? Commons.Color.urgent
              : (root.level === "watch" ? Commons.Color.accent : Commons.Color.popups.surface)
            width: badgeLabel.implicitWidth + Style.space(12)
            height: badgeLabel.implicitHeight + Style.space(4)

            Text {
              id: badgeLabel
              anchors.centerIn: parent
              textFormat: Text.PlainText
              text: root.levelLabel
              color: root.level === "nominal" ? Commons.Color.popups.text : Commons.Color.background
              font.family: Style.font.family
              font.pixelSize: Style.font.caption
              font.bold: true
            }
          }
        }

        Text {
          width: parent.width
          wrapMode: Text.Wrap
          textFormat: Text.PlainText
          text: root.summaryText
          color: Commons.Color.popups.muted || Commons.Color.muted
          font.family: Style.font.family
          font.pixelSize: Style.font.caption
        }

        PanelSeparator { width: parent.width }

        Column {
          width: parent.width
          spacing: Style.space(5)

          Repeater {
            model: [
              { k: strings.t("cpu_psi"), v: root.sanitize(root.snapshot.cpuLine || "—"), frac: -1 },
              { k: strings.t("memory"), v: root.sanitize(root.snapshot.memLine || "—"), frac: Number(root.snapshot.memUsedFrac !== undefined ? root.snapshot.memUsedFrac : -1) },
              { k: strings.t("storage"), v: root.sanitize(root.snapshot.diskLine || "—"), frac: Number(root.snapshot.diskUsedFrac !== undefined ? root.snapshot.diskUsedFrac : -1) },
              { k: strings.t("power_thermal"), v: root.sanitize(root.snapshot.powerLine || "—"), frac: -1 }
            ]
            delegate: Column {
              required property var modelData
              width: cardCol.width
              spacing: Style.space(3)

              Item {
                width: parent.width
                height: Math.max(kText.implicitHeight, vText.implicitHeight)

                Text {
                  id: kText
                  anchors.left: parent.left
                  textFormat: Text.PlainText
                  text: modelData.k
                  color: Commons.Color.popups.muted || Commons.Color.muted
                  font.family: Style.font.family
                  font.pixelSize: Style.font.caption
                }
                Text {
                  id: vText
                  anchors.right: parent.right
                  textFormat: Text.PlainText
                  text: modelData.v
                  color: Commons.Color.popups.text
                  font.family: Style.font.family
                  font.pixelSize: Style.font.caption
                  font.features: ({ "tnum": 1 })
                }
              }

              Rectangle {
                visible: modelData.frac >= 0
                width: parent.width
                height: 3
                radius: 1.5
                color: Commons.Color.popups.surface
                Rectangle {
                  width: parent.width * Math.min(1, Math.max(0.02, modelData.frac))
                  height: parent.height
                  radius: 1.5
                  color: modelData.frac >= 0.88 ? Commons.Color.urgent : Commons.Color.accent
                }
              }
            }
          }
        }

        PanelSeparator { width: parent.width }

        Column {
          width: parent.width
          spacing: Style.space(4)

          Button {
            width: parent.width
            text: strings.t("open_workbench")
            onClicked: root.launchKeel(0)
          }

          Row {
            width: parent.width
            spacing: Style.space(4)

            Button {
              width: Math.floor((parent.width - Style.space(8)) / 3)
              text: strings.t("open_entities")
              onClicked: root.launchKeel(2)
            }
            Button {
              width: Math.floor((parent.width - Style.space(8)) / 3)
              text: strings.t("open_trace")
              onClicked: root.launchKeel(3)
            }
            Button {
              width: Math.floor((parent.width - Style.space(8)) / 3)
              text: strings.t("open_reclaim")
              onClicked: root.launchKeel(5)
            }
          }
        }
      }
    }
  }
}
