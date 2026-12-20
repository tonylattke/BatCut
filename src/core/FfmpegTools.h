#pragma once

#include <QString>

class QProcess;

// Dónde están ffmpeg y ffprobe. Orden de búsqueda:
//   1. la carpeta elegida en Preferencias
//   2. junto a BatCut.exe (build.bat los copia ahí) o en su subcarpeta ffmpeg/
//   3. el PATH del sistema
namespace FfmpegTools {

QString configuredFolder();
void setConfiguredFolder(const QString &folder);

QString ffmpeg();    // ruta completa o vacío si no se encuentra
QString ffprobe();
bool available();    // los dos están
// El ffmpeg que se usaría sin carpeta elegida en Preferencias
QString automaticFfmpeg();

// Primera línea de `ffmpeg -version` ("ffmpeg version 7.1 …") o vacío
QString version();

// Prepara un QProcess para ffmpeg/ffprobe: sin ventana de consola en Windows
// y con mensajes en inglés sin traducir (los errores se analizan por texto).
void prepare(QProcess *process);

} // namespace FfmpegTools
