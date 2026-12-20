#pragma once

#include <QString>

// Acciones del escritorio del sistema.
namespace Desktop {

// Abre la carpeta del archivo con el archivo seleccionado (Explorador de Windows);
// en otros sistemas abre la carpeta.
void showInFolder(const QString &file);
// Abre una carpeta
void openFolder(const QString &folder);

} // namespace Desktop
