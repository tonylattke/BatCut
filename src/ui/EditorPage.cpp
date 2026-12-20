#include "EditorPage.h"

#include "Desktop.h"
#include "PreviewPanel.h"
#include "Theme.h"
#include "TimelineWidget.h"
#include "core/ExportJob.h"
#include "core/FfmpegCommands.h"
#include "core/Formats.h"
#include "core/Waveform.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QMimeData>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

const char *kOpenDirKey = "editor/openDir";
const char *kSaveDirKey = "editor/saveDir";
const char *kBitrateKey = "editor/bitrate";
constexpr int kCustomHeight = -1;

QLabel *hintLabel(QWidget *parent)
{
    auto *label = new QLabel(parent);
    Theme::makeHint(label);
    return label;
}

QString codecLabel(const QString &codec)
{
    static const QHash<QString, QString> names = {
        {QStringLiteral("h264"), QStringLiteral("H.264")},   {QStringLiteral("hevc"), QStringLiteral("H.265")},
        {QStringLiteral("av1"), QStringLiteral("AV1")},      {QStringLiteral("vp9"), QStringLiteral("VP9")},
        {QStringLiteral("mpeg4"), QStringLiteral("MPEG-4")}, {QStringLiteral("mp3"), QStringLiteral("MP3")},
        {QStringLiteral("aac"), QStringLiteral("AAC")},      {QStringLiteral("vorbis"), QStringLiteral("Vorbis")},
        {QStringLiteral("opus"), QStringLiteral("Opus")},    {QStringLiteral("flac"), QStringLiteral("FLAC")},
        {QStringLiteral("alac"), QStringLiteral("ALAC")},    {QStringLiteral("pcm_s16le"), QStringLiteral("PCM 16 bits")},
        {QStringLiteral("pcm_s24le"), QStringLiteral("PCM 24 bits")}, {QStringLiteral("pcm_s32le"), QStringLiteral("PCM 32 bits")},
        {QStringLiteral("pcm_f32le"), QStringLiteral("PCM 32 bits")},
    };
    return names.value(codec, codec.toUpper());
}

bool losslessCodec(const QString &codec)
{
    return codec == QLatin1String("flac") || codec == QLatin1String("alac") || codec.startsWith(QLatin1String("pcm_"));
}

QString seconds(double value)
{
    return QLocale().toString(value, 'f', 2) + QStringLiteral(" s");
}

} // namespace

EditorPage::EditorPage(QWidget *parent)
    : QWidget(parent)
    , m_preview(new PreviewPanel(this))
    , m_timeline(new TimelineWidget(this))
    , m_waveform(new Waveform(this))
{
    setAcceptDrops(true);

    auto *left = new QWidget(this);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(12, 12, 6, 12);
    leftLayout->setSpacing(10);
    leftLayout->addWidget(m_preview, 1);
    leftLayout->addWidget(m_timeline);
    leftLayout->addWidget(buildTrimBar());

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(left, 1);
    layout->addWidget(buildSidebar());

    // Vista previa ⇄ línea de tiempo ⇄ segundos
    connect(m_preview, &PreviewPanel::openRequested, this, &EditorPage::openDialog);
    connect(m_preview, &PreviewPanel::positionChanged, m_timeline, &TimelineWidget::setPosition);
    connect(m_timeline, &TimelineWidget::seekRequested, m_preview, &PreviewPanel::seek);
    connect(m_timeline, &TimelineWidget::rangeEdited, this, &EditorPage::setRange);
    connect(m_startSpin, &QDoubleSpinBox::valueChanged, this, [this](double value) { setRange(value, m_endSpin->value()); });
    connect(m_endSpin, &QDoubleSpinBox::valueChanged, this, [this](double value) { setRange(m_startSpin->value(), value); });
    connect(m_waveform, &Waveform::updated, this, [this] {
        m_timeline->setPeaks(m_waveform->peaks(), Waveform::kBinMs);
        if (!m_waveform->peaks().isEmpty())
            m_timeline->setMessage(QString());
    });
    connect(m_waveform, &Waveform::finished, this, [this](bool ok) {
        m_timeline->setMessage(ok || !loaded() ? QString() : tr("Sin forma de onda"));
    });

    // Atajos del editor: de ventana (la vista previa no toma el foco), pero Qt solo los
    // activa mientras esta página está visible, así que no afectan a «Convertir varios»
    auto shortcut = [this](const QKeySequence &keys, auto slot) {
        auto *s = new QShortcut(keys, this);
        s->setContext(Qt::WindowShortcut);
        connect(s, &QShortcut::activated, this, slot);
    };
    shortcut(QKeySequence(Qt::Key_Space), [this] {
        if (loaded())
            m_preview->togglePlay();
    });
    shortcut(QKeySequence(Qt::Key_I), [this] { mark(true); });
    shortcut(QKeySequence(Qt::Key_O), [this] { mark(false); });
    shortcut(QKeySequence(Qt::Key_P), [this] {
        if (loaded())
            m_preview->playRange(m_startSpin->value(), m_endSpin->value());
    });
    // Mover el cabezal: ←/→ 5 s, Mayús+←/→ 0,1 s; Inicio/Fin van a los extremos del corte.
    // Dentro de un campo de texto o un número esas teclas siguen siendo del campo: Qt les
    // da prioridad (ShortcutOverride) sobre los atajos de la ventana.
    auto seekBy = [this](double delta) {
        if (loaded())
            m_preview->seek(std::clamp(m_preview->position() + delta, 0.0, m_info.duration));
    };
    shortcut(QKeySequence(Qt::Key_Left), [seekBy] { seekBy(-5.0); });
    shortcut(QKeySequence(Qt::Key_Right), [seekBy] { seekBy(5.0); });
    shortcut(QKeySequence(Qt::SHIFT | Qt::Key_Left), [seekBy] { seekBy(-0.1); });
    shortcut(QKeySequence(Qt::SHIFT | Qt::Key_Right), [seekBy] { seekBy(0.1); });
    shortcut(QKeySequence(Qt::Key_Home), [this] {
        if (loaded())
            m_preview->seek(m_startSpin->value());
    });
    shortcut(QKeySequence(Qt::Key_End), [this] {
        if (loaded())
            m_preview->seek(m_endSpin->value());
    });

    closeFile();
}

