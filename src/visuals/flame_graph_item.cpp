#include "flame_graph_item.h"

#include <QFont>
#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>
#include <algorithm>

FlameGraphItem::FlameGraphItem(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setAcceptHoverEvents(true);
    setAntialiasing(true);
}

void FlameGraphItem::setEngine(TraceEngine *e) {
    if (m_engine == e)
        return;
    if (m_engine)
        disconnect(m_engine, nullptr, this, nullptr);
    m_engine = e;
    if (m_engine) {
        connect(m_engine, &TraceEngine::flameChanged, this, [this] {
            resetZoom();
            update();
        });
    }
    update();
    emit engineChanged();
}

void FlameGraphItem::setSearchQuery(const QString &q) {
    if (m_search == q)
        return;
    m_search = q;
    update();
    emit filterChanged();
}

void FlameGraphItem::resetZoom() {
    m_zoomX0 = 0.0;
    m_zoomW = 1.0;
    m_zoomDepth = 0;
    update();
    emit zoomChanged();
}

void FlameGraphItem::zoomToFrame(double x0, double w, int depth) {
    m_zoomX0 = std::clamp(x0, 0.0, 1.0);
    m_zoomW = std::clamp(w, 0.0005, 1.0);
    m_zoomDepth = std::max(0, depth);
    update();
    emit zoomChanged();
}

QVariantList FlameGraphItem::zoomBreadcrumb() const {
    QVariantList trail;
    if (!m_engine || m_engine->frames().empty() || !zoomed())
        return trail;
    const double midX = m_zoomX0 + m_zoomW * 0.5;
    for (int d = 0; d <= m_zoomDepth; ++d) {
        for (const FlameFrame &f : m_engine->frames()) {
            if (f.depth == d && midX >= f.x0 && midX <= (f.x0 + f.w)) {
                QVariantMap m;
                m["name"] = f.name;
                m["x0"] = f.x0;
                m["w"] = f.w;
                m["depth"] = f.depth;
                trail.push_back(m);
                break;
            }
        }
    }
    return trail;
}

const FlameFrame *FlameGraphItem::frameAt(const QPointF &pt) const {
    if (!m_engine || m_engine->frames().empty() || width() <= 1 || height() <= 1)
        return nullptr;
    int maxD = 1;
    for (const FlameFrame &f : m_engine->frames())
        maxD = std::max(maxD, f.depth);
    const double rowH = std::clamp((height() - 12.0) / std::max(5, maxD + 1), 20.0, 32.0);
    const int depth = static_cast<int>((height() - 4.0 - pt.y()) / rowH);
    if (depth < 0)
        return nullptr;
    const double nx = m_zoomX0 + (pt.x() / width()) * m_zoomW;
    for (const FlameFrame &f : m_engine->frames()) {
        if (f.depth == depth && nx >= f.x0 && nx <= (f.x0 + f.w))
            return &f;
    }
    return nullptr;
}

void FlameGraphItem::hoverMoveEvent(QHoverEvent *event) {
    const FlameFrame *f = frameAt(event->position());
    int nextIdx = -1;
    QString next;
    QString nextName;
    double nextPct = 0.0;
    qint64 nextSamples = 0;
    if (f && m_engine && m_engine->totalSamples() > 0) {
        nextIdx = static_cast<int>(f - m_engine->frames().data());
        nextName = f->name;
        nextSamples = f->samples;
        nextPct = (f->samples * 100.0) / m_engine->totalSamples();
        next = QString("%1 — %2% (%3 samples)").arg(f->name).arg(nextPct, 0, 'f', 2).arg(f->samples);
    }
    if (m_hoveredIdx != nextIdx) {
        m_hoveredIdx = nextIdx;
        update();
    }
    if (m_hoveredText != next) {
        m_hoveredText = next;
        m_hoveredName = nextName;
        m_hoveredPct = nextPct;
        m_hoveredSamples = nextSamples;
        emit hoverChanged();
    }
}

void FlameGraphItem::hoverLeaveEvent(QHoverEvent *) {
    if (m_hoveredIdx != -1) {
        m_hoveredIdx = -1;
        update();
    }
    if (!m_hoveredText.isEmpty()) {
        m_hoveredText.clear();
        m_hoveredName.clear();
        m_hoveredPct = 0.0;
        m_hoveredSamples = 0;
        emit hoverChanged();
    }
}

void FlameGraphItem::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::RightButton) {
        resetZoom();
        return;
    }
    const FlameFrame *f = frameAt(event->position());
    if (f && m_engine && m_engine->totalSamples() > 0) {
        m_hoveredIdx = static_cast<int>(f - m_engine->frames().data());
        m_hoveredName = f->name;
        m_hoveredSamples = f->samples;
        m_hoveredPct = (f->samples * 100.0) / m_engine->totalSamples();
        m_hoveredText = QString("%1 — %2% (%3 samples)").arg(f->name).arg(m_hoveredPct, 0, 'f', 2).arg(f->samples);
        update();
        emit hoverChanged();
    }
}

