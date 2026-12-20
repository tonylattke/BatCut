#include "Formats.h"

#include "Text.h"

#include <QDir>
#include <QDirIterator>
#include <QSet>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>

#include <cmath>

namespace Formats {

const QStringList &videoExtensions()
{
    static const QStringList list = {QStringLiteral(".mp4"), QStringLiteral(".mkv")};
    return list;
}

const QStringList &audioExtensions()
{
    static const QStringList list = {QStringLiteral(".mp3"),  QStringLiteral(".m4a"),  QStringLiteral(".ogg"),
                                     QStringLiteral(".wav"),  QStringLiteral(".flac"), QStringLiteral(".opus"),
                                     QStringLiteral(".aac")};
    return list;
}

const QStringList &audioOutputs()
{
    static const QStringList list = {QStringLiteral(".mp3"), QStringLiteral(".m4a"), QStringLiteral(".ogg"),
                                     QStringLiteral(".wav"), QStringLiteral(".flac")};
    return list;
}

bool isLossless(const QString &ext)
{
    return ext == QLatin1String(".wav") || ext == QLatin1String(".flac");
}

const QList<int> &audioBitrates()
{
    static const QList<int> list = {96, 128, 160, 192, 256, 320};
    return list;
}

QString extensionOf(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix.isEmpty())
        return QString();
    const QString ext = QLatin1Char('.') + suffix;
    if (videoExtensions().contains(ext) || audioExtensions().contains(ext))
        return ext;
    return QString();
}

Kind kindOfExtension(const QString &ext)
{
    if (videoExtensions().contains(ext))
        return Kind::Video;
    if (audioExtensions().contains(ext))
        return Kind::Audio;
    return Kind::Unknown;
}

QString label(const QString &ext)
{
    return ext.startsWith(QLatin1Char('.')) ? ext.mid(1).toUpper() : ext.toUpper();
}

QString openFilter()
{
    QStringList all, video, audio;
    for (const QString &ext : videoExtensions())
        video << QLatin1Char('*') + ext;
    for (const QString &ext : audioExtensions())
        audio << QLatin1Char('*') + ext;
    all << video << audio;
    return gtr("Video y audio (%1)").arg(all.join(QLatin1Char(' '))) + QStringLiteral(";;")
        + gtr("Video (%1)").arg(video.join(QLatin1Char(' '))) + QStringLiteral(";;")
        + gtr("Audio (%1)").arg(audio.join(QLatin1Char(' '))) + QStringLiteral(";;")
        + gtr("Todos los archivos (*)");
}

QString safeOutputName(const QString &requested, const QString &ext, const QString &sourceName)
{
    QString name = requested.trimmed();
    if (name.isEmpty())
        name = QFileInfo(sourceName).completeBaseName() + QStringLiteral("_edit");
    // Solo el nombre, sin carpetas (acepta / y \ aunque no sea Windows)
    name = name.section(QLatin1Char('/'), -1).section(QLatin1Char('\\'), -1);

    // Quita las extensiones conocidas del final, aunque se repitan (a.mp4.mp3)
    QStringList known = videoExtensions() + audioExtensions();
    bool changed = true;
    while (changed) {
        changed = false;
        for (const QString &k : std::as_const(known)) {
            if (name.endsWith(k, Qt::CaseInsensitive)) {
                name.chop(k.size());
                changed = true;
                break;
            }
        }
    }
    static const QRegularExpression forbidden(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]+"));
    name.remove(forbidden);
    name = name.trimmed();
    while (name.startsWith(QLatin1Char('.')))
        name.remove(0, 1);
    while (name.endsWith(QLatin1Char('.')))
        name.chop(1);
    name = name.left(120).trimmed();
    if (name.isEmpty())
        name = gtr("salida");
    return name + ext;
}

