#include "FfmpegTools.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QStandardPaths>

namespace {

const char *kFolderKey = "ffmpeg/folder";

QString executableName(const QString &base)
{
#ifdef Q_OS_WIN
    return base + QStringLiteral(".exe");
#else
    return base;
#endif
}

QString findTool(const QString &base, bool useConfigured = true)
{
    const QString name = executableName(base);
    QStringList folders;
    const QString configured = useConfigured ? FfmpegTools::configuredFolder() : QString();
    if (!configured.isEmpty())
        folders << configured << QDir(configured).filePath(QStringLiteral("bin"));
    if (QCoreApplication::instance()) {
        const QString appDir = QCoreApplication::applicationDirPath();
        folders << appDir << QDir(appDir).filePath(QStringLiteral("ffmpeg"));
    }
    for (const QString &folder : std::as_const(folders)) {
        const QFileInfo info(QDir(folder).filePath(name));
        if (info.isFile() && info.isExecutable())
            return info.absoluteFilePath();
    }
    return QStandardPaths::findExecutable(base);
}

} // namespace

namespace FfmpegTools {

QString configuredFolder()
{
    return QSettings().value(QLatin1String(kFolderKey)).toString();
}

void setConfiguredFolder(const QString &folder)
{
    if (folder.trimmed().isEmpty())
        QSettings().remove(QLatin1String(kFolderKey));
    else
        QSettings().setValue(QLatin1String(kFolderKey), QDir::cleanPath(folder.trimmed()));
}

QString ffmpeg()
{
    return findTool(QStringLiteral("ffmpeg"));
}

QString automaticFfmpeg()
{
    return findTool(QStringLiteral("ffmpeg"), false);
}

QString ffprobe()
{
    return findTool(QStringLiteral("ffprobe"));
}

bool available()
{
    return !ffmpeg().isEmpty() && !ffprobe().isEmpty();
}

QString version()
{
    const QString program = ffmpeg();
    if (program.isEmpty())
        return QString();
    QProcess process;
    prepare(&process);
    process.start(program, {QStringLiteral("-hide_banner"), QStringLiteral("-version")});
    if (!process.waitForFinished(5000)) {
        process.kill();
        process.waitForFinished(1000);
        return QString();
    }
    return QString::fromUtf8(process.readAllStandardOutput()).section(QLatin1Char('\n'), 0, 0).trimmed();
}

void prepare(QProcess *process)
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    env.insert(QStringLiteral("LANG"), QStringLiteral("C"));
    process->setProcessEnvironment(env);
#ifdef Q_OS_WIN
    process->setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments *a) { a->flags |= 0x08000000; }); // CREATE_NO_WINDOW
#endif
}

} // namespace FfmpegTools