void FlameGraphItem::mouseDoubleClickEvent(QMouseEvent *event) {
    if (const FlameFrame *f = frameAt(event->position())) {
        m_zoomX0 = f->x0;
        m_zoomW = std::max(0.0005, f->w);
        m_zoomDepth = f->depth;
        update();
        emit zoomChanged();
    }
}

namespace {
QColor blendColor(const QColor &a, const QColor &b, double t) {
    return QColor::fromRgbF(
        a.redF() * (1.0 - t) + b.redF() * t,
        a.greenF() * (1.0 - t) + b.greenF() * t,
        a.blueF() * (1.0 - t) + b.blueF() * t,
        a.alphaF() * (1.0 - t) + b.alphaF() * t);
}
} // namespace

void FlameGraphItem::paint(QPainter *painter) {
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->fillRect(boundingRect(), m_bgColor);
    if (!m_engine || m_engine->frames().empty())
        return;

    const double W = width();
    const double H = height();
    int maxD = 1;
    for (const FlameFrame &f : m_engine->frames())
        maxD = std::max(maxD, f.depth);
    const double rowH = std::clamp((H - 10.0) / std::max(6, maxD + 1), 22.0, 34.0);
    const QString q = m_search.trimmed().toLower();
    const bool lightBg = m_bgColor.lightness() > 128;

    QFont font = painter->font();
    font.setFamily(QStringLiteral("monospace"));
    font.setPixelSize(11);
    painter->setFont(font);

    const auto &frames = m_engine->frames();
    for (int idx = 0; idx < static_cast<int>(frames.size()); ++idx) {
        const FlameFrame &f = frames[idx];
        if (f.x0 + f.w < m_zoomX0 || f.x0 > m_zoomX0 + m_zoomW)
            continue;
        const double rx0 = std::max(0.0, (f.x0 - m_zoomX0) / m_zoomW * W);
        const double rx1 = std::min(W, (f.x0 + f.w - m_zoomX0) / m_zoomW * W);
        const double rw = rx1 - rx0;
        if (rw < 1.2)
            continue;
        const double ry = H - 4.0 - (f.depth + 1) * rowH;
        if (ry < -rowH)
            continue;

        const QString lower = f.name.toLower();
        const bool matched = !q.isEmpty() && lower.contains(q);
        const bool hovered = (idx == m_hoveredIdx);
        const uint h = qHash(f.name);

        // Restrained semantic architecture palette (cool structural base, warm wait/lock leaves, emerald compute leaves)
        QColor fill = m_baseColor;
        if (matched) {
            fill = m_accentColor;
        } else if (f.depth <= 1) {
            // Root & core tier foundation: deep architectural slate-indigo
            fill = blendColor(m_baseColor, m_bgColor, 0.28);
        } else if (lower.contains("on_cpu") || lower.contains("running") || lower.contains("render") || lower.contains("compile")) {
            fill = blendColor(m_okColor, m_baseColor, lightBg ? 0.32 : 0.42);
        } else if (f.depth >= maxD && (lower.contains("futex") || lower.contains("poll") || lower.contains("wait")
                                       || lower.contains("sched") || lower.contains("pipe") || lower.contains("lock")
                                       || lower.contains("suspend"))) {
            // Leaf wait-channels / blocking frames: subtle warm copper/amber accent so hotspots read immediately
            fill = blendColor(m_warnColor, m_baseColor, lightBg ? 0.28 : 0.46);
        } else if (lower.endsWith(".slice") || lower.endsWith(".scope") || lower.endsWith(".service")) {
            fill = blendColor(m_baseColor, m_bgColor, 0.12);
        }

        if (!matched) {
            const int delta = static_cast<int>(h % 20) - 10;
            fill = fill.lighter(100 + delta);
            if (hovered)
                fill = fill.lighter(114);
            fill.setAlphaF(f.depth < m_zoomDepth ? 0.42 : (hovered ? 0.98 : 0.90));
        }

        const QRectF box(rx0 + 0.8, ry + 1.0, std::max(1.0, rw - 1.6), rowH - 2.4);
        painter->setPen(hovered ? QPen(m_textColor, 1.1) : Qt::NoPen);
        painter->setBrush(fill);
        if (rw >= 6.0)
            painter->drawRoundedRect(box, 2.5, 2.5);
        else
            painter->fillRect(box, fill);
        painter->setBrush(Qt::NoBrush);

        if (rw > 40.0) {
            const double luma = 0.299 * fill.redF() + 0.587 * fill.greenF() + 0.114 * fill.blueF();
            painter->setPen(luma < 0.62 ? QColor("#f6f7fb") : QColor("#181b22"));
            const QString elided = painter->fontMetrics().elidedText(f.name, Qt::ElideRight, static_cast<int>(rw - 10.0));
            painter->drawText(box.adjusted(5.0, 0.0, -5.0, 0.0), Qt::AlignLeft | Qt::AlignVCenter, elided);
        }
    }
}