EditorPage::~EditorPage() = default;

QWidget *EditorPage::buildTrimBar()
{
    auto *bar = new QWidget(this);
    auto spin = [bar] {
        auto *s = new QDoubleSpinBox(bar);
        s->setDecimals(2);
        s->setSingleStep(0.1);
        s->setSuffix(QStringLiteral(" s"));
        s->setKeyboardTracking(false);   // se aplica al terminar de escribir, no con cada cifra
        s->setAccelerated(true);
        s->setMinimumWidth(100);
        s->setFont(Theme::monoFont(10));
        return s;
    };
    m_startSpin = spin();
    m_startSpin->setToolTip(tr("Segundo de inicio del corte"));
    m_endSpin = spin();
    m_endSpin->setToolTip(tr("Segundo de final del corte"));
    m_markStart = new QPushButton(tr("Marcar inicio"), bar);
    m_markStart->setToolTip(tr("Poner el inicio en la posición actual (I)"));
    m_markEnd = new QPushButton(tr("Marcar fin"), bar);
    m_markEnd->setToolTip(tr("Poner el final en la posición actual (O)"));
    m_playCut = new QPushButton(tr("▶ Ver corte"), bar);
    m_playCut->setToolTip(tr("Reproducir solo el tramo elegido (P)"));
    m_toEnd = new QPushButton(tr("Hasta el final"), bar);
    m_toEnd->setToolTip(tr("Llevar el final al último segundo del archivo"));
    m_cutLength = new QLabel(bar);
    m_cutLength->setToolTip(tr("Duración del corte"));
    m_preview->addControl(m_playCut);

    connect(m_markStart, &QPushButton::clicked, this, [this] { mark(true); });
    connect(m_markEnd, &QPushButton::clicked, this, [this] { mark(false); });
    connect(m_playCut, &QPushButton::clicked, this, [this] { m_preview->playRange(m_startSpin->value(), m_endSpin->value()); });
    connect(m_toEnd, &QPushButton::clicked, this, [this] { setRange(m_startSpin->value(), m_info.duration); });

    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    layout->addWidget(new QLabel(tr("Inicio"), bar));
    layout->addWidget(m_startSpin);
    layout->addWidget(m_markStart);
    layout->addSpacing(12);
    layout->addWidget(new QLabel(tr("Fin"), bar));
    layout->addWidget(m_endSpin);
    layout->addWidget(m_markEnd);
    layout->addWidget(m_toEnd);
    layout->addStretch(1);
    layout->addWidget(m_cutLength);
    return bar;
}

