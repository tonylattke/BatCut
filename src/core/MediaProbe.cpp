#include "MediaProbe.h"

#include "FfmpegTools.h"
#include "Text.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>

#include <cmath>

namespace {

QStringList probeArguments(const QString &path)
{
    return {QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-print_format"), QStringLiteral("json"),
            QStringLiteral("-show_format"), QStringLiteral("-show_streams"), path};
}

int asInt(const QJsonValue &value)
{
    if (value.isDouble())
        return int(value.toDouble());
    bool ok = false;
    const double number = value.toString().toDouble(&ok);
    return ok && std::isfinite(number) ? int(number) : 0;
}

double asDouble(const QJsonValue &value)
{
    if (value.isDouble())
        return value.toDouble();
    bool ok = false;
    const double number = value.toString().toDouble(&ok);
    return ok && std::isfinite(number) ? number : 0.0;
}

bool finishProbe(QProcess *process, const QString &path, MediaInfo *info, QString *error)
{
    if (process->exitStatus() != QProcess::NormalExit || process->exitCode() != 0) {
        // El detalle de ffprobe (con la ruta) no ayuda: se da un mensaje claro
        if (error)
            *error = gtr("No se pudo leer el archivo. Puede estar dañado o no ser un formato compatible.");
        return false;
    }
    return MediaProbe::parse(process->readAllStandardOutput(), Formats::extensionOf(path), QFileInfo(path).size(),
                             info, error);
}

bool checkBeforeProbe(const QString &path, QString *program, QString *error)
{
    if (!QFileInfo(path).isFile()) {
        if (error)
            *error = gtr("No encuentro el archivo.");
        return false;
    }
    if (Formats::extensionOf(path).isEmpty()) {
        if (error)
            *error = gtr("Solo se admiten videos MP4 o MKV y audios MP3, M4A, OGG, WAV, FLAC, OPUS o AAC.");
        return false;
    }
    *program = FfmpegTools::ffprobe();
    if (program->isEmpty()) {
        if (error)
            *error = gtr("No encuentro ffprobe. Indica la carpeta de FFmpeg en Preferencias.");
        return false;
    }
    return true;
}

} // namespace

namespace MediaProbe {

bool parse(const QByteArray &json, const QString &extension, qint64 fileSize, MediaInfo *info, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return fail(gtr("FFmpeg devolvió datos ilegibles del archivo."));

    const QJsonObject root = doc.object();
    const QJsonArray streams = root.value(QStringLiteral("streams")).toArray();
    const QJsonObject format = root.value(QStringLiteral("format")).toObject();

    QJsonObject video, audio;
    bool hasVideo = false, hasAudioStream = false;
    for (const QJsonValue &value : streams) {
        const QJsonObject stream = value.toObject();
        const QString type = stream.value(QStringLiteral("codec_type")).toString();
        if (type == QLatin1String("video") && !hasVideo) {
            // Las carátulas de MP3/M4A son un "vídeo" de una imagen: no cuentan
            const bool cover = asInt(stream.value(QStringLiteral("disposition")).toObject().value(QStringLiteral("attached_pic"))) != 0;
            if (!cover) {
                video = stream;
                hasVideo = true;
            }
        } else if (type == QLatin1String("audio") && !hasAudioStream) {
            audio = stream;
            hasAudioStream = true;
        }
    }

    MediaInfo result;
    const bool audioExtension = Formats::kindOfExtension(extension) == Formats::Kind::Audio;
    result.kind = (audioExtension || !hasVideo) ? Formats::Kind::Audio : Formats::Kind::Video;
    if (result.kind == Formats::Kind::Audio && !hasAudioStream)
        return fail(gtr("El archivo no contiene audio."));
    const QJsonObject &primary = result.kind == Formats::Kind::Video ? video : audio;

    result.duration = asDouble(primary.value(QStringLiteral("duration")));
    if (result.duration <= 0)
        result.duration = asDouble(format.value(QStringLiteral("duration")));
    if (result.duration <= 0)
        return fail(gtr("No se pudo leer la duración del archivo."));

    if (result.kind == Formats::Kind::Video) {
        result.width = asInt(video.value(QStringLiteral("width")));
        result.height = asInt(video.value(QStringLiteral("height")));
        // Rotación: etiqueta "rotate" (archivos antiguos) o matriz en side_data_list
        int rotation = asInt(video.value(QStringLiteral("tags")).toObject().value(QStringLiteral("rotate")));
        for (const QJsonValue &side : video.value(QStringLiteral("side_data_list")).toArray()) {
            const QJsonObject data = side.toObject();
            if (data.contains(QStringLiteral("rotation")))
                rotation = asInt(data.value(QStringLiteral("rotation")));
        }
        if (std::abs(rotation) % 180 == 90)
            std::swap(result.width, result.height);
    }

    result.codec = primary.value(QStringLiteral("codec_name")).toString();
    const qint64 declaredSize = qint64(asDouble(format.value(QStringLiteral("size"))));
    result.size = declaredSize > 0 ? declaredSize : fileSize;
    if (hasAudioStream) {
        result.audioCodec = audio.value(QStringLiteral("codec_name")).toString();
        result.sampleRate = asInt(audio.value(QStringLiteral("sample_rate")));
        result.channels = asInt(audio.value(QStringLiteral("channels")));
        result.bitrate = asInt(audio.value(QStringLiteral("bit_rate")));
        if (result.bitrate <= 0)
            result.bitrate = asInt(format.value(QStringLiteral("bit_rate")));
        result.bitsPerSample = asInt(audio.value(QStringLiteral("bits_per_raw_sample")));
        if (result.bitsPerSample <= 0)
            result.bitsPerSample = asInt(audio.value(QStringLiteral("bits_per_sample")));
    }
    *info = result;
    return true;
}

bool probe(const QString &path, MediaInfo *info, QString *error)
{
    QString program;
    if (!checkBeforeProbe(path, &program, error))
        return false;
    QProcess process;
    FfmpegTools::prepare(&process);
    process.start(program, probeArguments(path));
    if (!process.waitForFinished(30000)) {
        process.kill();
        process.waitForFinished(1000);
        if (error)
            *error = gtr("ffprobe tardó demasiado en leer el archivo.");
        return false;
    }
    return finishProbe(&process, path, info, error);
}

void probeAsync(QObject *context, const QString &path,
                const std::function<void(bool, const MediaInfo &, const QString &)> &done)
{
    QString program, error;
    if (!checkBeforeProbe(path, &program, &error)) {
        done(false, MediaInfo(), error);
        return;
    }
    auto *process = new QProcess(context);
    FfmpegTools::prepare(process);
    const QPointer<QObject> guard(context);
    QObject::connect(process, &QProcess::finished, process, [process, path, done, guard] {
        MediaInfo info;
        QString error;
        const bool ok = finishProbe(process, path, &info, &error);
        process->deleteLater();
        if (guard)
            done(ok, info, error);
    });
    QObject::connect(process, &QProcess::errorOccurred, process, [process, done, guard](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return; // el resto termina igualmente en finished()
        process->deleteLater();
        if (guard)
            done(false, MediaInfo(), gtr("No se pudo ejecutar ffprobe."));
    });
    process->start(program, probeArguments(path));
}

} // namespace MediaProbe
