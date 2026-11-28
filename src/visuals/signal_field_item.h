#pragma once

#include <QColor>
#include <QQuickPaintedItem>
#include <QVariantList>

// Zero-churn C++ QQuickPaintedItem rendering per-thread hybrid CPU waveforms
// (grouped P / E / LP-E) with sub-pixel anti-aliased hairlines.
class SignalFieldItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantList series READ series WRITE setSeries NOTIFY seriesChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY styleChanged)
    Q_PROPERTY(QColor secondaryColor READ secondaryColor WRITE setSecondaryColor NOTIFY styleChanged)
    Q_PROPERTY(QColor mutedColor READ mutedColor WRITE setMutedColor NOTIFY styleChanged)
    Q_PROPERTY(QColor gridColor READ gridColor WRITE setGridColor NOTIFY styleChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY styleChanged)

public:
    explicit SignalFieldItem(QQuickItem *parent = nullptr);

    QVariantList series() const { return m_series; }
    void setSeries(const QVariantList &s);

    QColor accentColor() const { return m_accent; }
    void setAccentColor(const QColor &c);
    QColor secondaryColor() const { return m_secondary; }
    void setSecondaryColor(const QColor &c);
    QColor mutedColor() const { return m_muted; }
    void setMutedColor(const QColor &c);
    QColor gridColor() const { return m_grid; }
    void setGridColor(const QColor &c);
    QColor textColor() const { return m_text; }
    void setTextColor(const QColor &c);

    void paint(QPainter *painter) override;

signals:
    void seriesChanged();
    void styleChanged();

private:
    QVariantList m_series;
    QColor m_accent{"#7aa2f7"};
    QColor m_secondary{"#7dcfff"};
    QColor m_muted{"#79829d"};
    QColor m_grid{"#2a2e3f"};
    QColor m_text{"#e4e7f2"};
};