QWidget *EditorPage::buildSidebar()
{
    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(6, 4, 12, 12);
    layout->setSpacing(4);

    // --- Archivo ---
    auto *fileBox = new QGroupBox(tr("Archivo"), content);
    m_fileName = new QLabel(fileBox);
    m_fileName->setWordWrap(true);
    m_fileName->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QFont nameFont = m_fileName->font();
    nameFont.setBold(true);
    m_fileName->setFont(nameFont);
    m_fileInfo = hintLabel(fileBox);
    m_fileInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_openButton = new QPushButton(tr("Abrir…"), fileBox);
    m_openButton->setToolTip(tr("Abrir un video o un audio (Ctrl+O)"));
    m_closeButton = new QPushButton(tr("Cerrar"), fileBox);
    connect(m_openButton, &QPushButton::clicked, this, &EditorPage::openDialog);
    connect(m_closeButton, &QPushButton::clicked, this, &EditorPage::closeFile);
    auto *fileButtons = new QHBoxLayout;
    fileButtons->addWidget(m_openButton);
    fileButtons->addWidget(m_closeButton);
    fileButtons->addStretch(1);
    auto *fileLayout = new QVBoxLayout(fileBox);
    fileLayout->addWidget(m_fileName);
    fileLayout->addWidget(m_fileInfo);
    fileLayout->addLayout(fileButtons);
    layout->addWidget(fileBox);

    // --- Salida ---
    m_outputBox = new QGroupBox(tr("Salida"), content);
    m_outputForm = new QFormLayout(m_outputBox);
    m_outputForm->setRowWrapPolicy(QFormLayout::WrapAllRows);
    m_outputForm->setVerticalSpacing(6);

    m_outputMode = new QComboBox(m_outputBox);
    m_outputMode->addItem(tr("El video completo (imagen y sonido)"));
    m_outputMode->addItem(tr("Solo el audio"));
    m_outputModeHint = hintLabel(m_outputBox);
    m_outputForm->addRow(tr("Guardar"), m_outputMode);
    m_outputForm->addRow(m_outputModeHint);

    m_resolution = new QComboBox(m_outputBox);
    m_resolution->addItem(tr("Original"), 0);
    for (int h : {2160, 1440, 1080, 720, 480, 360})
        m_resolution->addItem(QStringLiteral("%1p").arg(h), h);
    m_resolution->addItem(tr("Personalizada"), kCustomHeight);
    m_customHeight = new QSpinBox(m_outputBox);
    m_customHeight->setRange(64, 4320);
    m_customHeight->setSingleStep(2);
    m_customHeight->setValue(720);
    m_customHeight->setSuffix(tr(" píxeles"));
    m_resolutionHint = hintLabel(m_outputBox);
    m_outputForm->addRow(tr("Altura del video"), m_resolution);
    m_outputForm->addRow(tr("Altura personalizada"), m_customHeight);
    m_outputForm->addRow(m_resolutionHint);

    m_audioFormat = new QComboBox(m_outputBox);
    m_audioFormat->addItem(tr("MP3"), QStringLiteral(".mp3"));
    m_audioFormat->addItem(tr("M4A (AAC)"), QStringLiteral(".m4a"));
    m_audioFormat->addItem(tr("OGG (Vorbis)"), QStringLiteral(".ogg"));
    m_audioFormat->addItem(tr("WAV (sin compresión)"), QStringLiteral(".wav"));
    m_audioFormat->addItem(tr("FLAC (sin pérdida)"), QStringLiteral(".flac"));
    m_bitrate = new QComboBox(m_outputBox);
    for (int kbps : Formats::audioBitrates())
        m_bitrate->addItem(tr("%1 kbps").arg(kbps), kbps);
    const int savedBitrate = QSettings().value(QLatin1String(kBitrateKey), Formats::kDefaultBitrate).toInt();
    m_bitrate->setCurrentIndex(std::max(0, m_bitrate->findData(savedBitrate)));
    m_audioHint = hintLabel(m_outputBox);
    m_outputForm->addRow(tr("Formato de audio"), m_audioFormat);
    m_outputForm->addRow(tr("Calidad"), m_bitrate);
    m_outputForm->addRow(m_audioHint);

    m_exact = new QCheckBox(tr("Ajustar al segundo exacto"), m_outputBox);
    m_exact->setChecked(true);
    m_exactHint = hintLabel(m_outputBox);
    m_outputForm->addRow(m_exact);
    m_outputForm->addRow(m_exactHint);
    layout->addWidget(m_outputBox);

    connect(m_outputMode, &QComboBox::currentIndexChanged, this, &EditorPage::refreshOutput);
    connect(m_resolution, &QComboBox::currentIndexChanged, this, &EditorPage::refreshOutput);
    connect(m_customHeight, &QSpinBox::valueChanged, this, &EditorPage::refreshOutput);
    connect(m_audioFormat, &QComboBox::currentIndexChanged, this, &EditorPage::refreshOutput);
    connect(m_exact, &QCheckBox::toggled, this, &EditorPage::refreshOutput);
    connect(m_bitrate, &QComboBox::currentIndexChanged, this,
            [this] { QSettings().setValue(QLatin1String(kBitrateKey), m_bitrate->currentData().toInt()); });

    // --- Exportar ---
    auto *exportBox = new QGroupBox(tr("Exportar"), content);
    m_saveButton = new QPushButton(tr("Guardar como…"), exportBox);
    m_saveButton->setObjectName(QStringLiteral("primary"));
    m_saveButton->setCursor(Qt::PointingHandCursor);
    m_saveButton->setToolTip(tr("Elegir dónde guardar el resultado y exportarlo (Ctrl+S)"));
    m_progress = new QProgressBar(exportBox);
    m_progress->setRange(0, 1000);
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(8);
    m_status = new QLabel(exportBox);
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_cancelButton = new QPushButton(tr("Cancelar"), exportBox);
    m_showButton = new QPushButton(tr("Mostrar en la carpeta"), exportBox);
    connect(m_saveButton, &QPushButton::clicked, this, &EditorPage::saveAs);
    connect(m_cancelButton, &QPushButton::clicked, this, &EditorPage::cancelExport);
    connect(m_showButton, &QPushButton::clicked, this, &EditorPage::showInFolder);
    auto *saveShortcut = new QShortcut(QKeySequence::Save, this);
    saveShortcut->setContext(Qt::WindowShortcut);
    connect(saveShortcut, &QShortcut::activated, this, [this] {
        if (m_saveButton->isEnabled())
            saveAs();
    });
    auto *exportButtons = new QHBoxLayout;
    exportButtons->addWidget(m_saveButton);
    exportButtons->addWidget(m_cancelButton);
    exportButtons->addWidget(m_showButton);
    exportButtons->addStretch(1);
    auto *exportLayout = new QVBoxLayout(exportBox);
    exportLayout->addLayout(exportButtons);
    exportLayout->addWidget(m_progress);
    exportLayout->addWidget(m_status);
    layout->addWidget(exportBox);
    layout->addStretch(1);

    auto *scroll = new QScrollArea(this);
    scroll->setWidget(content);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedWidth(360);
    return scroll;
}

