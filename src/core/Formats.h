#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// Formatos admitidos y reglas comunes (nombres de salida, rangos de corte, alturas).
// Las extensiones siempre van en minúsculas y con el punto: ".mp3".
namespace Formats {

enum class Kind { Unknown, Video, Audio };

const QStringList &videoExtensions();   // .mp4 .mkv
const QStringList &audioExtensions();   // .mp3 .m4a .ogg .wav .flac .opus .aac
const QStringList &audioOutputs();      // formatos en los que se puede guardar un audio
bool isLossless(const QString &ext);    // .wav y .flac

const QList<int> &audioBitrates();      // kbps que se ofrecen en los formatos con pérdida
constexpr int kDefaultBitrate = 192;

// Extensión admitida de una ruta ("" si no es un formato conocido)
QString extensionOf(const QString &path);
Kind kindOfExtension(const QString &ext);
// "MP3", "M4A"…
QString label(const QString &ext);
// Filtro para los diálogos de abrir: "Video y audio (*.mp4 *.mkv …)"
QString openFilter();

// Nombre de archivo seguro: quita carpetas, extensiones conocidas y caracteres que
// Windows no admite, y añade `ext`. Si `requested` queda vacío se usa "<origen>_edit".
QString safeOutputName(const QString &requested, const QString &ext, const QString &sourceName);

// Ruta libre dentro de `folder`: nombre.mp3 → nombre (1).mp3 → nombre (2).mp3…
QString uniquePath(const QString &folder, const QString &name);

// Ajusta el rango de un corte. Admite un final hasta 0,2 s mayor que la duración
// (lo recorta) y exige al menos 0,05 s de corte.
bool validateRange(double *start, double *end, double duration, QString *error);

// Altura de salida: 0 = sin cambio (también si coincide con la original).
// Redondea a par; devuelve -1 y el error si está fuera de 64–4320.
int normalizeHeight(int requested, int sourceHeight, QString *error);

// Archivos compatibles dentro de una lista de archivos y carpetas (las carpetas se recorren
// con sus subcarpetas, en orden alfabético). Sin repetir rutas. `skipped` cuenta los
// archivos que no son de un formato admitido.
QStringList collectMediaFiles(const QStringList &paths, int *skipped = nullptr);

// "1:05.25" o "1:02:03.50"
QString formatClock(double seconds);
// "7.2 MB"
QString formatBytes(qint64 bytes);

} // namespace Formats
