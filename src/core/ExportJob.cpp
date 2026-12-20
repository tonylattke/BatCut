#include "ExportJob.h"

#include "FfmpegTools.h"
#include "Text.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

namespace {

double parseFfmpegTime(const QByteArray &value)
{
    // "00:01:02.345678" o "N/A"
    const QList<QByteArray> parts = value.trimmed().split(':');
    if (parts.size() != 3)
        return 0.0;
    bool okH = false, okM = false, okS = false;
    const double h = parts[0].toDouble(&okH);
    const double m = parts[1].toDouble(&okM);
    const double s = parts[2].toDouble(&okS);
    return okH && okM && okS ? h * 3600.0 + m * 60.0 + s : 0.0;
}

} // namespace

ExportJob::ExportJob(QObject *parent)
    : QObject(parent)
{
}

ExportJob::~ExportJob()
{
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(2000);
        delete m_process;
        m_process = nullptr;
    }
    if (!m_temp.isEmpty())
        QFile::remove(m_temp);
}

QString ExportJob::temporaryPath() const
{
    // nombre.batcut-tmp.mp3: ffmpeg deduce el formato por la extensión, que se conserva
    const QFileInfo info(m_output);
    const QString suffix = info.suffix().isEmpty() ? QString() : QLatin1Char('.') + info.suffix();
    QString candidate = info.dir().filePath(info.completeBaseName() + QStringLiteral(".batcut-tmp") + suffix);
    for (int n = 1; QFileInfo::exists(candidate); ++n)
        candidate = info.dir().filePath(QStringLiteral("%1.batcut-tmp%2%3").arg(info.completeBaseName()).arg(n).arg(suffix));
    return candidate;
}

void ExportJob::start(const QList<QStringList> &attempts, const QString &output, double duration)
{
    Q_ASSERT(!m_process);
    m_attempts = attempts;
    m_attempt = -1;
    m_output = output;
    m_duration = duration;
    m_cancelled = false;
    m_lastError = gtr("No se pudo exportar el archivo.");
    if (FfmpegTools::ffmpeg().isEmpty()) {
        finish(Result::Failed, gtr("No encuentro ffmpeg. Indica la carpeta de FFmpeg en Preferencias."));
        return;
    }
    if (!QFileInfo(QFileInfo(output).absolutePath()).isDir()) {
        finish(Result::Failed, gtr("La carpeta de destino no existe."));
        return;
    }
    m_temp = temporaryPath();
    runNext();
}

void ExportJob::cancel()
{
    if (!m_process)
        return;
    m_cancelled = true;
    m_process->kill();
}

void ExportJob::runNext()
{
    ++m_attempt;
    if (m_attempt >= m_attempts.size()) {
        finish(Result::Failed, m_lastError);
        return;
    }
    QFile::remove(m_temp);
    QStringList args = m_attempts.at(m_attempt);
    // Los intentos apuntan a la salida final; se cambia por el archivo temporal
    for (QString &arg : args)
        if (arg == m_output)
            arg = m_temp;

    m_stdoutBuffer.clear();
    m_stderrTail.clear();
    m_process = new QProcess(this);
    FfmpegTools::prepare(m_process);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &ExportJob::onStdout);
    connect(m_process, &QProcess::readyReadStandardError, this, [this] {
        const QString text = QString::fromUtf8(m_process->readAllStandardError());
        m_stderrTail += text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        if (m_stderrTail.size() > 200)
            m_stderrTail = m_stderrTail.mid(m_stderrTail.size() - 100);
    });
    connect(m_process, &QProcess::finished, this, &ExportJob::onFinished);
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_process->deleteLater();
        m_process = nullptr;
        finish(Result::Failed, gtr("No se pudo ejecutar ffmpeg."));
    });
    qInfo().noquote() << "ffmpeg, intento" << (m_attempt + 1) << ":" << args.join(QLatin1Char(' '));
    m_process->start(FfmpegTools::ffmpeg(), args);
}

void ExportJob::onStdout()
{
    m_stdoutBuffer += m_process->readAllStandardOutput();
    int newline;
    while ((newline = m_stdoutBuffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_stdoutBuffer.left(newline).trimmed();
        m_stdoutBuffer.remove(0, newline + 1);
        if (line.startsWith("out_time=")) {
            const double seconds = parseFfmpegTime(line.mid(9));
            const double fraction = m_duration > 0 ? std::min(0.99, seconds / m_duration) : 0.0;
            Q_EMIT progress(fraction, seconds);
        }
    }
}

void ExportJob::onFinished()
{
    QProcess *process = m_process;
    m_process = nullptr;
    const bool ok = process->exitStatus() == QProcess::NormalExit && process->exitCode() == 0;
    process->deleteLater();

    if (m_cancelled) {
        finish(Result::Cancelled, QString());
        return;
    }
    const QFileInfo temp(m_temp);
    if (ok && temp.isFile() && temp.size() > 0) {
        QFile::remove(m_output);
        if (!QFile::rename(m_temp, m_output)) {
            finish(Result::Failed, gtr("No se pudo guardar %1. ¿Está abierto en otro programa?")
                                       .arg(QDir::toNativeSeparators(m_output)));
            return;
        }
        m_temp.clear();
        Q_EMIT progress(1.0, m_duration);
        finish(Result::Done, QString());
        return;
    }
    QString tail = m_stderrTail.join(QLatin1Char('\n'));
    qWarning().noquote() << "ffmpeg, intento" << (m_attempt + 1) << "falló:\n" << tail;
    // El nombre temporal no le dice nada al usuario: se muestra el que eligió
    tail.replace(m_temp, QFileInfo(m_output).fileName());
    m_lastError = friendlyError(tail);
    runNext();
}

void ExportJob::finish(Result result, const QString &error)
{
    if (!m_temp.isEmpty()) {
        QFile::remove(m_temp);
        m_temp.clear();
    }
    Q_EMIT finished(result, error);
}

QString ExportJob::friendlyError(const QString &stderrText)
{
    QStringList useful;
    for (const QString &raw : stderrText.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1String("ffmpeg version")) || line.contains(QLatin1String("configuration:"))
            || line.startsWith(QLatin1String("built with")))
            continue;
        useful << line;
    }
    // Causas conocidas: un mensaje claro en vez de la última línea de ffmpeg
    static const QRegularExpression unknownEncoder(QStringLiteral("Unknown encoder '([^']+)'"));
    for (const QString &line : std::as_const(useful)) {
        if (line.contains(QLatin1String("matches no streams")))
            return gtr("No se pudo exportar el archivo: no tiene la pista necesaria (por ejemplo, un video sin audio).");
        if (const QRegularExpressionMatch m = unknownEncoder.match(line); m.hasMatch())
            return gtr("No se pudo exportar el archivo: esta versión de FFmpeg no incluye el codificador %1.").arg(m.captured(1));
        if (line.contains(QLatin1String("No space left on device")))
            return gtr("No se pudo exportar el archivo: no queda espacio en el disco.");
        if (line.contains(QLatin1String("Permission denied")))
            return gtr("No se pudo exportar el archivo: no hay permiso para escribir en esa carpeta.");
    }
    QString detail = useful.isEmpty() ? gtr("ffmpeg no pudo crear el archivo.") : useful.last();
    if (detail.size() > 300)
        detail = detail.left(300) + QStringLiteral("…");
    return gtr("No se pudo exportar el archivo. %1").arg(detail);
}