// ---------------------------------------------------------------------------
// Abrir y cerrar
// ---------------------------------------------------------------------------

void EditorPage::openDialog()
{
    if (isExporting())
        return;
    QString dir = QSettings().value(QLatin1String(kOpenDirKey)).toString();
    if (loaded())
        dir = QFileInfo(m_path).absolutePath();
    const QString path = QFileDialog::getOpenFileName(this, tr("Abrir un video o un audio"), dir, Formats::openFilter());
    if (!path.isEmpty())
        openFile(path);
}

void EditorPage::openFile(const QString &path)
{
    if (isExporting()) {
        QMessageBox::information(this, tr("Exportación en curso"),
                                 tr("Espera a que termine la exportación o cancélala antes de abrir otro archivo."));
        return;
    }
    const int generation = ++m_openGeneration;
    m_status->setText(tr("Leyendo %1…").arg(QFileInfo(path).fileName()));
    m_status->setStyleSheet(QString());
    MediaProbe::probeAsync(this, path, [this, path, generation](bool ok, const MediaInfo &info, const QString &error) {
        if (generation != m_openGeneration)
            return;   // se pidió otro archivo mientras tanto
        if (!ok) {
            setStatus(QString(), false);
            QMessageBox::warning(this, tr("No se pudo abrir"),
                                 QStringLiteral("%1\n\n%2").arg(QDir::toNativeSeparators(path), error));
            return;
        }
        applyFile(path, info);
    });
}

void EditorPage::applyFile(const QString &path, const MediaInfo &info)
{
    m_path = QFileInfo(path).absoluteFilePath();
    m_info = info;
    QSettings().setValue(QLatin1String(kOpenDirKey), QFileInfo(m_path).absolutePath());
    const bool video = info.kind == Formats::Kind::Video;
    const QString ext = Formats::extensionOf(m_path);

    // Salida por defecto: el video tal cual; un audio, en su mismo formato si se puede
    {
        const QSignalBlocker b1(m_outputMode), b2(m_audioFormat), b3(m_resolution), b4(m_exact);
        m_outputMode->setCurrentIndex(0);
        const int same = m_audioFormat->findData(ext);
        m_audioFormat->setCurrentIndex(same >= 0 ? same : 0);
        m_resolution->setCurrentIndex(0);
        m_exact->setChecked(true);
    }

    QStringList subtitle;
    subtitle << Formats::label(ext);
    if (!info.audioCodec.isEmpty() && codecLabel(info.audioCodec) != Formats::label(ext))
        subtitle << codecLabel(info.audioCodec);
    subtitle << Formats::formatClock(info.duration);
    m_preview->load(m_path, video, info.duration, QFileInfo(m_path).completeBaseName(),
                    subtitle.join(QStringLiteral(" · ")));

    m_timeline->setDuration(info.duration);
    m_timeline->setPosition(0.0);
    m_timeline->setPeaks({}, Waveform::kBinMs);
    for (QDoubleSpinBox *spin : {m_startSpin, m_endSpin}) {
        const QSignalBlocker blocker(spin);
        spin->setRange(0.0, info.duration);
    }
    setRange(0.0, info.duration);
    if (info.hasAudio()) {
        m_timeline->setMessage(tr("Calculando la forma de onda…"));
        m_waveform->start(m_path);
    } else {
        m_waveform->stop();
        m_timeline->setMessage(tr("Este video no tiene audio"));
    }

    m_lastOutput.clear();
    m_progress->setValue(0);
    setStatus(QString(), false);
    refreshInfo();
    refreshOutput();
    m_timeline->setFocus();   // los atajos del editor funcionan nada más abrir
    Q_EMIT fileChanged(m_path);
}

