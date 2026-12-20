#include "BatchPage.h"

#include "Desktop.h"
#include "Theme.h"
#include "core/Formats.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSet>
#include <QSettings>
#include <QShortcut>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace {

const char *kFormatKey = "batch/format";
const char *kBitrateKey = "batch/bitrate";
const char *kInFolderKey = "batch/inFolder";
const char *kFolderKey = "batch/folder";
const char *kAddDirKey = "batch/addDir";

QLabel *hintLabel(QWidget *parent)
{
    auto *label = new QLabel(parent);
    Theme::makeHint(label);
    return label;
}

} // namespace

BatchPage::BatchPage(QWidget *parent)
    : QWidget(parent)
{
    setAcceptDrops(true);
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(buildList(), 1);
    layout->addWidget(buildSidebar());

    // Ajustes de la última vez
    const QSettings settings;
    const int format = m_format->findData(settings.value(QLatin1String(kFormatKey), QStringLiteral(".mp3")).toString());
    m_format->setCurrentIndex(std::max(0, format));
    const int bitrate = m_bitrate->findData(settings.value(QLatin1String(kBitrateKey), Formats::kDefaultBitrate).toInt());
    m_bitrate->setCurrentIndex(std::max(0, bitrate));
    m_folder->setText(QDir::toNativeSeparators(settings.value(QLatin1String(kFolderKey)).toString()));
    (settings.value(QLatin1String(kInFolderKey), false).toBool() ? m_inFolder : m_besideOriginal)->setChecked(true);

    connect(m_format, &QComboBox::currentIndexChanged, this, [this] {
        saveSettings();
        refresh();
    });
    connect(m_bitrate, &QComboBox::currentIndexChanged, this, [this] { saveSettings(); });
    connect(m_inFolder, &QRadioButton::toggled, this, [this] {
        saveSettings();
        refresh();
    });
    connect(m_folder, &QLineEdit::textChanged, this, [this] {
        saveSettings();
        refresh();
    });
    refresh();
}

bool BatchPage::eventFilter(QObject *watched, QEvent *event)
{
    // El aviso de lista vacía ocupa siempre todo el área de la tabla
    if (watched == m_list->viewport() && event->type() == QEvent::Resize)
        m_emptyHint->setGeometry(m_list->viewport()->rect());
    return QWidget::eventFilter(watched, event);
}

// ---------------------------------------------------------------------------
// Construcción
// ---------------------------------------------------------------------------

