#include "ShellIntegration.h"

#include "core/Formats.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <shlobj.h>   // SHChangeNotify
#endif

namespace ShellIntegration {

#ifdef Q_OS_WIN
namespace {
const QString kClasses = QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes");

QString exePath()
{
    return QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
}

QString editCommand() { return QStringLiteral("\"%1\" \"%2\"").arg(exePath(), QStringLiteral("%1")); }
QString convertCommand() { return QStringLiteral("\"%1\" --batch \"%2\"").arg(exePath(), QStringLiteral("%1")); }
QString folderCommand() { return QStringLiteral("\"%1\" --batch \"%2\"").arg(exePath(), QStringLiteral("%V")); }

QStringList extensions()
{
    return Formats::videoExtensions() + Formats::audioExtensions();
}

struct Entry {
    QString key;      // ruta bajo Software\Classes
    QString label;
    QString command;
};

QList<Entry> entries()
{
    const QString edit = QCoreApplication::translate("ShellIntegration", "Editar con BatCut");
    const QString convert = QCoreApplication::translate("ShellIntegration", "Convertir con BatCut");
    const QString convertFolder = QCoreApplication::translate("ShellIntegration", "Convertir los audios con BatCut");
    QList<Entry> list;
    // SystemFileAssociations: el menú aparece en esa extensión sin cambiar el programa que la abre
    for (const QString &ext : extensions()) {
        const QString base = QStringLiteral("SystemFileAssociations/%1/shell/").arg(ext);
        list.append({base + QStringLiteral("BatCut.Edit"), edit, editCommand()});
        list.append({base + QStringLiteral("BatCut.Convert"), convert, convertCommand()});
    }
    list.append({QStringLiteral("Directory/shell/BatCut.Convert"), convertFolder, folderCommand()});
    return list;
}

void notifyShell()
{
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
} // namespace
#endif

bool isSupported()
{
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

bool isRegistered()
{
#ifdef Q_OS_WIN
    QSettings reg(kClasses, QSettings::NativeFormat);
    const QString command = reg.value(QStringLiteral("SystemFileAssociations/.mp4/shell/BatCut.Edit/command/Default")).toString();
    return command.compare(editCommand(), Qt::CaseInsensitive) == 0;
#else
    return false;
#endif
}

bool setRegistered(bool registered, QString *error)
{
#ifdef Q_OS_WIN
    QSettings reg(kClasses, QSettings::NativeFormat);
    const QString icon = QStringLiteral("\"%1\",0").arg(exePath());
    for (const Entry &e : entries()) {
        if (registered) {
            reg.setValue(e.key + QStringLiteral("/Default"), e.label);
            reg.setValue(e.key + QStringLiteral("/Icon"), icon);
            reg.setValue(e.key + QStringLiteral("/command/Default"), e.command);
        } else {
            reg.remove(e.key);
        }
    }
    // BatCut en «Abrir con» para los formatos que admite
    const QString app = QStringLiteral("Applications/BatCut.exe");
    if (registered) {
        reg.setValue(app + QStringLiteral("/FriendlyAppName"), QStringLiteral("BatCut"));
        reg.setValue(app + QStringLiteral("/DefaultIcon/Default"), icon);
        reg.setValue(app + QStringLiteral("/shell/open/command/Default"), editCommand());
        for (const QString &ext : extensions()) {
            reg.setValue(app + QStringLiteral("/SupportedTypes/") + ext, QString());
            reg.setValue(ext + QStringLiteral("/OpenWithList/BatCut.exe/Default"), QString());
        }
    } else {
        reg.remove(app);
        for (const QString &ext : extensions())
            reg.remove(ext + QStringLiteral("/OpenWithList/BatCut.exe"));
    }
    reg.sync();
    if (reg.status() != QSettings::NoError) {
        if (error)
            *error = QCoreApplication::translate("ShellIntegration", "No se pudo escribir en el Registro de Windows.");
        return false;
    }
    notifyShell();
    return true;
#else
    Q_UNUSED(registered);
    if (error)
        *error = QCoreApplication::translate("ShellIntegration", "Solo disponible en Windows.");
    return false;
#endif
}

void refreshIfRegistered()
{
#ifdef Q_OS_WIN
    QSettings reg(kClasses, QSettings::NativeFormat);
    const QString command = reg.value(QStringLiteral("SystemFileAssociations/.mp4/shell/BatCut.Edit/command/Default")).toString();
    if (!command.isEmpty() && command.compare(editCommand(), Qt::CaseInsensitive) != 0
        && command.contains(QLatin1String("BatCut.exe"), Qt::CaseInsensitive))
        setRegistered(true);
#endif
}

} // namespace ShellIntegration