void EditorPage::closeFile()
{
    if (isExporting())
        return;
    ++m_openGeneration;
    m_path.clear();
    m_info = MediaInfo();
    m_waveform->stop();
    m_preview->clear();
    m_timeline->setDuration(0.0);
    m_timeline->setPeaks({}, Waveform::kBinMs);
    m_timeline->setMessage(QString());
    for (QDoubleSpinBox *spin : {m_startSpin, m_endSpin}) {
        const QSignalBlocker blocker(spin);
        spin->setRange(0.0, 0.0);
        spin->setValue(0.0);
    }
    m_lastOutput.clear();
    m_progress->setValue(0);
    setStatus(QString(), false);
    refreshInfo();
    refreshCut();
    refreshOutput();
    Q_EMIT fileChanged(QString());
}

void EditorPage::dragEnterEvent(QDragEnterEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (urls.size() == 1 && urls.first().isLocalFile() && !Formats::extensionOf(urls.first().toLocalFile()).isEmpty()
        && !isExporting())
        event->acceptProposedAction();
}

void EditorPage::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty())
        openFile(urls.first().toLocalFile());
    event->acceptProposedAction();
}

// ---------------------------------------------------------------------------
// Corte
// ---------------------------------------------------------------------------

void EditorPage::setRange(double start, double end)
{
    const double duration = m_info.duration;
    start = std::clamp(start, 0.0, std::max(0.0, duration));
    end = std::clamp(end, 0.0, std::max(0.0, duration));
    {
        const QSignalBlocker b1(m_startSpin), b2(m_endSpin);
        m_startSpin->setValue(start);
        m_endSpin->setValue(end);
    }
    // Con el valor redondeado del cuadro (centésimas), para que todo coincida
    m_timeline->setRange(m_startSpin->value(), m_endSpin->value());
    refreshCut();
}

void EditorPage::mark(bool start)
{
    if (!loaded())
        return;
    const double now = m_preview->position();
    if (start)
        setRange(now, std::max(now, m_endSpin->value()));
    else
        setRange(std::min(now, m_startSpin->value()), now);
}

// ---------------------------------------------------------------------------
// Estado de la interfaz
// ---------------------------------------------------------------------------

bool EditorPage::audioOutput() const
{
    if (m_info.kind == Formats::Kind::Audio)
        return true;
    return m_info.kind == Formats::Kind::Video && m_outputMode->currentIndex() == 1;
}

QString EditorPage::outputExtension() const
{
    return audioOutput() ? m_audioFormat->currentData().toString() : Formats::extensionOf(m_path);
}

int EditorPage::selectedHeight() const
{
    const int value = m_resolution->currentData().toInt();
    if (value != kCustomHeight)
        return value;
    const int custom = m_customHeight->value();
    return custom - (custom % 2);
}

void EditorPage::refreshInfo()
{
    if (!loaded()) {
        m_fileName->setText(tr("Ningún archivo abierto"));
        m_fileInfo->setText(tr("Abre un video MP4 o MKV, o un audio, para cortarlo o convertirlo."));
        m_closeButton->setEnabled(false);
        return;
    }
    m_fileName->setText(QFileInfo(m_path).fileName());
    m_fileName->setToolTip(QDir::toNativeSeparators(m_path));
    QStringList parts;
    parts << Formats::formatClock(m_info.duration);
    if (m_info.kind == Formats::Kind::Video && m_info.width > 0)
        parts << QStringLiteral("%1×%2").arg(m_info.width).arg(m_info.height);
    const QString container = Formats::label(Formats::extensionOf(m_path));
    parts << container;
    if (m_info.kind == Formats::Kind::Video && !m_info.codec.isEmpty())
        parts << codecLabel(m_info.codec);
    if (!m_info.audioCodec.isEmpty() && codecLabel(m_info.audioCodec) != container)
        parts << codecLabel(m_info.audioCodec);
    if (m_info.sampleRate > 0)
        parts << tr("%1 kHz").arg(QLocale().toString(m_info.sampleRate / 1000.0, 'g', 3));
    if (m_info.channels == 1)
        parts << tr("mono");
    else if (m_info.channels == 2)
        parts << tr("estéreo");
    else if (m_info.channels > 2)
        parts << tr("%1 canales").arg(m_info.channels);
    if (m_info.kind == Formats::Kind::Audio && m_info.bitrate > 0 && !losslessCodec(m_info.audioCodec))
        parts << tr("%1 kbps").arg(std::lround(m_info.bitrate / 1000.0));
    parts << Formats::formatBytes(m_info.size);
    m_fileInfo->setText(parts.join(QStringLiteral(" · ")));
    m_closeButton->setEnabled(true);
}

