#pragma once

#include <QWidget>

class QLabel;
class QPushButton;
class QSlider;
class QStackedWidget;
class QTimer;
class QToolButton;
#ifdef BATCUT_HAS_MULTIMEDIA
class QAudioOutput;
class QMediaPlayer;
class QVideoWidget;
#endif

// Vista previa del archivo abierto: el vídeo, o una tarjeta con el título si es audio,
// con reproducir/pausa, tiempo y volumen. Sin Qt Multimedia se muestra un aviso y el
// cabezal solo se mueve con la línea de tiempo.
class PreviewPanel : public QWidget
{
    Q_OBJECT
public:
    explicit PreviewPanel(QWidget *parent = nullptr);
    ~PreviewPanel() override;

    void clear();
    void load(const QString &path, bool video, double duration, const QString &title, const QString &subtitle);

    double position() const;
    // Añade un botón propio a la fila de controles, tras el tiempo
    void addControl(QWidget *widget);
    bool isPlaying() const;
    bool canPlay() const;   // hay reproductor (Qt Multimedia) y un archivo cargado

public Q_SLOTS:
    void togglePlay();
    void pause();
    void seek(double seconds);
    // Reproduce de `start` a `end` y se detiene ahí (para «Ver corte»)
    void playRange(double start, double end);

Q_SIGNALS:
    void positionChanged(double seconds);
    void openRequested();

private:
    void updatePlayButton();
    void updateTime();
    void showMessage(const QString &text);

    class QHBoxLayout *m_controls;
    QStackedWidget *m_stack;
    QWidget *m_emptyPage;
    QWidget *m_audioPage;
    QLabel *m_audioTitle;
    QLabel *m_audioSubtitle;
    QLabel *m_message;
    QToolButton *m_playButton;
    QLabel *m_time;
    QToolButton *m_muteButton;
    QSlider *m_volume;
    QTimer *m_ticker;
    double m_duration = 0.0;
    double m_position = 0.0;     // sin Qt Multimedia, o antes de que cargue el archivo
    double m_stopAt = -1.0;      // fin de «Ver corte»
#ifdef BATCUT_HAS_MULTIMEDIA
    QMediaPlayer *m_player;
    QAudioOutput *m_audio;
    QVideoWidget *m_video;
#endif
};
