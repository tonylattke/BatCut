#include "FfmpegCommands.h"

#include "Formats.h"

#include <algorithm>

namespace FfmpegCommands {

namespace {

QString seconds(double value)
{
    return QString::number(std::max(0.0, value), 'f', 3);
}

QStringList common()
{
    return {QStringLiteral("-hide_banner"), QStringLiteral("-nostdin"), QStringLiteral("-y")};
}

// Salto rápido hasta 10 s antes y ajuste fino después: rápido y exacto al recodificar
QStringList accurateSeek(const QString &source, double start, double duration)
{
    const double fast = std::max(0.0, start - 10.0);
    return common() + QStringList{QStringLiteral("-ss"), seconds(fast), QStringLiteral("-i"), source,
                                  QStringLiteral("-ss"), seconds(start - fast), QStringLiteral("-t"), seconds(duration)};
}

QStringList ending(const QString &output)
{
    return {QStringLiteral("-progress"), QStringLiteral("pipe:1"), QStringLiteral("-nostats"), output};
}

} // namespace

bool videoReencodes(const VideoOptions &options)
{
    return options.exact || options.height > 0;
}

QList<QStringList> videoAttempts(const QString &source, const QString &output, const VideoOptions &o)
{
    QList<QStringList> attempts;
    const QStringList end = ending(output);
    if (!videoReencodes(o)) {
        // Copia sin recodificar. El salto va antes de -i para que ffmpeg empiece en el
        // fotograma clave anterior: con el salto tras -i, un corte sin fotograma clave
        // dentro se quedaba sin imagen (fallo de la versión web).
        const QStringList base = common()
            + QStringList{QStringLiteral("-ss"), seconds(o.start), QStringLiteral("-i"), source,
                          QStringLiteral("-t"), seconds(o.duration)};
        const QStringList tail = {QStringLiteral("-c"), QStringLiteral("copy"), QStringLiteral("-avoid_negative_ts"),
                                  QStringLiteral("make_zero")};
        attempts << base + QStringList{QStringLiteral("-map"), QStringLiteral("0")} + tail + end;
        attempts << base
                + QStringList{QStringLiteral("-map"), QStringLiteral("0:v:0"), QStringLiteral("-map"), QStringLiteral("0:a?")}
                + tail + end;
        return attempts;
    }

    const QStringList base = accurateSeek(source, o.start, o.duration);
    QStringList video = {QStringLiteral("-map"), QStringLiteral("0:v:0")};
    if (o.height > 0)
        video << QStringLiteral("-vf") << QStringLiteral("scale=-2:%1:flags=lanczos").arg(o.height);
    video << QStringLiteral("-c:v") << QStringLiteral("libx264") << QStringLiteral("-preset") << QStringLiteral("fast")
          << QStringLiteral("-crf") << QStringLiteral("18") << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p");
    const bool mp4 = o.extension == QLatin1String(".mp4");
    const QStringList faststart = mp4 ? QStringList{QStringLiteral("-movflags"), QStringLiteral("+faststart")} : QStringList();
    if (o.extension == QLatin1String(".mkv")) {
        attempts << base + video
                + QStringList{QStringLiteral("-map"), QStringLiteral("0:a?"), QStringLiteral("-map"), QStringLiteral("0:s?"),
                              QStringLiteral("-c:a"), QStringLiteral("copy"), QStringLiteral("-c:s"), QStringLiteral("copy")}
                + end;
    }
    attempts << base + video
            + QStringList{QStringLiteral("-map"), QStringLiteral("0:a?"), QStringLiteral("-c:a"), QStringLiteral("copy")}
            + faststart + end;
    attempts << base + video
            + QStringList{QStringLiteral("-map"), QStringLiteral("0:a?"), QStringLiteral("-c:a"), QStringLiteral("aac"),
                          QStringLiteral("-b:a"), QStringLiteral("192k")}
            + faststart + end;
    return attempts;
}

QList<QStringList> audioEncoders(const QString &ext, int bitrate, bool highBitDepth)
{
    const QStringList rate = {QStringLiteral("-b:a"), QStringLiteral("%1k").arg(bitrate)};
    if (ext == QLatin1String(".mp3"))
        return {QStringList{QStringLiteral("-c:a"), QStringLiteral("libmp3lame")} + rate};
    if (ext == QLatin1String(".m4a"))
        return {QStringList{QStringLiteral("-c:a"), QStringLiteral("aac")} + rate
                + QStringList{QStringLiteral("-movflags"), QStringLiteral("+faststart")}};
    if (ext == QLatin1String(".ogg")) {
        // Vorbis es lo habitual en .ogg; sin libvorbis se usa Opus, que también va en Ogg
        return {QStringList{QStringLiteral("-c:a"), QStringLiteral("libvorbis")} + rate,
                QStringList{QStringLiteral("-c:a"), QStringLiteral("libopus")} + rate,
                QStringList{QStringLiteral("-c:a"), QStringLiteral("vorbis"), QStringLiteral("-strict"), QStringLiteral("-2"),
                            QStringLiteral("-ac"), QStringLiteral("2")} + rate};
    }
    if (ext == QLatin1String(".wav"))
        return {{QStringLiteral("-c:a"), highBitDepth ? QStringLiteral("pcm_s24le") : QStringLiteral("pcm_s16le")}};
    if (ext == QLatin1String(".flac"))
        return {{QStringLiteral("-c:a"), QStringLiteral("flac")}};
    return {};
}

bool audioCopies(const AudioOptions &o)
{
    // Copiar solo tiene sentido en formatos con pérdida; WAV y FLAC se recodifican sin
    // perder nada y así la duración queda bien en la cabecera.
    return !o.exact && o.inputExtension == o.outputExtension && !Formats::isLossless(o.outputExtension);
}

QList<QStringList> audioAttempts(const QString &source, const QString &output, const AudioOptions &o)
{
    const QStringList base = o.wholeFile ? common() + QStringList{QStringLiteral("-i"), source}
                                         : accurateSeek(source, o.start, o.duration);
    // Solo la primera pista de audio; sin carátula, subtítulos ni datos, con las etiquetas
    const QStringList streams = {QStringLiteral("-map"), QStringLiteral("0:a:0"), QStringLiteral("-vn"),
                                 QStringLiteral("-sn"),  QStringLiteral("-dn"),   QStringLiteral("-map_metadata"),
                                 QStringLiteral("0")};
    const QStringList end = ending(output);
    QList<QStringList> attempts;
    if (audioCopies(o))
        attempts << base + streams + QStringList{QStringLiteral("-c:a"), QStringLiteral("copy")} + end;
    for (const QStringList &encoder : audioEncoders(o.outputExtension, o.bitrate, o.highBitDepth))
        attempts << base + streams + encoder + end;
    return attempts;
}

} // namespace FfmpegCommands