void EditorPage::refreshCut()
{
    const double start = m_startSpin->value();
    const double end = m_endSpin->value();
    const bool valid = end - start >= 0.05;
    if (!loaded()) {
        m_cutLength->setText(QString());
    } else if (valid) {
        m_cutLength->setText(tr("Corte: %1").arg(Formats::formatClock(end - start)));
        m_cutLength->setStyleSheet(QString());
    } else {
        m_cutLength->setText(tr("El final debe ser mayor que el inicio"));
        m_cutLength->setStyleSheet(QStringLiteral("color: %1;").arg(Theme::colors().error.name()));
    }
    refreshButtons();
}

void EditorPage::refreshOutput()
{
    const bool video = m_info.kind == Formats::Kind::Video;
    const bool extracting = audioOutput();
    const QString container = Formats::label(Formats::extensionOf(m_path));

    // Guardar: video completo / solo el audio (solo con un video)
    m_outputForm->setRowVisible(m_outputMode, video);
    const bool noTrack = video && !m_info.hasAudio();
    if (noTrack && m_outputMode->currentIndex() == 1) {
        const QSignalBlocker blocker(m_outputMode);
        m_outputMode->setCurrentIndex(0);
    }
    if (auto *model = qobject_cast<QStandardItemModel *>(m_outputMode->model())) {
        if (QStandardItem *item = model->item(1))
            item->setEnabled(!noTrack);
    }
    m_outputModeHint->setText(noTrack ? tr("Este video no tiene pista de audio.") : QString());
    m_outputForm->setRowVisible(m_outputModeHint, noTrack);

    // Opciones de video
    const bool showVideo = video && !extracting;
    const int height = selectedHeight();
    m_outputForm->setRowVisible(m_resolution, showVideo);
    m_outputForm->setRowVisible(m_customHeight, showVideo && m_resolution->currentData().toInt() == kCustomHeight);
    m_outputForm->setRowVisible(m_resolutionHint, showVideo);
    const bool scaling = height > 0 && height != m_info.height;
    if (height <= 0 || m_info.height <= 0) {
        m_resolutionHint->setText(tr("La altura manda: el ancho se calcula para mantener la proporción."));
    } else if (!scaling) {
        m_resolutionHint->setText(tr("La altura coincide con el original (%1×%2), así que no se reescala.")
                                      .arg(m_info.width).arg(m_info.height));
    } else {
        int width = int(std::lround(double(m_info.width) * height / m_info.height));
        width += width % 2;
        m_resolutionHint->setText((height > m_info.height ? tr("Se ampliará a unos %1×%2 píxeles, sin deformar.")
                                                          : tr("Quedará en unos %1×%2 píxeles, sin deformar."))
                                      .arg(width).arg(height));
    }

    // Opciones de audio
    const QString fmt = m_audioFormat->currentData().toString();
    const bool lossless = Formats::isLossless(fmt);
    m_outputForm->setRowVisible(m_audioFormat, extracting);
    m_outputForm->setRowVisible(m_bitrate, extracting && !lossless);
    m_outputForm->setRowVisible(m_audioHint, extracting);
    QString hint;
    if (fmt == QLatin1String(".wav"))
        hint = tr("WAV guarda el audio sin comprimir: ocupa mucho más que los demás formatos.");
    else if (fmt == QLatin1String(".flac"))
        hint = tr("FLAC comprime sin perder calidad.");
    else if (fmt == QLatin1String(".mp3"))
        hint = tr("Más kbps es más calidad y más tamaño. 192 kbps suele bastar; 320 kbps es lo máximo en MP3.");
    else
        hint = tr("Más kbps es más calidad y más tamaño. 192 kbps suele bastar.");
    if (lossless && (video || !losslessCodec(m_info.audioCodec)) && loaded())
        hint += QLatin1Char(' ') + tr("No recupera la calidad que el original ya había perdido.");
    m_audioHint->setText(hint);

    // Ajustar al segundo exacto
    const QString ext = Formats::extensionOf(m_path);
    bool forceExact = false;
    QString exactHint;
    if (extracting) {
        const bool same = fmt == ext;
        forceExact = !same || lossless;
        if (video)
            exactHint = tr("Se guarda solo el sonido del video, en %1, y el corte respeta los segundos indicados.")
                            .arg(Formats::label(fmt));
        else if (same && lossless)
            exactHint = tr("El corte respeta los segundos indicados. %1 se vuelve a guardar sin perder calidad.")
                            .arg(Formats::label(fmt));
        else if (!same)
            exactHint = tr("Se convierte de %1 a %2 y el corte respeta los segundos indicados.")
                            .arg(container, Formats::label(fmt));
        else if (m_exact->isChecked())
            exactHint = tr("El audio se vuelve a codificar en %1 para respetar los segundos indicados.").arg(Formats::label(fmt));
        else
            exactHint = tr("El corte es inmediato y no se recomprime. Puede desviarse unas centésimas de segundo.");
    } else if (video) {
        forceExact = scaling;
        const bool audio = m_info.hasAudio();
        if (scaling && audio)
            exactHint = tr("Al cambiar la altura, el corte respeta los segundos y se comprime en H.264. "
                           "El audio se copia y el archivo sigue siendo %1.").arg(container);
        else if (scaling)
            exactHint = tr("Al cambiar la altura, el corte respeta los segundos y se comprime en H.264. "
                           "El archivo sigue siendo %1.").arg(container);
        else if (m_exact->isChecked() && audio)
            exactHint = tr("El corte respeta los segundos indicados. El video se comprime en H.264 dentro del mismo "
                           "%1 y el audio se copia.").arg(container);
        else if (m_exact->isChecked())
            exactHint = tr("El corte respeta los segundos indicados. El video se comprime en H.264 dentro del mismo %1.")
                            .arg(container);
        else
            exactHint = tr("El corte es inmediato y no se recomprime. Puede empezar en el fotograma clave anterior "
                           "al segundo elegido.");
    }
    if (forceExact) {
        const QSignalBlocker blocker(m_exact);
        m_exact->setChecked(true);
    }
    m_exact->setEnabled(loaded() && !forceExact && !isExporting());
    m_exactHint->setText(exactHint);
    m_outputForm->setRowVisible(m_exact, loaded());
    m_outputForm->setRowVisible(m_exactHint, loaded() && !exactHint.isEmpty());
    m_outputBox->setVisible(loaded());

    m_saveButton->setText(audioOutput() && loaded() ? tr("Guardar audio como…")
                                                    : (video ? tr("Guardar video como…") : tr("Guardar como…")));
    refreshButtons();
}

