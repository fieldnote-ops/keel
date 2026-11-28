#pragma once

#include "../profiling/trace_engine.h"
#include <QColor>
#include <QQuickPaintedItem>
#include <QString>

// Interactive zoomable, searchable, hoverable Flame Graph canvas rendered on Qt SceneGraph.
class FlameGraphItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(TraceEngine *engine READ engine WRITE setEngine NOTIFY engineChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)
    Q_PROPERTY(QString hoveredText READ hoveredText NOTIFY hoverChanged)
    Q_PROPERTY(QString hoveredName READ hoveredName NOTIFY hoverChanged)
    Q_PROPERTY(double hoveredPct READ hoveredPct NOTIFY hoverChanged)
    Q_PROPERTY(qint64 hoveredSamples READ hoveredSamples NOTIFY hoverChanged)
    Q_PROPERTY(bool zoomed READ zoomed NOTIFY zoomChanged)
    Q_PROPERTY(QVariantList zoomBreadcrumb READ zoomBreadcrumb NOTIFY zoomChanged)
    Q_PROPERTY(QColor baseColor READ baseColor WRITE setBaseColor NOTIFY styleChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY styleChanged)
    Q_PROPERTY(QColor warnColor READ warnColor WRITE setWarnColor NOTIFY styleChanged)
    Q_PROPERTY(QColor okColor READ okColor WRITE setOkColor NOTIFY styleChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY styleChanged)
    Q_PROPERTY(QColor bgColor READ bgColor WRITE setBgColor NOTIFY styleChanged)

public:
    explicit FlameGraphItem(QQuickItem *parent = nullptr);

    TraceEngine *engine() const { return m_engine; }
    void setEngine(TraceEngine *e);

    QString searchQuery() const { return m_search; }
    void setSearchQuery(const QString &q);

    QString hoveredText() const { return m_hoveredText; }
    QString hoveredName() const { return m_hoveredName; }
    double hoveredPct() const { return m_hoveredPct; }
    qint64 hoveredSamples() const { return m_hoveredSamples; }
    bool zoomed() const { return m_zoomW < 0.999; }
    QVariantList zoomBreadcrumb() const;

    QColor baseColor() const { return m_baseColor; }
    void setBaseColor(const QColor &c) { m_baseColor = c; update(); emit styleChanged(); }
    QColor accentColor() const { return m_accentColor; }
    void setAccentColor(const QColor &c) { m_accentColor = c; update(); emit styleChanged(); }
    QColor warnColor() const { return m_warnColor; }
    void setWarnColor(const QColor &c) { m_warnColor = c; update(); emit styleChanged(); }
    QColor okColor() const { return m_okColor; }
    void setOkColor(const QColor &c) { m_okColor = c; update(); emit styleChanged(); }
    QColor textColor() const { return m_textColor; }
    void setTextColor(const QColor &c) { m_textColor = c; update(); emit styleChanged(); }
    QColor bgColor() const { return m_bgColor; }
    void setBgColor(const QColor &c) { m_bgColor = c; update(); emit styleChanged(); }

    Q_INVOKABLE void resetZoom();
    Q_INVOKABLE void zoomToFrame(double x0, double w, int depth);

    void paint(QPainter *painter) override;

protected:
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

signals:
    void engineChanged();
    void filterChanged();
    void hoverChanged();
    void zoomChanged();
    void styleChanged();

private:
    const FlameFrame *frameAt(const QPointF &pt) const;

    TraceEngine *m_engine = nullptr;
    QString m_search;
    QString m_hoveredText;
    QString m_hoveredName;
    double m_hoveredPct = 0.0;
    qint64 m_hoveredSamples = 0;
    int m_hoveredIdx = -1;
    double m_zoomX0 = 0.0;
    double m_zoomW = 1.0;
    int m_zoomDepth = 0;

    QColor m_baseColor{"#3d59a1"};
    QColor m_accentColor{"#ff9e64"};
    QColor m_warnColor{"#e0af68"};
    QColor m_okColor{"#73daca"};
    QColor m_textColor{"#f0f2f8"};
    QColor m_bgColor{"#161821"};
};