QWidget *BatchPage::buildList()
{
    auto *panel = new QWidget(this);
    m_addFiles = new QPushButton(tr("Añadir archivos…"), panel);
    m_addFiles->setToolTip(tr("Audios y videos (Ctrl+O)"));
    m_addFolder = new QPushButton(tr("Añadir carpeta…"), panel);
    m_addFolder->setToolTip(tr("Todos los audios y videos de una carpeta y sus subcarpetas"));
    m_remove = new QPushButton(tr("Quitar"), panel);
    m_remove->setToolTip(tr("Quitar los archivos seleccionados de la lista (Supr)"));
    m_clear = new QPushButton(tr("Vaciar la lista"), panel);
    connect(m_addFiles, &QPushButton::clicked, this, &BatchPage::addFilesDialog);
    connect(m_addFolder, &QPushButton::clicked, this, &BatchPage::addFolderDialog);
    connect(m_remove, &QPushButton::clicked, this, &BatchPage::removeSelected);
    connect(m_clear, &QPushButton::clicked, this, &BatchPage::clearList);
    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(6);
    buttons->addWidget(m_addFiles);
    buttons->addWidget(m_addFolder);
    buttons->addStretch(1);
    buttons->addWidget(m_remove);
    buttons->addWidget(m_clear);

    m_list = new QTreeWidget(panel);
    m_list->setColumnCount(3);
    m_list->setHeaderLabels({tr("Archivo"), tr("Tamaño"), tr("Estado")});
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setAlternatingRowColors(true);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    m_list->setTextElideMode(Qt::ElideMiddle);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(NameColumn, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(SizeColumn, QHeaderView::ResizeToContents);
    m_list->header()->setSectionResizeMode(StatusColumn, QHeaderView::Interactive);
    m_list->header()->resizeSection(StatusColumn, 230);
    m_list->setStyleSheet(QStringLiteral("QTreeWidget { background: %1; border: 1px solid %2; border-radius: 4px; }"
                                         "QTreeWidget::item { padding: 3px 2px; }"
                                         "QHeaderView::section { background: %3; color: %4; border: none;"
                                         " border-right: 1px solid %2; border-bottom: 1px solid %2; padding: 4px 6px; }")
                              .arg(Theme::colors().background.name(), Theme::colors().border.name(),
                                   Theme::colors().backgroundAlt.name(), Theme::colors().muted.name()));
    connect(m_list, &QTreeWidget::itemSelectionChanged, this, &BatchPage::refresh);
    connect(m_list, &QWidget::customContextMenuRequested, this, &BatchPage::showContextMenu);
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, [](QTreeWidgetItem *item) {
        const QString output = item->data(StatusColumn, OutputRole).toString();
        Desktop::showInFolder(output.isEmpty() ? item->data(NameColumn, PathRole).toString() : output);
    });

    // Lista vacía: una invitación en el centro (encima de la tabla)
    m_emptyHint = new QLabel(tr("Arrastra aquí audios, videos o carpetas enteras\n\n"
                                "MP3 · M4A · OGG · WAV · FLAC · OPUS · AAC · MP4 · MKV\n"
                                "De los videos se guarda solo el audio."),
                             m_list->viewport());
    // Color propio: la hoja de estilo de la tabla anularía la paleta gris de las pistas
    m_emptyHint->setStyleSheet(QStringLiteral("color: %1; background: transparent;").arg(Theme::colors().muted.name()));
    m_emptyHint->setAlignment(Qt::AlignCenter);
    m_emptyHint->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_list->viewport()->installEventFilter(this);

    m_summary = hintLabel(panel);

    auto *remove = new QShortcut(QKeySequence::Delete, m_list);
    remove->setContext(Qt::WidgetShortcut);
    connect(remove, &QShortcut::activated, this, &BatchPage::removeSelected);

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(12, 12, 6, 12);
    layout->setSpacing(8);
    layout->addLayout(buttons);
    layout->addWidget(m_list, 1);
    layout->addWidget(m_summary);
    return panel;
}