void EditorPage::refreshButtons()
{
    const bool busy = isExporting();
    const bool ready = loaded() && !busy;
    const bool validCut = m_endSpin->value() - m_startSpin->value() >= 0.05;
    m_saveButton->setEnabled(ready && validCut);
    m_cancelButton->setVisible(busy);
    m_showButton->setVisible(!busy && !m_lastOutput.isEmpty() && QFileInfo::exists(m_lastOutput));
    m_progress->setVisible(busy || m_progress->value() > 0);
    m_openButton->setEnabled(!busy);
    m_closeButton->setEnabled(ready);
    for (QWidget *w : {static_cast<QWidget *>(m_startSpin), static_cast<QWidget *>(m_endSpin),
                       static_cast<QWidget *>(m_markStart), static_cast<QWidget *>(m_markEnd),
                       static_cast<QWidget *>(m_toEnd), static_cast<QWidget *>(m_outputMode),
                       static_cast<QWidget *>(m_resolution), static_cast<QWidget *>(m_customHeight),
                       static_cast<QWidget *>(m_audioFormat), static_cast<QWidget *>(m_bitrate)})
        w->setEnabled(ready);
    m_playCut->setEnabled(loaded() && m_preview->canPlay());
    m_timeline->setEnabled(loaded());
    setAcceptDrops(!busy);
}

void EditorPage::setStatus(const QString &text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(text.isEmpty() ? QString()
                                           : QStringLiteral("color: %1;").arg((error ? Theme::colors().error
                                                                                     : Theme::colors().ok).name()));
}

// ---------------------------------------------------------------------------
// Exportar
// ---------------------------------------------------------------------------

bool EditorPage::isExporting() const
{
    return m_job && m_job->isRunning();
}

void EditorPage::cancelExport()
{
    if (m_job)
        m_job->cancel();
}

