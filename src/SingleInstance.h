#pragma once

#include <QLockFile>
#include <QObject>
#include <QStringList>

#include <memory>

class QFileSystemWatcher;

// Una sola ventana de BatCut (como en BatCode): si ya hay una abierta, las rutas recibidas
// (p. ej. desde «Editar con BatCut» o «Convertir con BatCut» del Explorador) se le envían y
// este proceso termina. Usa solo archivos (QtCore): un bloqueo y una carpeta de peticiones
// que la instancia principal vigila.
class SingleInstance : public QObject
{
    Q_OBJECT
public:
    explicit SingleInstance(QObject *parent = nullptr);

    // true si este proceso es la instancia principal (y empieza a escuchar);
    // false si ya había otra: la petición se le ha enviado y hay que salir
    bool start(const QStringList &paths, bool batch);

Q_SIGNALS:
    // Rutas absolutas (vacío = solo traer la ventana al frente); `batch`: añadirlas a «Convertir varios»
    void openRequested(const QStringList &paths, bool batch);

private:
    void processRequests();

    QString m_dir;
    std::unique_ptr<QLockFile> m_lock;
    QFileSystemWatcher *m_watcher = nullptr;
};
