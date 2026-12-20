#include "PreviewPanel.h"

#include "Theme.h"
#include "core/Formats.h"

#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#ifdef BATCUT_HAS_MULTIMEDIA
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QVideoWidget>
#endif

#include <algorithm>

namespace {

// Iconos dibujados a mano (como en BatCode): con caracteres, cada estado sale de una
// fuente distinta y el botón cambia de tamaño
QIcon playPauseIcon(bool pause, const QColor &color)
{
    constexpr int size = 16;
    QIcon icon;
    for (qreal dpr : {1.0, 1.5, 2.0, 3.0}) {
        QPixmap pixmap(QSize(size, size) * dpr);
        pixmap.setDevicePixelRatio(dpr);
        pixmap.fill(Qt::transparent);
        QPainter p(&pixmap);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        if (pause) {
            p.drawRoundedRect(QRectF(3.5, 2.5, 3.5, 11), 1, 1);
            p.drawRoundedRect(QRectF(9, 2.5, 3.5, 11), 1, 1);
        } else {
            const QPointF triangle[3] = {QPointF(4, 2.5), QPointF(13.5, 8), QPointF(4, 13.5)};
            p.drawPolygon(triangle, 3);
        }
        p.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

QWidget *darkPage(QWidget *parent, const QColor &color)
{
    auto *page = new QWidget(parent);
    page->setAutoFillBackground(true);
    QPalette p = page->palette();
    p.setColor(QPalette::Window, color);
    page->setPalette(p);
    return page;
}

} // namespace

PreviewPanel::PreviewPanel(QWidget *parent)
    : QWidget(parent)
    , m_stack(new QStackedWidget(this))
    , m_message(new QLabel(this))
    , m_playButton(new QToolButton(this))
    , m_time(new QLabel(this))
    , m_muteButton(new QToolButton(this))
    , m_volume(new QSlider(Qt::Horizontal, this))
    , m_ticker(new QTimer(this))
#ifdef BATCUT_HAS_MULTIMEDIA
    , m_player(new QMediaPlayer(this))
    , m_audio(new QAudioOutput(this))
    , m_video(new QVideoWidget(this))
#endif
{
    const Theme::Colors &c = Theme::colors();
    setMinimumSize(360, 240);
    setFocusPolicy(Qt::ClickFocus);   // un clic en el vídeo quita el foco a los campos (ver TimelineWidget)

    // Página vacía: invita a abrir un archivo
    m_emptyPage = darkPage(this, Qt::black);
    auto *emptyTitle = new QLabel(tr("Abre un video o un audio"), m_emptyPage);
    emptyTitle->setObjectName(QStringLiteral("pageTitle"));
    emptyTitle->setAlignment(Qt::AlignCenter);
    auto *emptyHint = new QLabel(tr("MP4 · MKV · MP3 · M4A · OGG · WAV · FLAC · OPUS · AAC\n"
                                    "También puedes arrastrarlo a esta ventana."),
                                 m_emptyPage);
    Theme::makeHint(emptyHint);
    emptyHint->setAlignment(Qt::AlignCenter);
    auto *openButton = new QPushButton(tr("Abrir…"), m_emptyPage);
    openButton->setObjectName(QStringLiteral("primary"));
    openButton->setCursor(Qt::PointingHandCursor);
    connect(openButton, &QPushButton::clicked, this, &PreviewPanel::openRequested);
    auto *emptyLayout = new QVBoxLayout(m_emptyPage);
    emptyLayout->addStretch(1);
    emptyLayout->addWidget(emptyTitle);
    emptyLayout->addSpacing(6);
    emptyLayout->addWidget(emptyHint);
    emptyLayout->addSpacing(12);
    emptyLayout->addWidget(openButton, 0, Qt::AlignHCenter);
    emptyLayout->addStretch(1);

    // Página de audio: nota musical, título y formato
    m_audioPage = darkPage(this, c.background);
    auto *note = new QLabel(QStringLiteral("♪"), m_audioPage);
    note->setAlignment(Qt::AlignCenter);
    note->setFixedSize(150, 150);
    note->setStyleSheet(QStringLiteral("background: %1; border: 1px solid %2; border-radius: 8px; color: %3; font-size: 64px;")
                            .arg(c.panel.name(), c.border.name(), c.muted.name()));
    m_audioTitle = new QLabel(m_audioPage);
    m_audioTitle->setObjectName(QStringLiteral("pageTitle"));
    m_audioTitle->setAlignment(Qt::AlignCenter);
    m_audioTitle->setWordWrap(true);
    m_audioSubtitle = new QLabel(m_audioPage);
    Theme::makeHint(m_audioSubtitle);
    m_audioSubtitle->setAlignment(Qt::AlignCenter);
    auto *audioLayout = new QVBoxLayout(m_audioPage);
    audioLayout->addStretch(1);
    audioLayout->addWidget(note, 0, Qt::AlignHCenter);
    audioLayout->addSpacing(10);
    audioLayout->addWidget(m_audioTitle);
    audioLayout->addWidget(m_audioSubtitle);
    audioLayout->addStretch(1);

    m_stack->addWidget(m_emptyPage);
    m_stack->addWidget(m_audioPage);
#ifdef BATCUT_HAS_MULTIMEDIA
    m_video->setAspectRatioMode(Qt::KeepAspectRatio);
    QPalette vp = m_video->palette();
    vp.setColor(QPalette::Window, Qt::black);
    m_video->setPalette(vp);
    m_video->setAutoFillBackground(true);
    m_stack->addWidget(m_video);
    m_player->setAudioOutput(m_audio);
    m_player->setVideoOutput(m_video);
#endif

    m_message->setAlignment(Qt::AlignCenter);
    m_message->setWordWrap(true);
    m_message->setStyleSheet(QStringLiteral("color: %1; padding: 6px;").arg(c.warning.name()));
    m_message->hide();

    // Controles
    m_playButton->setToolTip(tr("Reproducir / pausa (Espacio)"));
    m_playButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_playButton->setIconSize(QSize(16, 16));
    m_playButton->setFixedSize(36, 28);
    m_playButton->setCursor(Qt::PointingHandCursor);
    m_playButton->setFocusPolicy(Qt::NoFocus);
    m_time->setFont(Theme::monoFont(10));
    m_time->setMinimumWidth(m_time->fontMetrics().horizontalAdvance(QStringLiteral("0:00:00.00 / 0:00:00.00")) + 8);
    m_muteButton->setText(tr("Silencio"));
    m_muteButton->setToolTip(tr("Silenciar la vista previa"));
    m_muteButton->setCheckable(true);
    m_muteButton->setFocusPolicy(Qt::NoFocus);
    m_volume->setRange(0, 100);
    m_volume->setFixedWidth(110);
    m_volume->setFocusPolicy(Qt::NoFocus);
    m_volume->setToolTip(tr("Volumen de la vista previa"));
    m_volume->setStyleSheet(QStringLiteral("QSlider::groove:horizontal { height: 4px; background: %1; border-radius: 2px; }"
                                           "QSlider::sub-page:horizontal { background: %2; border-radius: 2px; }"
                                           "QSlider::handle:horizontal { width: 12px; margin: -5px 0; border-radius: 6px; background: %3; }")
                                .arg(c.border.name(), c.accent.name(), c.foreground.name()));
    m_controls = new QHBoxLayout;
    m_controls->setContentsMargins(0, 6, 0, 0);
    m_controls->setSpacing(8);
    m_controls->addWidget(m_playButton);
    m_controls->addWidget(m_time);
    m_controls->addStretch(1);
    m_controls->addWidget(m_muteButton);
    m_controls->addWidget(m_volume);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_stack, 1);
    layout->addWidget(m_message);
    layout->addLayout(m_controls);

    const QSettings settings;
    m_volume->setValue(settings.value(QStringLiteral("preview/volume"), 80).toInt());
    m_muteButton->setChecked(settings.value(QStringLiteral("preview/muted"), false).toBool());
    connect(m_playButton, &QToolButton::clicked, this, &PreviewPanel::togglePlay);
    connect(m_volume, &QSlider::valueChanged, this, [this](int value) {
#ifdef BATCUT_HAS_MULTIMEDIA
        m_audio->setVolume(float(value) / 100.0f);
#endif
        QSettings().setValue(QStringLiteral("preview/volume"), value);
    });
    connect(m_muteButton, &QToolButton::toggled, this, [this](bool on) {
#ifdef BATCUT_HAS_MULTIMEDIA
        m_audio->setMuted(on);
#endif
        QSettings().setValue(QStringLiteral("preview/muted"), on);
    });

    // QMediaPlayer avisa de la posición pocas veces por segundo: mientras suena, el
    // cabezal se actualiza con un temporizador para que avance suave
    m_ticker->setInterval(33);
    connect(m_ticker, &QTimer::timeout, this, [this] {
        const double now = position();
        if (m_stopAt >= 0 && now >= m_stopAt) {
            pause();
            seek(m_stopAt);
            return;
        }
        updateTime();
        Q_EMIT positionChanged(now);
    });

#ifdef BATCUT_HAS_MULTIMEDIA
    m_audio->setVolume(float(m_volume->value()) / 100.0f);
    m_audio->setMuted(m_muteButton->isChecked());
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        if (state == QMediaPlayer::PlayingState)
            m_ticker->start();
        else
            m_ticker->stop();
        if (state != QMediaPlayer::PlayingState)
            m_stopAt = -1.0;
        updatePlayButton();
        updateTime();
        Q_EMIT positionChanged(position());
    });
    connect(m_player, &QMediaPlayer::positionChanged, this, [this] {
        if (!m_ticker->isActive()) {
            updateTime();
            Q_EMIT positionChanged(position());
        }
    });
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        // Vídeo recién cargado: se muestra el primer fotograma, en pausa
        if (status == QMediaPlayer::LoadedMedia && m_player->playbackState() == QMediaPlayer::StoppedState) {
            m_player->pause();
            if (m_position > 0)
                m_player->setPosition(qint64(m_position * 1000.0));
        }
        if (status == QMediaPlayer::InvalidMedia)
            showMessage(tr("Esta vista previa no puede reproducir el archivo. Puedes cortarlo igual indicando los segundos."));
    });
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error error, const QString &) {
        if (error != QMediaPlayer::NoError)
            showMessage(tr("Esta vista previa no puede reproducir el archivo. Puedes cortarlo igual indicando los segundos."));
    });
