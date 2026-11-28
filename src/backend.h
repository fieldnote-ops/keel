#pragma once

#include "atlas/atlas_knowledge.h"
#include "probes/entity_probe.h"
#include "probes/hardware_probe.h"
#include "probes/sys_probe.h"
#include "profiling/trace_engine.h"
#include "reclaim/reclaim_engine.h"

#include <QObject>
#include <QTimer>

// Central coordinator managing focus/visibility gating (0 Hz when unfocused!)
// and adaptive per-workspace sampling cadences.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(SysProbe *sys READ sys CONSTANT)
    Q_PROPERTY(EntityProbe *entities READ entities CONSTANT)
    Q_PROPERTY(HardwareProbe *hardware READ hardware CONSTANT)
    Q_PROPERTY(TraceEngine *trace READ trace CONSTANT)
    Q_PROPERTY(ReclaimEngine *reclaim READ reclaim CONSTANT)
    Q_PROPERTY(AtlasKnowledge *atlas READ atlas CONSTANT)

    Q_PROPERTY(int currentWorkspace READ currentWorkspace WRITE setCurrentWorkspace NOTIFY workspaceChanged)
    Q_PROPERTY(int siliconSubTab READ siliconSubTab WRITE setSiliconSubTab NOTIFY siliconSubTabChanged)
    Q_PROPERTY(bool windowActive READ windowActive WRITE setWindowActive NOTIFY activeChanged)
    Q_PROPERTY(bool xrayOpen READ xrayOpen WRITE setXrayOpen NOTIFY xrayChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(QString toast READ toast NOTIFY toastChanged)

public:
    explicit Backend(int initialPage = 0, const QString &initialQuery = {}, QObject *parent = nullptr);

    SysProbe *sys() { return &m_sys; }
    EntityProbe *entities() { return &m_entities; }
    HardwareProbe *hardware() { return &m_hardware; }
    TraceEngine *trace() { return &m_trace; }
    ReclaimEngine *reclaim() { return &m_reclaim; }
    AtlasKnowledge *atlas() { return &m_atlas; }

    int currentWorkspace() const { return m_workspace; }
    void setCurrentWorkspace(int ws);

    int siliconSubTab() const { return m_siliconSubTab; }
    void setSiliconSubTab(int tab);

    bool windowActive() const { return m_windowActive; }
    void setWindowActive(bool active);

    bool xrayOpen() const { return m_xrayOpen; }
    void setXrayOpen(bool open);

    bool paused() const { return m_paused; }
    void setPaused(bool p);

    QString toast() const { return m_toast; }

    Q_INVOKABLE void openXray(const QString &topic);
    Q_INVOKABLE void copyText(const QString &text, bool chinese = false);
    Q_INVOKABLE void focusEntity(const QString &query);
    Q_INVOKABLE void jumpTo(int workspace, int siliconSub = 0);
    Q_INVOKABLE void forceRefreshCurrent();

signals:
    void workspaceChanged();
    void siliconSubTabChanged();
    void activeChanged();
    void xrayChanged();
    void pausedChanged();
    void toastChanged();

private:
    void onFastTick();
    void updateTimerState();
    void showToast(const QString &msg);

    SysProbe m_sys;
    EntityProbe m_entities;
    HardwareProbe m_hardware;
    TraceEngine m_trace;
    ReclaimEngine m_reclaim;
    AtlasKnowledge m_atlas;

    QTimer m_timer;
    QTimer m_toastTimer;
    int m_tickCounter = 0;
    int m_workspace = 0;
    int m_siliconSubTab = 0;
    bool m_windowActive = true;
    bool m_xrayOpen = false;
    bool m_paused = false;
    QString m_toast;
};
