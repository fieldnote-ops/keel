#include "signal_field_item.h"

#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QVariantMap>
#include <algorithm>

SignalFieldItem::SignalFieldItem(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
}

void SignalFieldItem::setSeries(const QVariantList &s) {
    m_series = s;
    update();
    emit seriesChanged();
}

void SignalFieldItem::setAccentColor(const QColor &c) { if (m_accent != c) { m_accent = c; update(); emit styleChanged(); } }
void SignalFieldItem::setSecondaryColor(const QColor &c) { if (m_secondary != c) { m_secondary = c; update(); emit styleChanged(); } }
void SignalFieldItem::setMutedColor(const QColor &c) { if (m_muted != c) { m_muted = c; update(); emit styleChanged(); } }
void SignalFieldItem::setGridColor(const QColor &c) { if (m_grid != c) { m_grid = c; update(); emit styleChanged(); } }
void SignalFieldItem::setTextColor(const QColor &c) { if (m_text != c) { m_text = c; update(); emit styleChanged(); } }

void SignalFieldItem::paint(QPainter *painter) {
    painter->setRenderHint(QPainter::Antialiasing, true);
    const double W = width();
    const double H = height();
    const int n = m_series.size();
    if (n <= 0 || W < 40 || H < 30)
        return;

    const int cols = (n >= 16) ? 2 : 1;
    const int rows = (n + cols - 1) / cols;
    const double colGap = 16.0;
    const double cellW = (W - (cols - 1) * colGap) / cols;
    const double cellH = H / std::max(1, rows);

    QFont labelFont = painter->font();
    labelFont.setFamily(QStringLiteral("monospace"));
    labelFont.setPixelSize(std::clamp(static_cast<int>(cellH * 0.48), 9, 11));
    painter->setFont(labelFont);

    for (int i = 0; i < n; ++i) {
        const QVariantMap item = m_series[i].toMap();
        const int col = i / rows;
        const int row = i % rows;
        const double x0 = col * (cellW + colGap);
        const double y0 = row * cellH;
        const QString tier = item.value("tier").toString();
        const int cpuId = item.value("cpu").toInt();
        const double busy = item.value("busy").toDouble();
        const QVariantList trace = item.value("trace").toList();
        const int recorded = std::clamp(item.value("samples", trace.size()).toInt(), 1, std::max(1, static_cast<int>(trace.size())));

        QColor stroke = m_accent;
        QString shortTier = QStringLiteral("P");
        if (tier == "E") {
            stroke = m_secondary;
            shortTier = QStringLiteral("E");
        } else if (tier == "LP-E") {
            stroke = m_muted;
            shortTier = QStringLiteral("L");
        }

        // Vertically center the waveform plot box inside cellH so fullscreen tall rows never detach from labels!
        const double plotLeft = x0 + 42.0;
        const double plotRight = x0 + cellW - 38.0;
        const double plotW = std::max(12.0, plotRight - plotLeft);
        const double plotH = std::clamp(cellH - 8.0, 10.0, 22.0);
        const double plotTop = y0 + (cellH - plotH) * 0.5;
        const double baseLineY = plotTop + plotH;
        const double midLineY = baseLineY - plotH * 0.5;

        // Tier micro-accent pill on the left edge (clamped height so fullscreen never stretches into needles)
        const double pillH = std::clamp(cellH * 0.44, 8.0, 14.0);
        QColor barCol = stroke;
        barCol.setAlphaF(busy >= 20.0 ? 0.95 : 0.42);
        painter->setPen(Qt::NoPen);
        painter->setBrush(barCol);
        painter->drawRoundedRect(QRectF(x0, y0 + (cellH - pillH) * 0.5, 2.5, pillH), 1.25, 1.25);
        painter->setBrush(Qt::NoBrush);

        // Compact monospace core label (P0..P11, E12..E19, L20..L21)
        painter->setPen(busy >= 50.0 ? m_text : m_muted);
        painter->drawText(QRectF(x0 + 7.0, y0, 34.0, cellH), Qt::AlignLeft | Qt::AlignVCenter,
                          QString("%1%2").arg(shortTier).arg(cpuId));

        // Subtle 50% calibration guide + calibrated baseline
        QColor midGuide = m_grid;
        midGuide.setAlphaF(0.28);
        QPen dashPen(midGuide, 0.75, Qt::DotLine);
        painter->setPen(dashPen);
        painter->drawLine(QPointF(plotLeft, midLineY), QPointF(plotRight, midLineY));

        QColor baseCol = m_grid;
        baseCol.setAlphaF(0.65);
        painter->setPen(QPen(baseCol, 1.0));
        painter->drawLine(QPointF(plotLeft, baseLineY), QPointF(plotRight, baseLineY));

        // Smooth right-anchored oscilloscope waveform (sweeps in from right with zero fake startup flatline!)
        if (!trace.isEmpty()) {
            const int m = trace.size();
            const int startIdx = std::max(0, m - recorded);
            const double stepX = (m > 1) ? (plotW / (m - 1)) : plotW;
            QPointF lastPt(plotRight, baseLineY - std::clamp(trace.last().toDouble() / 100.0, 0.0, 1.0) * plotH);

            if (recorded >= 2) {
                QPainterPath linePath;
                QPainterPath fillPath;
                QPointF prevPt;
                const double firstX = plotLeft + stepX * startIdx;
                for (int k = startIdx; k < m; ++k) {
                    const double v = std::clamp(trace[k].toDouble() / 100.0, 0.0, 1.0);
                    const double px = plotLeft + stepX * k;
                    const double py = baseLineY - v * plotH;
                    const QPointF curPt(px, py);
                    if (k == startIdx) {
                        linePath.moveTo(curPt);
                        fillPath.moveTo(firstX, baseLineY);
                        fillPath.lineTo(curPt);
                    } else {
                        const QPointF mid((prevPt.x() + curPt.x()) * 0.5, (prevPt.y() + curPt.y()) * 0.5);
                        linePath.quadTo(prevPt, mid);
                        fillPath.quadTo(prevPt, mid);
                    }
                    prevPt = curPt;
                    lastPt = curPt;
                }
                linePath.lineTo(lastPt);
                fillPath.lineTo(lastPt);
                fillPath.lineTo(plotRight, baseLineY);
                fillPath.closeSubpath();

                QLinearGradient grad(plotLeft, baseLineY - plotH, plotLeft, baseLineY);
                QColor topWash = stroke;
                topWash.setAlphaF(0.28);
                QColor botWash = stroke;
                botWash.setAlphaF(0.01);
                grad.setColorAt(0.0, topWash);
                grad.setColorAt(1.0, botWash);
                painter->fillPath(fillPath, grad);

                QPen wavePen(stroke, busy >= 50.0 ? 1.55 : 1.25);
                wavePen.setCapStyle(Qt::RoundCap);
                wavePen.setJoinStyle(Qt::RoundJoin);
                painter->setPen(wavePen);
                painter->drawPath(linePath);
            }

            // Live phosphor head dot when core has non-zero activity
            if (busy >= 1.0) {
                QColor halo = stroke;
                halo.setAlphaF(0.26);
                painter->setPen(Qt::NoPen);
                painter->setBrush(halo);
                painter->drawEllipse(lastPt, 4.0, 4.0);
                painter->setBrush(stroke);
                painter->drawEllipse(lastPt, 2.0, 2.0);
                painter->setBrush(Qt::NoBrush);
            }
        }

        // Right-aligned tabular percentage
        QColor pctCol = (busy >= 65.0) ? stroke : (busy >= 5.0 ? m_text : m_muted);
        painter->setPen(pctCol);
        painter->drawText(QRectF(plotRight + 4.0, y0, 34.0, cellH), Qt::AlignRight | Qt::AlignVCenter,
                          QString("%1%").arg(busy, 0, 'f', 0));
    }
}
