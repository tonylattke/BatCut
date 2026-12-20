#pragma once

#include <QObject>
#include <QProcess>
#include <QStringList>

// Un trabajo de ffmpeg: prueba los intentos en orden hasta que uno crea la salida.
// Escribe en un archivo temporal junto al destino y solo al terminar bien lo renombra
// al nombre final (reemplazándolo si existía), así que un fallo o una cancelación
// nunca dejan un archivo a medias con el nombre elegido.
class ExportJob : public QObject
{
    Q_OBJECT
public:
    enum class Result { Done, Failed, Cancelled };
    Q_ENUM(Result)

    explicit ExportJob(QObject *parent = nullptr);
    ~ExportJob() override;

    // `duration`: segundos que se espera procesar (para el porcentaje)
    void start(const QList<QStringList> &attempts, const QString &output, double duration);
    void cancel();
    bool isRunning() const { return m_process != nullptr; }
    QString output() const { return m_output; }

    // Mensaje legible a partir de la salida de error de ffmpeg
    static QString friendlyError(const QString &stderrText);

Q_SIGNALS:
    void progress(double fraction, double seconds);
    void finished(ExportJob::Result result, const QString &error);

private:
    void runNext();
    void onStdout();
    void onFinished();
    void finish(Result result, const QString &error);
    QString temporaryPath() const;

    QList<QStringList> m_attempts;
    int m_attempt = -1;
    QString m_output;
    QString m_temp;
    double m_duration = 0.0;
    QProcess *m_process = nullptr;
    QByteArray m_stdoutBuffer;
    QStringList m_stderrTail;
    QString m_lastError;
    bool m_cancelled = false;
};
