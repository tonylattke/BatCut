#pragma once

#include <QObject>
#include <QVector>

class QProcess;

// Forma de onda de la primera pista de audio de un archivo: el pico de cada tramo de
// 20 ms, entre 0 y 1. ffmpeg decodifica el audio a PCM mono de 8 kHz (basta para los
// picos y es rápido incluso con vídeos largos) y los picos llegan poco a poco.
class Waveform : public QObject
{
    Q_OBJECT
public:
    static constexpr int kBinMs = 20;

    explicit Waveform(QObject *parent = nullptr);
    ~Waveform() override;

    void start(const QString &path);
    void stop();
    bool isRunning() const { return m_process != nullptr; }

    // Picos normalizados (el mayor vale 1)
    const QVector<float> &peaks() const { return m_peaks; }

Q_SIGNALS:
    void updated();                 // hay picos nuevos (como mucho unas 10 veces por segundo)
    void finished(bool ok);

private:
    void readSamples();
    void normalize();

    QProcess *m_process = nullptr;
    QVector<float> m_raw;           // picos sin normalizar
    QVector<float> m_peaks;
    float m_max = 0.0f;
    float m_binPeak = 0.0f;
    int m_binCount = 0;
    QByteArray m_pending;           // byte suelto de una muestra partida
    qint64 m_lastEmit = 0;
};
