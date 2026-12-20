#include "PreferencesDialog.h"

#include "ShellIntegration.h"
#include "Theme.h"
#include "core/FfmpegTools.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

QGroupBox *group(const QString &title, QFormLayout **form, QWidget *parent)
{
    auto *box = new QGroupBox(title, parent);
    *form = new QFormLayout(box);
    (*form)->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    (*form)->setHorizontalSpacing(14);
    (*form)->setVerticalSpacing(8);
    return box;
}

QLabel *hint(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    Theme::makeHint(label);
    return label;
}

// ffmpeg dentro de la carpeta escrita (o de su subcarpeta bin)
QString ffmpegIn(const QString &folder)
{
#ifdef Q_OS_WIN
    const QString name = QStringLiteral("ffmpeg.exe");
#else
    const QString name = QStringLiteral("ffmpeg");
#endif
    for (const QString &candidate : {QDir(folder).filePath(name), QDir(folder).filePath(QStringLiteral("bin/") + name)})
        if (QFileInfo(candidate).isFile())
            return QDir::toNativeSeparators(candidate);
    return QString();
}

} // namespace

PreferencesDialog::PreferencesDialog(const Values &values, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Preferencias"));
    setMinimumWidth(520);

    QFormLayout *general = nullptr;
    auto *generalBox = group(tr("General"), &general, this);
    m_language = new QComboBox(generalBox);
    m_language->addItem(I18n::displayName(I18n::Language::English), int(I18n::Language::English));
    m_language->addItem(I18n::displayName(I18n::Language::Spanish), int(I18n::Language::Spanish));
    m_language->setCurrentIndex(m_language->findData(int(values.language)));
    general->addRow(tr("Idioma"), m_language);
    general->addRow(QString(), hint(tr("El cambio de idioma se aplica al reiniciar BatCut."), generalBox));
    if (ShellIntegration::isSupported()) {
        m_shellIntegration = new QCheckBox(tr("Mostrar «Editar con BatCut» y «Convertir con BatCut» en el Explorador"),
                                           generalBox);
        m_shellIntegration->setToolTip(tr("En el clic derecho de los videos y audios admitidos y de las carpetas, y en "
                                          "«Abrir con» (solo para tu usuario; no necesita permisos de administrador)."));
        m_shellIntegration->setChecked(values.shellIntegration);
        general->addRow(QString(), m_shellIntegration);
    }

    QFormLayout *ffmpeg = nullptr;
    auto *ffmpegBox = group(tr("FFmpeg"), &ffmpeg, this);
    m_ffmpegFolder = new QLineEdit(QDir::toNativeSeparators(values.ffmpegFolder), ffmpegBox);
    m_ffmpegFolder->setPlaceholderText(tr("Automático: junto a BatCut o en el PATH"));
    auto *browse = new QPushButton(tr("Examinar…"), ffmpegBox);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString folder = QFileDialog::getExistingDirectory(this, tr("Carpeta de FFmpeg"), m_ffmpegFolder->text());
        if (!folder.isEmpty())
            m_ffmpegFolder->setText(QDir::toNativeSeparators(folder));
    });
    auto *row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(m_ffmpegFolder, 1);
    row->addWidget(browse);
    ffmpeg->addRow(tr("Carpeta"), row);
    m_detected = hint(QString(), ffmpegBox);
    m_detected->setTextInteractionFlags(Qt::TextSelectableByMouse);
    ffmpeg->addRow(QString(), m_detected);
    connect(m_ffmpegFolder, &QLineEdit::textChanged, this, &PreferencesDialog::updateDetected);
    updateDetected();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(generalBox);
    layout->addWidget(ffmpegBox);
    layout->addStretch(1);
    layout->addWidget(buttons);
}

void PreferencesDialog::updateDetected()
{
    const QString folder = m_ffmpegFolder->text().trimmed();
    if (folder.isEmpty()) {
        // Sin carpeta elegida: lo que se encuentra solo (sin contar la carpeta guardada)
        const QString found = FfmpegTools::automaticFfmpeg();
        m_detected->setText(found.isEmpty() ? tr("No se encuentra ffmpeg junto a BatCut ni en el PATH.")
                                            : tr("Se usará: %1").arg(QDir::toNativeSeparators(found)));
        return;
    }
    const QString found = ffmpegIn(folder);
    m_detected->setText(found.isEmpty() ? tr("En esa carpeta no hay ffmpeg.") : tr("Se usará: %1").arg(found));
}

PreferencesDialog::Values PreferencesDialog::values() const
{
    Values v;
    v.language = I18n::Language(m_language->currentData().toInt());
    v.ffmpegFolder = QDir::fromNativeSeparators(m_ffmpegFolder->text().trimmed());
    v.shellIntegration = m_shellIntegration && m_shellIntegration->isChecked();
    return v;
}
