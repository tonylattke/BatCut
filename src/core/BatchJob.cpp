#include "BatchJob.h"

#include "ExportJob.h"
#include "FfmpegCommands.h"
#include "Formats.h"
#include "MediaProbe.h"
#include "Text.h"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryFile>
#include <QTimer>

#include <algorithm>

BatchJob::BatchJob(const QStringList &paths, const Options &options, QObject *parent)
    : QObject(parent)
    , m_options(options)
{
    for (const QString &path : paths) {
        Item item;
        item.path = path;
        m_items << item;
    }
}

BatchJob::~BatchJob()
{
    // El ExportJob es hijo de este objeto: al destruirse detiene ffmpeg y borra el temporal
}

bool BatchJob::checkDestination(const QString &folder, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    const QFileInfo info(folder);
    if (folder.trimmed().isEmpty() || !info.isAbsolute())
        return fail(gtr("Indica la ruta completa de la carpeta de destino."));
    if (!info.isDir())
        return fail(gtr("La carpeta de destino no existe."));
    QTemporaryFile probe(QDir(folder).filePath(QStringLiteral(".batcut-prueba-XXXXXX")));
    if (!probe.open())
        return fail(gtr("No se puede escribir en la carpeta de destino."));
    return true;
}

void BatchJob::start()
{
    if (m_running)
        return;
    m_running = true;
    m_cancelled = false;
    m_current = -1;
    for (int i = 0; i < m_items.size(); ++i) {
        m_items[i].state = State::Pending;
        m_items[i].progress = 0.0;
        m_items[i].error.clear();
        m_items[i].output.clear();
        Q_EMIT itemChanged(i);
    }
    QString error;
    if (!m_options.destination.isEmpty() && !checkDestination(m_options.destination, &error)) {
        for (int i = 0; i < m_items.size(); ++i)
            setItem(i, State::Failed, 0.0, error);
        m_running = false;
        Q_EMIT finished(0, failedCount(), false);
        return;
    }
    // En la siguiente vuelta del bucle: quien llama ya puede haber conectado las señales
    QTimer::singleShot(0, this, &BatchJob::next);
}

void BatchJob::cancel()
{
    if (!m_running)
        return;
    m_cancelled = true;
    if (m_job)
        m_job->cancel();   // termina en Cancelled y next() cierra el lote
}

int BatchJob::doneCount() const
{
    return int(std::count_if(m_items.cbegin(), m_items.cend(), [](const Item &i) { return i.state == State::Done; }));
}

int BatchJob::failedCount() const
{
    return int(std::count_if(m_items.cbegin(), m_items.cend(), [](const Item &i) { return i.state == State::Failed; }));
}

void BatchJob::setItem(int index, State state, double progress, const QString &error)
{
    Item &item = m_items[index];
    item.state = state;
    item.progress = progress;
    item.error = error;
    Q_EMIT itemChanged(index);
}

void BatchJob::emitProgress()
{
    if (m_items.isEmpty())
        return;
    double sum = 0.0;
    for (const Item &item : std::as_const(m_items))
        sum += item.state == State::Pending ? 0.0 : (item.state == State::Running ? item.progress : 1.0);
    Q_EMIT progress(sum / double(m_items.size()));
}

void BatchJob::next()
{
    ++m_current;
    if (m_cancelled || m_current >= m_items.size()) {
        for (int i = std::max(0, m_current); i < m_items.size(); ++i)
            if (m_items[i].state == State::Pending)
                setItem(i, State::Cancelled, 0.0);
        m_running = false;
        emitProgress();
        Q_EMIT finished(doneCount(), failedCount(), m_cancelled);
        return;
    }
    const int index = m_current;
    const QString path = m_items[index].path;
    setItem(index, State::Running, 0.0);
    MediaProbe::probeAsync(this, path, [this, index, path](bool ok, const MediaInfo &info, const QString &error) {
        if (m_cancelled) {
            setItem(index, State::Cancelled, 0.0);
            next();
            return;
        }
        if (!ok) {
            setItem(index, State::Failed, 0.0, error);
            next();
            return;
        }
        if (!info.hasAudio()) {
            setItem(index, State::Failed, 0.0,
                    info.kind == Formats::Kind::Video ? gtr("Este video no tiene pista de audio.")
                                                      : gtr("El archivo no contiene audio."));
            next();
            return;
        }
        convert(index, info.duration, info.bitsPerSample, Formats::extensionOf(path));
    });
}

void BatchJob::convert(int index, double duration, int bitsPerSample, const QString &inputExtension)
{
    const QFileInfo source(m_items[index].path);
    const QString folder = m_options.destination.isEmpty() ? source.absolutePath() : m_options.destination;
    const QString name = Formats::safeOutputName(source.completeBaseName(), m_options.outputExtension, source.fileName());
    const QString output = Formats::uniquePath(folder, name);

    FfmpegCommands::AudioOptions options;
    options.wholeFile = true;
    options.duration = duration;
    options.inputExtension = inputExtension;
    options.outputExtension = m_options.outputExtension;
    options.bitrate = m_options.bitrate;
    options.exact = true;
    options.highBitDepth = bitsPerSample > 16;

    auto *job = new ExportJob(this);
    m_job = job;
    connect(job, &ExportJob::progress, this, [this, index](double fraction, double) {
        m_items[index].progress = fraction;
        Q_EMIT itemChanged(index);
        emitProgress();
    });
    connect(job, &ExportJob::finished, this, [this, index, job, output, source](ExportJob::Result result, const QString &error) {
        job->deleteLater();
        if (result == ExportJob::Result::Done) {
            m_items[index].output = output;
            setItem(index, State::Done, 1.0);
        } else if (result == ExportJob::Result::Cancelled) {
            setItem(index, State::Cancelled, 0.0);
        } else {
            // La ruta completa del original no aporta nada en la lista: solo el nombre
            QString message = error;
            message.replace(source.absoluteFilePath(), source.fileName());
            message.replace(QDir::toNativeSeparators(source.absoluteFilePath()), source.fileName());
            setItem(index, State::Failed, 0.0, message);
        }
        emitProgress();
        next();
    });
    job->start(FfmpegCommands::audioAttempts(source.absoluteFilePath(), output, options), output, duration);
}
