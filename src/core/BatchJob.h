#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

class ExportJob;

// Convierte varios archivos completos (audios o el audio de vídeos) a un mismo formato,
// uno detrás de otro. Nunca sobrescribe: si el nombre existe, guarda "nombre (1).mp3".
// Un archivo que falla se marca con su error y se sigue con el siguiente.
class BatchJob : public QObject
{
    Q_OBJECT
public:
    struct Options
    {
        QString outputExtension = QStringLiteral(".mp3");
        int bitrate = 192;
        QString destination;   // vacío = la misma carpeta que cada archivo
    };

    enum class State { Pending, Running, Done, Failed, Cancelled };
    Q_ENUM(State)

    struct Item
    {
        QString path;
        State state = State::Pending;
        double progress = 0.0;
        QString error;
        QString output;        // ruta final, si se guardó
    };

    BatchJob(const QStringList &paths, const Options &options, QObject *parent = nullptr);
    ~BatchJob() override;

    // Comprueba que la carpeta existe y se puede escribir en ella
    static bool checkDestination(const QString &folder, QString *error);

    void start();
    void cancel();
    bool isRunning() const { return m_running; }

    const QList<Item> &items() const { return m_items; }
    int doneCount() const;
    int failedCount() const;

Q_SIGNALS:
    void itemChanged(int index);
    void progress(double fraction);   // del lote completo
    void finished(int done, int failed, bool cancelled);

private:
    void next();
    void convert(int index, double duration, int bitsPerSample, const QString &inputExtension);
    void setItem(int index, State state, double progress, const QString &error = QString());
    void emitProgress();

    Options m_options;
    QList<Item> m_items;
    int m_current = -1;
    bool m_running = false;
    bool m_cancelled = false;
    QPointer<ExportJob> m_job;
};