void EditorPage::saveAs()
{
    if (!loaded() || isExporting())
        return;
    double start = m_startSpin->value();
    double end = m_endSpin->value();
    QString error;
    if (!Formats::validateRange(&start, &end, m_info.duration, &error)) {
        setStatus(error, true);
        return;
    }
    const bool video = m_info.kind == Formats::Kind::Video;
    const bool extracting = audioOutput();
    int height = 0;
    if (video && !extracting) {
        height = Formats::normalizeHeight(selectedHeight(), m_info.height, &error);
        if (height < 0) {
            setStatus(error, true);
            return;
        }
    }

    // Nombre propuesto: una conversión pura conserva el nombre; un corte añade _edit
    const QFileInfo source(m_path);
    const QString ext = outputExtension();
    const bool sameFormat = ext == Formats::extensionOf(m_path);
    const QString suggested = Formats::safeOutputName(
        source.completeBaseName() + (extracting && !sameFormat ? QString() : QStringLiteral("_edit")), ext, source.fileName());
    QString dir = QSettings().value(QLatin1String(kSaveDirKey)).toString();
    if (dir.isEmpty() || !QFileInfo(dir).isDir())
        dir = source.absolutePath();
    const QString filter = QStringLiteral("%1 (*%2)").arg(Formats::label(ext), ext);
    QString output = QFileDialog::getSaveFileName(this, extracting ? tr("Guardar el audio") : tr("Guardar el video"),
                                                  QDir(dir).filePath(suggested), filter);
    if (output.isEmpty())
        return;
    if (QFileInfo(output).suffix().compare(ext.mid(1), Qt::CaseInsensitive) != 0)
        output += ext;   // el formato lo decide la salida elegida, no lo que se escriba
    output = QFileInfo(output).absoluteFilePath();
    if (QFileInfo(output) == source) {
        QMessageBox::warning(this, tr("Elige otro nombre"),
                             tr("No se puede guardar encima del archivo original mientras está abierto."));
        return;
    }
    QSettings().setValue(QLatin1String(kSaveDirKey), QFileInfo(output).absolutePath());

    QList<QStringList> attempts;
    if (extracting) {
        FfmpegCommands::AudioOptions o;
        o.start = start;
        o.duration = end - start;
        o.inputExtension = Formats::extensionOf(m_path);
        o.outputExtension = ext;
        o.bitrate = m_bitrate->currentData().toInt();
        o.exact = m_exact->isChecked();
        o.highBitDepth = m_info.bitsPerSample > 16;
        attempts = FfmpegCommands::audioAttempts(m_path, output, o);
    } else {
        FfmpegCommands::VideoOptions o;
        o.start = start;
        o.duration = end - start;
        o.height = height;
        o.extension = ext;
        o.exact = m_exact->isChecked() || height > 0;
        attempts = FfmpegCommands::videoAttempts(m_path, output, o);
    }

    m_preview->pause();
    auto *job = new ExportJob(this);
    m_job = job;
    const double duration = end - start;
    connect(job, &ExportJob::progress, this, [this, duration](double fraction, double processed) {
        m_progress->setValue(int(fraction * 1000));
        setStatus(tr("Exportando… %1% · %2 de %3")
                      .arg(int(fraction * 100))
                      .arg(seconds(std::min(processed, duration)), seconds(duration)),
                  false);
        m_status->setStyleSheet(QString());
    });
    connect(job, &ExportJob::finished, this, [this, job, output](ExportJob::Result result, const QString &message) {
        job->deleteLater();
        m_job = nullptr;
        onExportFinished(int(result), message, output);
    });
    m_lastOutput.clear();
    m_progress->setValue(0);
    m_progress->setVisible(true);
    setStatus(tr("Preparando…"), false);
    m_status->setStyleSheet(QString());
    job->start(attempts, output, duration);
    refreshOutput();
}

void EditorPage::onExportFinished(int result, const QString &error, const QString &output)
{
    switch (ExportJob::Result(result)) {
    case ExportJob::Result::Done: {
        m_lastOutput = output;
        m_progress->setValue(1000);
        setStatus(tr("Guardado: %1").arg(QFileInfo(output).fileName()), false);
        // Comprobación del resultado: duración y, en un video, tamaño final
        MediaProbe::probeAsync(this, output, [this, output](bool ok, const MediaInfo &info, const QString &) {
            if (!ok || output != m_lastOutput)
                return;
            QStringList parts{tr("Guardado: %1").arg(QFileInfo(output).fileName()), Formats::formatClock(info.duration)};
            if (info.kind == Formats::Kind::Video && info.width > 0)
                parts << QStringLiteral("%1×%2").arg(info.width).arg(info.height);
            parts << Formats::formatBytes(info.size);
            setStatus(parts.join(QStringLiteral(" · ")), false);
        });
        break;
    }
    case ExportJob::Result::Cancelled:
        m_progress->setValue(0);
        setStatus(tr("Exportación cancelada. No se guardó nada."), false);
        m_status->setStyleSheet(QString());
        break;
    case ExportJob::Result::Failed:
        m_progress->setValue(0);
        setStatus(error, true);
        break;
    }
    refreshOutput();
}

void EditorPage::showInFolder()
{
    Desktop::showInFolder(m_lastOutput);
}