#endif
    clear();
}

PreviewPanel::~PreviewPanel()
{
#ifdef BATCUT_HAS_MULTIMEDIA
    m_player->stop();
#endif
}

void PreviewPanel::clear()
{
#ifdef BATCUT_HAS_MULTIMEDIA
    m_player->stop();
    m_player->setSource(QUrl());
#endif
    m_ticker->stop();
    m_duration = 0.0;
    m_position = 0.0;
    m_stopAt = -1.0;
    m_message->hide();
    m_stack->setCurrentWidget(m_emptyPage);
    m_playButton->setEnabled(false);
    updatePlayButton();
    updateTime();
}

void PreviewPanel::load(const QString &path, bool video, double duration, const QString &title, const QString &subtitle)
{
    clear();
    m_duration = duration;
    updateTime();
    m_audioTitle->setText(title);
    m_audioSubtitle->setText(subtitle);
#ifdef BATCUT_HAS_MULTIMEDIA
    m_stack->setCurrentWidget(video ? static_cast<QWidget *>(m_video) : m_audioPage);
    m_playButton->setEnabled(true);
    m_player->setSource(QUrl::fromLocalFile(path));
#else
    Q_UNUSED(path);
    m_stack->setCurrentWidget(m_audioPage);
    if (video)
        m_audioSubtitle->setText(subtitle + QLatin1Char('\n'));
    showMessage(tr("Vista previa no disponible: BatCut se compiló sin Qt Multimedia. "
                   "Puedes cortar igual con la línea de tiempo y los segundos."));
#endif
}

