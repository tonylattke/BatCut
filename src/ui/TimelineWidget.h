#pragma once

#include <QVector>
#include <QWidget>

// Línea de tiempo del corte: forma de onda de fondo, la zona elegida resaltada, dos asas
// (inicio y fin) que se arrastran y el cabezal de reproducción.
//   - Arrastrar un asa: cambia el inicio o el fin (rangeEdited).
//   - Clic o arrastre en cualquier otro punto: mueve el cabezal (seekRequested).
//   - Al pasar el ratón, un tooltip indica el tiempo de ese punto.
class TimelineWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TimelineWidget(QWidget *parent = nullptr);

    void setDuration(double seconds);
    void setRange(double start, double end);
    void setPosition(double seconds);
    void setPeaks(const QVector<float> &peaks, int binMs);   // vacío = sin forma de onda
    void setMessage(const QString &text);                     // texto en el centro ("Calculando…")

    double start() const { return m_start; }
    double end() const { return m_end; }

    QSize sizeHint() const override { return {600, 96}; }
    QSize minimumSizeHint() const override { return {200, 72}; }

Q_SIGNALS:
    void rangeEdited(double start, double end);
    void seekRequested(double seconds);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    enum class Drag { None, Start, End, Playhead };

    QRect track() const;
    double timeAt(double x) const;
    double xAt(double seconds) const;
    Drag handleAt(const QPointF &point) const;

    double m_duration = 0.0;
    double m_start = 0.0;
    double m_end = 0.0;
    double m_position = 0.0;
    QVector<float> m_peaks;
    int m_binMs = 20;
    QString m_message;
    Drag m_drag = Drag::None;
    Drag m_hover = Drag::None;
};
