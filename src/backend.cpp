#include "backend.h"

#include <QClipboard>
#include <QGuiApplication>
#include <algorithm>

Backend::Backend(int initialPage, const QString &initialQuery, QObject *parent)
    : QObject(parent),
      m_entities(&m_sys),
      m_trace(&m_sys),
      m_atlas(&m_sys, &m_hardware),
      m_workspace(std::clamp(initialPage, 0, 5)) {
    if (!initialQuery.isEmpty()) {
        m_entities.setFilterQuery(initialQuery);
        m_workspace = 1;
    }

    connect(&m_entities, &EntityProbe::actionFeedback, this, [this] { showToast(m_entities.lastActionMessage()); });
    connect(&m_hardware, &HardwareProbe::actionFinished, this, [this] { showToast(m_hardware.actionStatus()); });
    connect(&m_reclaim, &ReclaimEngine::actionCompleted, this, [this](const QString &msg) { showToast(msg); });

    m_toastTimer.setSingleShot(true);
    m_toastTimer.setInterval(4000);
    connect(&m_toastTimer, &QTimer::timeout, this, [this] {
        if (!m_toast.isEmpty()) {
            m_toast.clear();
            emit toastChanged();
        }
    });

    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &Backend::onFastTick);
    updateTimerState();
}

void Backend::setSiliconSubTab(int tab) {
    tab = std::clamp(tab, 0, 1);
    if (m_siliconSubTab == tab)
        return;
    m_siliconSubTab = tab;
    emit siliconSubTabChanged();
}

void Backend::setCurrentWorkspace(int ws) {
    ws = std::clamp(ws, 0, 5);
    if (m_workspace == ws)
        return;
    m_workspace = ws;

    // Update default X-Ray topic contextually on workspaces 0..4; preserve active topic when jumping into [6] Atlas!
    if (ws < 5) {
        static const char *kDefaultTopics[5] = {
            "pulse.psi", "entity.coalition", "trace.flame", "hw.peripherals", "reclaim.btrfs"
        };
        m_atlas.setCurrentTopic(QString::fromLatin1(kDefaultTopics[ws]));
    } else {
        m_atlas.refreshLiveBindings();
    }

    if (ws == 1)
        m_entities.refresh();
    else if (ws == 2)
        m_trace.refreshAux();
    else if (ws == 3)
        m_hardware.refresh();

    emit workspaceChanged();
}

void Backend::setWindowActive(bool active) {
    if (m_windowActive == active)
        return;
    m_windowActive = active;
    updateTimerState();
    if (active && !m_paused)
        onFastTick();
    emit activeChanged();
}

void Backend::setXrayOpen(bool open) {
    if (m_xrayOpen == open)
        return;
    m_xrayOpen = open;
    if (open)
        m_atlas.refreshLiveBindings();
    emit xrayChanged();
}

void Backend::setPaused(bool p) {
    if (m_paused == p)
        return;
    m_paused = p;
    updateTimerState();
    emit pausedChanged();
}

void Backend::openXray(const QString &topic) {
    if (!topic.isEmpty())
        m_atlas.setCurrentTopic(topic);
    m_atlas.refreshLiveBindings();
    setXrayOpen(true);
}

void Backend::copyText(const QString &text, bool chinese) {
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        const QString prefix = chinese ? QStringLiteral("已复制到剪贴板：") : QStringLiteral("Copied to clipboard: ");
        showToast(prefix + text.left(54));
    }
}

void Backend::focusEntity(const QString &query) {
    m_entities.setFilterQuery(query);
    setCurrentWorkspace(1);
}

void Backend::jumpTo(int workspace, int siliconSub) {
    if (workspace == 3)
        setSiliconSubTab(siliconSub);
    setCurrentWorkspace(workspace);
}

void Backend::forceRefreshCurrent() {
    m_sys.sample();
    if (m_workspace == 1) m_entities.refresh();
    else if (m_workspace == 2) m_trace.refreshAux();
    else if (m_workspace == 3) m_hardware.refresh();
    else if (m_workspace == 4) m_reclaim.scan();
    m_atlas.refreshLiveBindings();
}

void Backend::updateTimerState() {
    const bool shouldRun = m_windowActive && !m_paused;
    if (shouldRun && !m_timer.isActive())
        m_timer.start();
    else if (!shouldRun && m_timer.isActive())
        m_timer.stop();
}

void Backend::onFastTick() {
    ++m_tickCounter;
    m_sys.sample();

    // Tiered cadence: sample process/unit table gently on Pulse (5s) or actively on Entities (2s)
    if (m_workspace == 1 && (m_tickCounter % 2 == 0))
        m_entities.refresh();
    else if (m_workspace == 0 && (m_tickCounter % 5 == 0))
        m_entities.refresh();
    else if (m_workspace == 3 && (m_tickCounter % 5 == 0))
        m_hardware.refresh();

    if (m_xrayOpen || m_workspace == 5)
        m_atlas.refreshLiveBindings();
}

void Backend::showToast(const QString &msg) {
    if (msg.isEmpty())
        return;
    m_toast = msg;
    m_toastTimer.start();
    emit toastChanged();
}
