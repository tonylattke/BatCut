#include "TimelineWidget.h"

#include "Theme.h"
#include "core/Formats.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

#include <algorithm>
#include <cmath>

namespace {
constexpr int kMargin = 10;        // hueco a los lados para que las asas no se corten
constexpr int kRulerHeight = 16;   // franja inferior con las marcas de tiempo
constexpr int kGrab = 7;           // píxeles alrededor de un asa en los que se puede agarrar
constexpr double kMinCut = 0.05;   // el corte más corto que acepta el motor

// Paso de las marcas de la regla para que queden a unos 80 px como mínimo
double tickStep(double duration, int width)
{
    static const double steps[] = {0.1, 0.25, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600};
    for (double step : steps)
        if (duration / step * 80.0 <= width)
            return step;
    return 7200;
}
} // namespace

TimelineWidget::TimelineWidget(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    // Al hacer clic toma el foco: así un campo de números deja de quedarse las flechas y los
    // atajos del editor (←/→, Espacio, I/O) vuelven a funcionar
    setFocusPolicy(Qt::ClickFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(96);
}

void TimelineWidget::setDuration(double seconds)
{
    m_duration = std::max(0.0, seconds);
    update();
}

void TimelineWidget::setRange(double start, double end)
{
    m_start = start;
    m_end = end;
    update();
}

void TimelineWidget::setPosition(double seconds)
{
    if (std::abs(seconds - m_position) < 1e-4)
        return;
    m_position = seconds;
    update();
}

void TimelineWidget::setPeaks(const QVector<float> &peaks, int binMs)
{
    m_peaks = peaks;
    m_binMs = std::max(1, binMs);
    update();
}

void TimelineWidget::setMessage(const QString &text)
{
    m_message = text;
    update();
}

QRect TimelineWidget::track() const
{
    return QRect(kMargin, 4, std::max(1, width() - 2 * kMargin), height() - kRulerHeight - 8);
}

double TimelineWidget::timeAt(double x) const
{
    const QRect t = track();
    if (m_duration <= 0)
        return 0.0;
    return std::clamp((x - t.left()) / double(t.width()), 0.0, 1.0) * m_duration;
}

double TimelineWidget::xAt(double seconds) const
{
    const QRect t = track();
    if (m_duration <= 0)
        return t.left();
    return t.left() + std::clamp(seconds / m_duration, 0.0, 1.0) * t.width();
}

TimelineWidget::Drag TimelineWidget::handleAt(const QPointF &point) const
{
    if (m_duration <= 0)
        return Drag::None;
    const double startDistance = std::abs(point.x() - xAt(m_start));
    const double endDistance = std::abs(point.x() - xAt(m_end));
    // Con las dos asas juntas gana la más cercana; si empatan, la que deja el corte abierto
    if (startDistance <= kGrab || endDistance <= kGrab) {
        if (startDistance < endDistance)
            return Drag::Start;
        if (endDistance < startDistance)
            return Drag::End;
        return point.x() < xAt(m_start) ? Drag::Start : Drag::End;
    }
    return Drag::None;
}

void TimelineWidget::paintEvent(QPaintEvent *)
{
    const Theme::Colors &c = Theme::colors();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(rect(), c.backgroundAlt);

    const QRect t = track();
    p.fillRect(t, c.background);
    const int mid = t.center().y();

    const bool hasRange = m_duration > 0 && m_end > m_start;
    const int startX = int(std::lround(xAt(m_start)));
    const int endX = int(std::lround(xAt(m_end)));

    // Zona del corte
    if (hasRange) {
        QColor fill = c.accent;
        fill.setAlpha(38);
        p.fillRect(QRect(QPoint(startX, t.top()), QPoint(endX, t.bottom())), fill);
    }

    // Forma de onda: un trazo vertical por píxel con el pico de los tramos que abarca
    if (!m_peaks.isEmpty() && m_duration > 0) {
        const double binsPerPixel = (m_duration * 1000.0 / m_binMs) / t.width();
        const int halfHeight = t.height() / 2 - 3;
        QColor outside = c.muted;
        outside.setAlpha(150);
        for (int i = 0; i < t.width(); ++i) {
            const qsizetype first = qsizetype(i * binsPerPixel);
            const qsizetype last = std::max(first + 1, qsizetype((i + 1) * binsPerPixel));
            if (first >= m_peaks.size())
                break;
            float peak = 0.0f;
            for (qsizetype b = first; b < last && b < m_peaks.size(); ++b)
                peak = std::max(peak, m_peaks[b]);
            const int half = std::max(1, int(peak * halfHeight));
            const int x = t.left() + i;
            p.setPen(hasRange && x >= startX && x <= endX ? c.foreground : outside);
            p.drawLine(x, mid - half, x, mid + half);
        }
    } else {
        p.setPen(c.border);
        p.drawLine(t.left(), mid, t.right(), mid);
    }

    // Regla con marcas de tiempo
    if (m_duration > 0) {
        const double step = tickStep(m_duration, t.width());
        QFont small = font();
        small.setPointSizeF(std::max(6.5, small.pointSizeF() * 0.8));
        p.setFont(small);
        const int rulerTop = height() - kRulerHeight;
        for (double s = 0; s <= m_duration + 1e-6; s += step) {
            const int x = int(std::lround(xAt(s)));
            p.setPen(c.border);
            p.drawLine(x, rulerTop - 2, x, rulerTop + 2);
            QString label = Formats::formatClock(s);
            if (step >= 1)
                label.chop(3);   // sin centésimas cuando las marcas van de segundo en segundo o más
            const int w = p.fontMetrics().horizontalAdvance(label);
            if (x + w / 2 > width() - 2)
                continue;
            p.setPen(c.muted);
            p.drawText(QRect(x - w / 2 - 2, rulerTop, w + 4, kRulerHeight), Qt::AlignCenter, label);
        }
    }

    // Asas del corte: barras del color de acento con una pestaña arriba
    if (hasRange) {
        p.setRenderHint(QPainter::Antialiasing, true);
        for (Drag which : {Drag::Start, Drag::End}) {
            const int x = which == Drag::Start ? startX : endX;
            const bool active = m_drag == which || m_hover == which;
            QColor color = c.accent;
            if (!active)
                color = color.darker(108);
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawRect(QRectF(x - 1.5, t.top(), 3, t.height()));
            QPainterPath tab;
            const double dir = which == Drag::Start ? 1.0 : -1.0;
            tab.moveTo(x - 1.5 * dir, t.top());
            tab.lineTo(x + 9 * dir, t.top());
            tab.lineTo(x + 9 * dir, t.top() + 8);
            tab.lineTo(x - 1.5 * dir, t.top() + 14);
            tab.closeSubpath();
            p.drawPath(tab);
        }
        p.setRenderHint(QPainter::Antialiasing, false);
    }

    // Cabezal de reproducción
    if (m_duration > 0) {
        const int x = int(std::lround(xAt(m_position)));
        p.setPen(QPen(Qt::white, 1));
        p.drawLine(x, t.top() - 2, x, t.bottom() + 2);
    }

    if (!m_message.isEmpty()) {
        p.setPen(c.muted);
        p.setFont(font());
        p.drawText(t, Qt::AlignCenter, m_message);
    }
}

void TimelineWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || m_duration <= 0) {
        event->ignore();
        return;
    }
    m_drag = handleAt(event->position());
    if (m_drag == Drag::None) {
        m_drag = Drag::Playhead;
        Q_EMIT seekRequested(timeAt(event->position().x()));
    }
    update();
}

void TimelineWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (m_duration <= 0)
        return;
    const double time = timeAt(event->position().x());
    switch (m_drag) {
    case Drag::Start: {
        const double start = std::clamp(time, 0.0, std::max(0.0, m_end - kMinCut));
        m_start = start;
        Q_EMIT rangeEdited(m_start, m_end);
        break;
    }
    case Drag::End: {
        const double end = std::clamp(time, std::min(m_duration, m_start + kMinCut), m_duration);
        m_end = end;
        Q_EMIT rangeEdited(m_start, m_end);
        break;
    }
    case Drag::Playhead:
        Q_EMIT seekRequested(time);
        break;
    case Drag::None: {
        const Drag hover = handleAt(event->position());
        if (hover != m_hover) {
            m_hover = hover;
            setCursor(hover == Drag::None ? Qt::PointingHandCursor : Qt::SizeHorCursor);
        }
        break;
    }
    }
    QToolTip::showText(event->globalPosition().toPoint(), Formats::formatClock(time), this);
    update();
}

void TimelineWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_drag = Drag::None;
        update();
    }
}

void TimelineWidget::leaveEvent(QEvent *)
{
    m_hover = Drag::None;
    update();
}
