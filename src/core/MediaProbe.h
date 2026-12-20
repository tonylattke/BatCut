#pragma once

#include "Formats.h"

#include <QByteArray>
#include <QString>

#include <functional>

class QObject;

// Lo que ffprobe dice de un archivo.
struct MediaInfo
{
    Formats::Kind kind = Formats::Kind::Unknown;
    double duration = 0.0;     // segundos
    int width = 0;             // vídeo, ya girado si el archivo indica rotación
    int height = 0;
    QString codec;             // códec del vídeo o, en un audio, del audio
    QString audioCodec;        // códec de la primera pista de audio ("" si no hay)
    qint64 size = 0;           // bytes
    int sampleRate = 0;        // Hz de la primera pista de audio
    int channels = 0;          // 0 = sin audio
    int bitrate = 0;           // bits/s del audio (o del archivo si no lo indica)
    int bitsPerSample = 0;     // 16, 24… en audio sin compresión o sin pérdida (0 si no se sabe)

    bool hasAudio() const { return channels > 0; }
};

namespace MediaProbe {

// Interpreta la salida JSON de ffprobe. `extension` decide si es audio (un MP3 con
// carátula trae un "vídeo" de una sola imagen que no cuenta).
bool parse(const QByteArray &json, const QString &extension, qint64 fileSize, MediaInfo *info, QString *error);

// Ejecuta ffprobe y espera (normalmente tarda milisegundos)
bool probe(const QString &path, MediaInfo *info, QString *error);

// Igual, sin bloquear. `done` no se llama si `context` se destruye antes.
void probeAsync(QObject *context, const QString &path,
                const std::function<void(bool ok, const MediaInfo &info, const QString &error)> &done);

} // namespace MediaProbe
