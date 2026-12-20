#pragma once

#include <QCoreApplication>
#include <QString>

// Texto traducible fuera de una clase QObject. tools/i18n/update_translations.py
// lo reconoce igual que tr(), así que entra en la tabla de traducciones.
inline QString gtr(const char *sourceText)
{
    return QCoreApplication::translate("BatCut", sourceText);
}