double PreviewPanel::position() const
{
#ifdef BATCUT_HAS_MULTIMEDIA
    if (!m_player->source().isEmpty() && m_player->mediaStatus() != QMediaPlayer::InvalidMedia
        && m_player->mediaStatus() != QMediaPlayer::LoadingMedia)
        return double(m_player->position()) / 1000.0;
#endif
    return m_position;
}

void PreviewPanel::addControl(QWidget *widget)
{
    m_controls->insertWidget(2, widget);   // tras el botón de reproducir y el tiempo
}

bool PreviewPanel::canPlay() const
{
#ifdef BATCUT_HAS_MULTIMEDIA
    return !m_player->source().isEmpty() && m_player->mediaStatus() != QMediaPlayer::InvalidMedia;
#else
    return false;
#endif
}

bool PreviewPanel::isPlaying() const
{
#ifdef BATCUT_HAS_MULTIMEDIA
    return m_player->playbackState() == QMediaPlayer::PlayingState;
#else
    return false;
#endif
}

void PreviewPanel::togglePlay()
{
#ifdef BATCUT_HAS_MULTIMEDIA
    if (m_player->source().isEmpty())
        return;
    if (isPlaying()) {
        m_player->pause();
    } else {
        m_stopAt = -1.0;
        m_player->play();
    }
#endif
}

void PreviewPanel::pause()
{
#ifdef BATCUT_HAS_MULTIMEDIA
    m_player->pause();
#endif
}

void PreviewPanel::seek(double seconds)
{
    m_position = std::max(0.0, seconds);
#ifdef BATCUT_HAS_MULTIMEDIA
    if (!m_player->source().isEmpty())
        m_player->setPosition(qint64(m_position * 1000.0));
#endif
    updateTime();
    Q_EMIT positionChanged(m_position);
}

void PreviewPanel::playRange(double start, double end)
{
#ifdef BATCUT_HAS_MULTIMEDIA
    if (m_player->source().isEmpty())
        return;
    seek(start);
    m_player->play();
    m_stopAt = end;   // después de play(): el cambio de estado lo pondría a -1
#else
    Q_UNUSED(start);
    Q_UNUSED(end);
#endif
}

void PreviewPanel::updatePlayButton()
{
    m_playButton->setIcon(playPauseIcon(isPlaying(), Theme::colors().foreground));
}

void PreviewPanel::updateTime()
{
    m_time->setText(QStringLiteral("%1 / %2").arg(Formats::formatClock(position()), Formats::formatClock(m_duration)));
}

void PreviewPanel::showMessage(const QString &text)
{
    m_message->setText(text);
    m_message->setVisible(!text.isEmpty());
}
