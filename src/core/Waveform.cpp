#include "Waveform.h"

#include "FfmpegTools.h"

#include <QDateTime>
#include <QProcess>
#include <QtEndian>

#include <algorithm>
#include <cmath>

namespace {
// 8 kHz conserva los picos de los agudos (platillos, eses) y sigue siendo rápido
constexpr int kSampleRate = 8000;
constexpr int kSamplesPerBin = kSampleRate * Waveform::kBinMs / 1000;   // 160
} // namespace

Waveform::Waveform(QObject *parent)
    : QObject(parent)
{
}

Waveform::~Waveform()
{
    stop();
}

void Waveform::start(const QString &path)
{
    stop();
    m_raw.clear();
    m_peaks.clear();
    m_max = 0.0f;
    m_binPeak = 0.0f;
    m_binCount = 0;
    m_pending.clear();
    m_lastEmit = 0;
    Q_EMIT updated();

    const QString program = FfmpegTools::ffmpeg();
    if (program.isEmpty()) {
        Q_EMIT finished(false);
        return;
    }
    m_process = new QProcess(this);
    FfmpegTools::prepare(m_process);
    m_process->setReadChannel(QProcess::StandardOutput);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &Waveform::readSamples);
    connect(m_process, &QProcess::readyReadStandardError, this, [this] { m_process->readAllStandardError(); });
    connect(m_process, &QProcess::finished, this, [this] {
        readSamples();
        if (m_binCount > 0) {
            m_raw.append(m_binPeak);
            m_max = std::max(m_max, m_binPeak);
            m_binCount = 0;
        }
        const bool ok = m_process->exitStatus() == QProcess::NormalExit && m_process->exitCode() == 0 && !m_raw.isEmpty();
        m_process->deleteLater();
        m_process = nullptr;
        normalize();
        Q_EMIT updated();
        Q_EMIT finished(ok);
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_process->deleteLater();
        m_process = nullptr;
        Q_EMIT finished(false);
    });
    m_process->start(program, {QStringLiteral("-hide_banner"), QStringLiteral("-nostdin"), QStringLiteral("-v"),
                               QStringLiteral("error"), QStringLiteral("-i"), path, QStringLiteral("-map"),
                               QStringLiteral("0:a:0"), QStringLiteral("-vn"), QStringLiteral("-sn"), QStringLiteral("-dn"),
                               QStringLiteral("-ac"), QStringLiteral("1"), QStringLiteral("-ar"),
                               QString::number(kSampleRate), QStringLiteral("-f"), QStringLiteral("s16le"),
                               QStringLiteral("pipe:1")});
}

void Waveform::stop()
{
    if (!m_process)
        return;
    m_process->disconnect(this);
    m_process->kill();
    m_process->waitForFinished(2000);
    delete m_process;
    m_process = nullptr;
}

void Waveform::readSamples()
{
    if (!m_process)
        return;
    QByteArray data = m_pending + m_process->readAllStandardOutput();
    const qsizetype usable = data.size() - (data.size() % 2);
    m_pending = data.mid(usable);
    const auto *bytes = reinterpret_cast<const uchar *>(data.constData());
    for (qsizetype i = 0; i < usable; i += 2) {
        const float sample = std::abs(float(qFromLittleEndian<qint16>(bytes + i))) / 32768.0f;
        m_binPeak = std::max(m_binPeak, sample);
        if (++m_binCount == kSamplesPerBin) {
            m_raw.append(m_binPeak);
            m_max = std::max(m_max, m_binPeak);
            m_binPeak = 0.0f;
            m_binCount = 0;
        }
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_lastEmit >= 100) {
        m_lastEmit = now;
        normalize();
        Q_EMIT updated();
    }
}

void Waveform::normalize()
{
    m_peaks.resize(m_raw.size());
    // Un audio muy bajo también se ve: se escala al pico más alto (sin amplificar el silencio)
    const float scale = m_max > 0.001f ? 1.0f / m_max : 0.0f;
    for (qsizetype i = 0; i < m_raw.size(); ++i)
        m_peaks[i] = m_raw[i] * scale;
}
