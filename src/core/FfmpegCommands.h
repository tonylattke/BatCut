#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// Argumentos de ffmpeg (sin el programa) para cada exportación. Cada función devuelve
// varios intentos en orden: si uno falla (p. ej. el contenedor no admite el audio
// copiado o falta un codificador), ExportJob prueba el siguiente.
namespace FfmpegCommands {

struct VideoOptions
{
    double start = 0.0;
    double duration = 0.0;
    int height = 0;           // 0 = la original
    QString extension;        // .mp4 o .mkv (el mismo del origen)
    bool exact = true;        // false y sin cambio de altura = copiar sin recodificar
};

struct AudioOptions
{
    double start = 0.0;
    double duration = 0.0;
    bool wholeFile = false;   // convertir el archivo entero: sin saltos ni límite de duración
    QString inputExtension;
    QString outputExtension;  // uno de Formats::audioOutputs()
    int bitrate = 192;        // kbps, en los formatos con pérdida
    bool exact = true;        // false y mismo formato con pérdida = copiar sin recodificar
    bool highBitDepth = false; // el origen tiene más de 16 bits: el WAV se guarda a 24 bits
};

QList<QStringList> videoAttempts(const QString &source, const QString &output, const VideoOptions &options);
QList<QStringList> audioAttempts(const QString &source, const QString &output, const AudioOptions &options);

// Codificadores a probar para un formato de audio (sin -c:a copy)
QList<QStringList> audioEncoders(const QString &extension, int bitrate, bool highBitDepth);

// ¿Se recodifica? (para avisar en la interfaz de que tardará más)
bool videoReencodes(const VideoOptions &options);
bool audioCopies(const AudioOptions &options);

} // namespace FfmpegCommands