QWidget *BatchPage::buildSidebar()
{
    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(6, 4, 12, 12);
    layout->setSpacing(4);

    // --- Formato ---
    auto *formatBox = new QGroupBox(tr("Formato de salida"), content);
    m_format = new QComboBox(formatBox);
    m_format->addItem(tr("MP3"), QStringLiteral(".mp3"));
    m_format->addItem(tr("M4A (AAC)"), QStringLiteral(".m4a"));
    m_format->addItem(tr("OGG (Vorbis)"), QStringLiteral(".ogg"));
    m_format->addItem(tr("WAV (sin compresión)"), QStringLiteral(".wav"));
    m_format->addItem(tr("FLAC (sin pérdida)"), QStringLiteral(".flac"));
    m_bitrate = new QComboBox(formatBox);
    for (int kbps : Formats::audioBitrates())
        m_bitrate->addItem(tr("%1 kbps").arg(kbps), kbps);
    m_formatHint = hintLabel(formatBox);
    auto *formatLayout = new QVBoxLayout(formatBox);
    formatLayout->addWidget(new QLabel(tr("Convertir todos a"), formatBox));
    formatLayout->addWidget(m_format);
    auto *bitrateLabel = new QLabel(tr("Calidad"), formatBox);
    bitrateLabel->setObjectName(QStringLiteral("bitrateLabel"));
    formatLayout->addWidget(bitrateLabel);
    formatLayout->addWidget(m_bitrate);
    formatLayout->addWidget(m_formatHint);
    layout->addWidget(formatBox);

    // --- Destino ---
    auto *destBox = new QGroupBox(tr("Dónde guardar"), content);
    m_besideOriginal = new QRadioButton(tr("Junto a cada archivo original"), destBox);
    m_inFolder = new QRadioButton(tr("Todos en esta carpeta:"), destBox);
    auto *group = new QButtonGroup(destBox);
    group->addButton(m_besideOriginal);
    group->addButton(m_inFolder);
    m_folder = new QLineEdit(destBox);
    m_folder->setPlaceholderText(tr("Elige una carpeta…"));
    m_chooseFolder = new QPushButton(tr("Elegir…"), destBox);
    connect(m_chooseFolder, &QPushButton::clicked, this, &BatchPage::chooseDestination);
    auto *folderRow = new QHBoxLayout;
    folderRow->setContentsMargins(22, 0, 0, 0);
    folderRow->addWidget(m_folder, 1);
    folderRow->addWidget(m_chooseFolder);
    m_destinationHint = hintLabel(destBox);
    m_destinationHint->setText(tr("Cada archivo conserva su nombre y solo cambia la extensión. Nunca se sobrescribe "
                                  "nada: si el nombre ya existe, se guarda como «nombre (1)»."));
    auto *destLayout = new QVBoxLayout(destBox);
    destLayout->addWidget(m_besideOriginal);
    destLayout->addWidget(m_inFolder);
    destLayout->addLayout(folderRow);
    destLayout->addWidget(m_destinationHint);
    layout->addWidget(destBox);

    // --- Convertir ---
    auto *runBox = new QGroupBox(tr("Convertir"), content);
    m_convert = new QPushButton(tr("Convertir"), runBox);
    m_convert->setObjectName(QStringLiteral("primary"));
    m_convert->setCursor(Qt::PointingHandCursor);
    m_cancel = new QPushButton(tr("Cancelar"), runBox);
    m_openFolder = new QPushButton(tr("Abrir la carpeta"), runBox);
    m_progress = new QProgressBar(runBox);
    m_progress->setRange(0, 1000);
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(8);
    m_status = new QLabel(runBox);
    m_status->setWordWrap(true);
    connect(m_convert, &QPushButton::clicked, this, &BatchPage::start);
    connect(m_cancel, &QPushButton::clicked, this, &BatchPage::cancel);
    connect(m_openFolder, &QPushButton::clicked, this, [this] {
        if (!m_lastFolder.isEmpty())
            Desktop::openFolder(m_lastFolder);
    });
    auto *runButtons = new QHBoxLayout;
    runButtons->addWidget(m_convert);
    runButtons->addWidget(m_cancel);
    runButtons->addWidget(m_openFolder);
    runButtons->addStretch(1);
    auto *runLayout = new QVBoxLayout(runBox);
    runLayout->addLayout(runButtons);
    runLayout->addWidget(m_progress);
    runLayout->addWidget(m_status);
    layout->addWidget(runBox);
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
// Lista
// ---------------------------------------------------------------------------

void BatchPage::addPaths(const QStringList &paths)
{
    if (isConverting())
        return;
    int skipped = 0;
    const QStringList files = Formats::collectMediaFiles(paths, &skipped);
    QSet<QString> present;
    for (int i = 0; i < m_list->topLevelItemCount(); ++i)
        present.insert(m_list->topLevelItem(i)->data(NameColumn, PathRole).toString());
    int added = 0, repeated = 0;
    for (const QString &file : files) {
        if (present.contains(file)) {
            ++repeated;
            continue;
        }
        present.insert(file);
        const QFileInfo info(file);
        auto *row = new QTreeWidgetItem(m_list);
        row->setText(NameColumn, info.fileName());
        row->setToolTip(NameColumn, QDir::toNativeSeparators(file));
        row->setData(NameColumn, PathRole, file);
        row->setText(SizeColumn, Formats::formatBytes(info.size()));
        row->setTextAlignment(SizeColumn, Qt::AlignRight | Qt::AlignVCenter);
        if (Formats::kindOfExtension(Formats::extensionOf(file)) == Formats::Kind::Video)
            row->setText(NameColumn, info.fileName() + QStringLiteral("  ") + tr("(video)"));
        setRowState(row, BatchJob::State::Pending);
        ++added;
    }
    QStringList notes;
    if (added)
        notes << tr("Archivos añadidos: %1.").arg(added);
    if (repeated)
        notes << tr("Ya estaban en la lista: %1.").arg(repeated);
    if (skipped)
        notes << tr("Ignorados por no ser audio ni video compatible: %1.").arg(skipped);
    if (!added && !repeated && !skipped)
        notes << tr("No se encontró ningún audio ni video compatible.");
    setStatus(notes.join(QLatin1Char(' ')), added == 0 && skipped > 0);
    refresh();
}

void BatchPage::addFilesDialog()
{
    if (isConverting())
        return;
    const QString dir = QSettings().value(QLatin1String(kAddDirKey)).toString();
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Añadir audios o videos"), dir, Formats::openFilter());
    if (files.isEmpty())
        return;
    QSettings().setValue(QLatin1String(kAddDirKey), QFileInfo(files.first()).absolutePath());
    addPaths(files);
}

void BatchPage::addFolderDialog()
{
    if (isConverting())
        return;
    const QString dir = QSettings().value(QLatin1String(kAddDirKey)).toString();
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Añadir una carpeta"), dir);
    if (folder.isEmpty())
        return;
    QSettings().setValue(QLatin1String(kAddDirKey), folder);
    addPaths({folder});
}

void BatchPage::removeSelected()
{
    if (isConverting())
        return;
    qDeleteAll(m_list->selectedItems());
    setStatus(QString());
    refresh();
}

void BatchPage::clearList()
{
    if (isConverting())
        return;
    m_list->clear();
    m_progress->setValue(0);
    m_lastFolder.clear();
    setStatus(QString());
    refresh();
}

void BatchPage::showContextMenu(const QPoint &pos)
{
    QTreeWidgetItem *row = m_list->itemAt(pos);
    if (!row)
        return;
    QMenu menu(this);
    const QString output = row->data(StatusColumn, OutputRole).toString();
    if (!output.isEmpty())
        menu.addAction(tr("Mostrar el resultado en la carpeta"), this, [output] { Desktop::showInFolder(output); });
    const QString path = row->data(NameColumn, PathRole).toString();
    menu.addAction(tr("Mostrar el original en la carpeta"), this, [path] { Desktop::showInFolder(path); });
    menu.addSeparator();
    menu.addAction(tr("Quitar de la lista"), this, &BatchPage::removeSelected)->setEnabled(!isConverting());
    menu.exec(m_list->viewport()->mapToGlobal(pos));
}

void BatchPage::dragEnterEvent(QDragEnterEvent *event)
{
    if (isConverting())
        return;
    for (const QUrl &url : event->mimeData()->urls()) {
        if (url.isLocalFile()) {
            event->acceptProposedAction();
            return;
        }
    }
}

void BatchPage::dropEvent(QDropEvent *event)
{
    QStringList paths;
    for (const QUrl &url : event->mimeData()->urls())
        if (url.isLocalFile())
            paths << url.toLocalFile();
    event->acceptProposedAction();
    addPaths(paths);
}

// ---------------------------------------------------------------------------
// Destino y estado
// ---------------------------------------------------------------------------

void BatchPage::chooseDestination()
{
    QString start = QDir::fromNativeSeparators(m_folder->text().trimmed());
    if (start.isEmpty())
        start = QSettings().value(QLatin1String(kAddDirKey)).toString();
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Carpeta donde guardar los archivos convertidos"), start);
    if (folder.isEmpty())
        return;
    m_folder->setText(QDir::toNativeSeparators(folder));
    m_inFolder->setChecked(true);
}

QString BatchPage::destination() const
{
    return m_inFolder->isChecked() ? QDir::fromNativeSeparators(m_folder->text().trimmed()) : QString();
}

void BatchPage::saveSettings() const
{
    QSettings settings;
    settings.setValue(QLatin1String(kFormatKey), m_format->currentData().toString());
    settings.setValue(QLatin1String(kBitrateKey), m_bitrate->currentData().toInt());
    settings.setValue(QLatin1String(kInFolderKey), m_inFolder->isChecked());
    settings.setValue(QLatin1String(kFolderKey), QDir::fromNativeSeparators(m_folder->text().trimmed()));
}

void BatchPage::setStatus(const QString &text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color: %1;").arg(Theme::colors().error.name()) : QString());
}

void BatchPage::setRowState(QTreeWidgetItem *row, BatchJob::State state, double progress, const QString &error,
                            const QString &output)
{
    const Theme::Colors &c = Theme::colors();
    row->setData(StatusColumn, StateRole, int(state));
    row->setData(StatusColumn, OutputRole, output);
    QString text;
    QColor color = c.muted;
    QString tip;
    switch (state) {
    case BatchJob::State::Pending:
        text = tr("Pendiente");
        break;
    case BatchJob::State::Running:
        text = tr("Convirtiendo… %1%").arg(int(progress * 100));
        color = c.accent;
        break;
    case BatchJob::State::Done:
        text = QStringLiteral("✓ ") + QFileInfo(output).fileName();
        color = c.ok;
        tip = QDir::toNativeSeparators(output);
        break;
    case BatchJob::State::Failed:
        text = tr("Error: %1").arg(error);
        color = c.error;
        tip = error;
        break;
    case BatchJob::State::Cancelled:
        text = tr("Cancelado");
        break;
    }
    row->setText(StatusColumn, text);
    row->setForeground(StatusColumn, color);
    row->setToolTip(StatusColumn, tip);
}

QList<QTreeWidgetItem *> BatchPage::rowsToConvert() const
{
    // Los que aún no se convirtieron; si ya estaban todos, se vuelven a convertir todos
    QList<QTreeWidgetItem *> pending, all;
    for (int i = 0; i < m_list->topLevelItemCount(); ++i) {
        QTreeWidgetItem *row = m_list->topLevelItem(i);
        all << row;
        if (BatchJob::State(row->data(StatusColumn, StateRole).toInt()) != BatchJob::State::Done)
            pending << row;
    }
    return pending.isEmpty() ? all : pending;
}

void BatchPage::refresh()
{
    const bool busy = isConverting();
    const int count = m_list->topLevelItemCount();
    m_emptyHint->setVisible(count == 0);
    m_emptyHint->setGeometry(m_list->viewport()->rect());

    int done = 0, failed = 0;
    qint64 size = 0;
    for (int i = 0; i < count; ++i) {
        QTreeWidgetItem *row = m_list->topLevelItem(i);
        size += QFileInfo(row->data(NameColumn, PathRole).toString()).size();
        const auto state = BatchJob::State(row->data(StatusColumn, StateRole).toInt());
        done += state == BatchJob::State::Done;
        failed += state == BatchJob::State::Failed;
    }
    QStringList summary;
    if (count) {
        summary << tr("Archivos: %1").arg(count) << Formats::formatBytes(size);
        if (done)
            summary << tr("Convertidos: %1").arg(done);
        if (failed)
            summary << tr("Con error: %1").arg(failed);
    }
    m_summary->setText(summary.join(QStringLiteral(" · ")));

    // Formato
    const QString fmt = m_format->currentData().toString();
    const bool lossless = Formats::isLossless(fmt);
    m_bitrate->setVisible(!lossless);
    if (QWidget *label = findChild<QLabel *>(QStringLiteral("bitrateLabel")))
        label->setVisible(!lossless);
    QString hint = tr("Se convierte cada archivo completo. De los videos se guarda solo el audio.");
    if (fmt == QLatin1String(".wav"))
        hint += QLatin1Char(' ') + tr("WAV no comprime: los archivos ocuparán mucho más.");
    else if (fmt == QLatin1String(".flac"))
        hint += QLatin1Char(' ') + tr("FLAC comprime sin perder calidad.");
    else
        hint += QLatin1Char(' ') + tr("192 kbps suele bastar.");
    m_formatHint->setText(hint);

    // Destino
    const bool inFolder = m_inFolder->isChecked();
    m_folder->setEnabled(inFolder && !busy);
    m_chooseFolder->setEnabled(!busy);
    m_besideOriginal->setEnabled(!busy);
    m_inFolder->setEnabled(!busy);
    m_format->setEnabled(!busy);
    m_bitrate->setEnabled(!busy);

    // Botones
    const int toConvert = count ? int(rowsToConvert().size()) : 0;
    const bool allDone = count && done == count;
    m_convert->setEnabled(!busy && count && (!inFolder || !destination().isEmpty()));
    m_convert->setText(busy ? tr("Convirtiendo…")
                            : allDone ? tr("Convertir todo de nuevo")
                                      : toConvert ? tr("Convertir (%1)").arg(toConvert) : tr("Convertir"));
    m_cancel->setVisible(busy);
    m_openFolder->setVisible(!busy && !m_lastFolder.isEmpty());
    m_progress->setVisible(busy || m_progress->value() > 0);
    m_addFiles->setEnabled(!busy);
    m_addFolder->setEnabled(!busy);
    m_remove->setEnabled(!busy && !m_list->selectedItems().isEmpty());
    m_clear->setEnabled(!busy && count);
    setAcceptDrops(!busy);
}

// ---------------------------------------------------------------------------
// Conversión
// ---------------------------------------------------------------------------

bool BatchPage::isConverting() const
{
    return m_job && m_job->isRunning();
}

void BatchPage::cancel()
{
    if (m_job)
        m_job->cancel();
}

void BatchPage::start()
{
    if (isConverting())
        return;
    const QString folder = destination();
    QString error;
    if (m_inFolder->isChecked() && !BatchJob::checkDestination(folder, &error)) {
        setStatus(error, true);
        return;
    }
    m_jobRows = rowsToConvert();
    if (m_jobRows.isEmpty())
        return;
    QStringList paths;
    for (QTreeWidgetItem *row : std::as_const(m_jobRows)) {
        paths << row->data(NameColumn, PathRole).toString();
        setRowState(row, BatchJob::State::Pending);
    }

    BatchJob::Options options;
    options.outputExtension = m_format->currentData().toString();
    options.bitrate = m_bitrate->currentData().toInt();
    options.destination = folder;
    auto *job = new BatchJob(paths, options, this);
    m_job = job;
    connect(job, &BatchJob::itemChanged, this, &BatchPage::onItemChanged);
    connect(job, &BatchJob::progress, this, [this](double fraction) { m_progress->setValue(int(fraction * 1000)); });
    connect(job, &BatchJob::finished, this, &BatchPage::onFinished);
    m_lastFolder = folder;
    m_progress->setValue(0);
    m_progress->setVisible(true);
    setStatus(tr("Convirtiendo…"));
    job->start();
    refresh();
}

void BatchPage::onItemChanged(int jobIndex)
{
    if (!m_job || jobIndex < 0 || jobIndex >= m_jobRows.size())
        return;
    const BatchJob::Item &item = m_job->items().at(jobIndex);
    QTreeWidgetItem *row = m_jobRows.at(jobIndex);
    setRowState(row, item.state, item.progress, item.error, item.output);
    if (item.state == BatchJob::State::Running)
        m_list->scrollToItem(row);
    if (item.state == BatchJob::State::Done && m_lastFolder.isEmpty())
        m_lastFolder = QFileInfo(item.output).absolutePath();   // «junto al original»: la del primero
    const int finished = m_job->doneCount() + m_job->failedCount();
    if (m_job->isRunning())
        setStatus(tr("Convirtiendo… %1 de %2").arg(finished + (item.state == BatchJob::State::Running ? 1 : 0)).arg(m_jobRows.size()));
}

void BatchPage::onFinished(int done, int failed, bool cancelled)
{
    if (m_job)
        m_job->deleteLater();
    m_job = nullptr;
    m_jobRows.clear();
    QStringList parts;
    parts << (cancelled ? tr("Conversión cancelada.") : tr("Listo."));
    parts << tr("Convertidos: %1.").arg(done);
    if (failed)
        parts << tr("Con error: %1 (pasa el ratón por encima del error para leerlo entero).").arg(failed);
    setStatus(parts.join(QLatin1Char(' ')), failed > 0 && done == 0);
    m_progress->setValue(cancelled ? 0 : 1000);
    refresh();
}
