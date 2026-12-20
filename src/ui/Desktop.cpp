#include "Desktop.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QUrl>

namespace Desktop {

void showInFolder(const QString &file)
{
    if (file.isEmpty())
        return;
#ifdef Q_OS_WIN
    if (QFileInfo::exists(file)) {
        QProcess::startDetached(QStringLiteral("explorer.exe"), {QStringLiteral("/select,"), QDir::toNativeSeparators(file)});
        return;
    }
#endif
    openFolder(QFileInfo(file).absolutePath());
}

void openFolder(const QString &folder)
{
    if (!folder.isEmpty())
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}

} // namespace Desktop