QString uniquePath(const QString &folder, const QString &name)
{
    const QDir dir(folder);
    QString candidate = dir.filePath(name);
    const QFileInfo info(name);
    const QString stem = info.completeBaseName();
    const QString suffix = info.suffix().isEmpty() ? QString() : QLatin1Char('.') + info.suffix();
    for (int n = 1; QFileInfo::exists(candidate); ++n)
        candidate = dir.filePath(QStringLiteral("%1 (%2)%3").arg(stem).arg(n).arg(suffix));
    return candidate;
}

bool validateRange(double *start, double *end, double duration, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (!std::isfinite(*start) || !std::isfinite(*end) || *start < 0 || *end < 0)
        return fail(gtr("Los segundos deben ser números de cero o más."));
    if (*start >= duration)
        return fail(gtr("El inicio está fuera del archivo."));
    if (*end > duration) {
        if (*end - duration <= 0.2)
            *end = duration;
        else
            return fail(gtr("El final (%1 s) supera la duración del archivo (%2 s).")
                            .arg(QLocale().toString(*end, 'f', 2), QLocale().toString(duration, 'f', 2)));
    }
    if (*end - *start < 0.05)
        return fail(gtr("El corte debe durar al menos 0,05 segundos."));
    return true;
}

int normalizeHeight(int requested, int sourceHeight, QString *error)
{
    if (requested <= 0)
        return 0;
    int height = requested - (requested % 2);
    if (height < 64 || height > 4320) {
        if (error)
            *error = gtr("La altura debe estar entre 64 y 4320 píxeles.");
        return -1;
    }
    if (sourceHeight > 0 && height == sourceHeight)
        return 0;
    return height;
}

QStringList collectMediaFiles(const QStringList &paths, int *skipped)
{
    QStringList result;
    QSet<QString> seen;
    int ignored = 0;
    auto consider = [&](const QString &file) {
        const QFileInfo info(file);
        const QString key = info.canonicalFilePath().isEmpty() ? info.absoluteFilePath() : info.canonicalFilePath();
        if (seen.contains(key))
            return;
        if (extensionOf(file).isEmpty()) {
            ++ignored;
            return;
        }
        seen.insert(key);
        result << info.absoluteFilePath();
    };
    for (const QString &path : paths) {
        const QFileInfo info(path);
        if (info.isDir()) {
            QStringList inside;
            QDirIterator it(info.absoluteFilePath(), QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
            while (it.hasNext())
                inside << it.next();
            inside.sort(Qt::CaseInsensitive);
            for (const QString &file : std::as_const(inside))
                consider(file);
        } else if (info.isFile()) {
            consider(info.absoluteFilePath());
        }
    }
    if (skipped)
        *skipped = ignored;
    return result;
}

QString formatClock(double seconds)
{
    const double safe = std::isfinite(seconds) && seconds > 0 ? seconds : 0.0;
    const qint64 centis = qint64(std::llround(safe * 100.0));
    const qint64 hours = centis / 360000;
    const qint64 minutes = (centis / 6000) % 60;
    const double secs = double(centis % 6000) / 100.0;
    const QString s = QStringLiteral("%1").arg(secs, 5, 'f', 2, QLatin1Char('0'));
    if (hours > 0)
        return QStringLiteral("%1:%2:%3").arg(hours).arg(minutes, 2, 10, QLatin1Char('0')).arg(s);
    return QStringLiteral("%1:%2").arg(minutes).arg(s);
}

QString formatBytes(qint64 bytes)
{
    if (bytes < 1024)
        return QStringLiteral("%1 B").arg(bytes);
    static const char *units[] = {"KB", "MB", "GB", "TB"};
    double value = double(bytes) / 1024.0;
    int unit = 0;
    while (value >= 1024.0 && unit < 3) {
        value /= 1024.0;
        ++unit;
    }
    return QStringLiteral("%1 %2").arg(QLocale().toString(value, 'f', value >= 10 ? 0 : 1), QLatin1String(units[unit]));
}

} // namespace Formats
