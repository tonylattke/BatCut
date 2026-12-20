#include "MainWindow.h"

#include "I18n.h"
#include "PreferencesDialog.h"
#include "ShellIntegration.h"
#include "Theme.h"
#include "core/FfmpegTools.h"
#include "ui/BatchPage.h"
#include "ui/EditorPage.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_modeSwitch(new ModeSwitch(this))
    , m_editor(new EditorPage(this))
    , m_batch(new BatchPage(this))
    , m_pages(new QStackedWidget(this))
    , m_banner(new QFrame(this))
    , m_ffmpegStatus(new QLabel(this))
    , m_languageButton(new QToolButton(this))
{
    setWindowTitle(QStringLiteral("BatCut"));
    resize(1200, 800);
    setMinimumSize(900, 600);

    // Aviso de FFmpeg ausente, encima de las páginas
    m_banner->setObjectName(QStringLiteral("banner"));
    auto *bannerText = new QLabel(tr("No encuentro FFmpeg (ffmpeg y ffprobe), que BatCut necesita para leer y "
                                     "exportar. Vuelve a ejecutar build.bat para descargarlo o indica su carpeta en "
                                     "Preferencias."),
                                  m_banner);
    bannerText->setWordWrap(true);
    auto *bannerButton = new QPushButton(tr("Preferencias…"), m_banner);
    connect(bannerButton, &QPushButton::clicked, this, &MainWindow::showPreferences);
    auto *bannerLayout = new QHBoxLayout(m_banner);
    bannerLayout->setContentsMargins(12, 8, 8, 8);
    bannerLayout->addWidget(bannerText, 1);
    bannerLayout->addWidget(bannerButton);
    m_banner->hide();

    m_pages->addWidget(m_editor);
    connect(m_editor, &EditorPage::fileChanged, this, [this](const QString &path) {
        setWindowTitle(path.isEmpty() ? QStringLiteral("BatCut")
                                      : QStringLiteral("%1 — BatCut").arg(QFileInfo(path).fileName()));
    });
    m_pages->addWidget(m_batch);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(buildTopBar());
    auto *bannerWrap = new QWidget(central);
    auto *bannerWrapLayout = new QVBoxLayout(bannerWrap);
    bannerWrapLayout->setContentsMargins(12, 12, 12, 0);
    bannerWrapLayout->addWidget(m_banner);
    layout->addWidget(bannerWrap);
    layout->addWidget(m_pages, 1);
    setCentralWidget(central);

    connect(m_modeSwitch, &ModeSwitch::modeChanged, this, [this](ModeSwitch::Mode mode) {
        m_pages->setCurrentIndex(int(mode));
    });

    // Barra de estado: versión de FFmpeg a la izquierda, idioma a la derecha
    m_languageButton->setObjectName(QStringLiteral("languageButton"));
    m_languageButton->setText(I18n::displayName(I18n::currentLanguage()));
    m_languageButton->setToolTip(tr("Idioma de la interfaz"));
    m_languageButton->setCursor(Qt::PointingHandCursor);
    connect(m_languageButton, &QToolButton::clicked, this, &MainWindow::chooseLanguage);
    statusBar()->addWidget(m_ffmpegStatus, 1);
    statusBar()->addPermanentWidget(m_languageButton);

    buildMenus();

    QSettings settings;
    restoreGeometry(settings.value(QStringLiteral("window/geometry")).toByteArray());
    m_modeSwitch->setMode(ModeSwitch::Mode(settings.value(QStringLiteral("window/mode"), 0).toInt() == 1 ? 1 : 0));
    m_pages->setCurrentIndex(int(m_modeSwitch->mode()));

    // Buscar FFmpeg tras mostrar la ventana: ffmpeg -version tarda un instante
    QTimer::singleShot(0, this, &MainWindow::refreshFfmpeg);
}

QWidget *MainWindow::buildTopBar()
{
    auto *bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("topBar"));
    bar->setAttribute(Qt::WA_StyledBackground);
    auto *icon = new QLabel(bar);
    icon->setPixmap(QIcon(QStringLiteral(":/logo.png")).pixmap(22, 22));
    auto *title = new QLabel(QStringLiteral("BatCut"), bar);
    title->setObjectName(QStringLiteral("appTitle"));
    auto *layout = new QHBoxLayout(bar);
    layout->setContentsMargins(12, 6, 12, 6);
    layout->addWidget(icon);
    layout->addWidget(title);
    layout->addStretch(1);
    layout->addWidget(m_modeSwitch);
    return bar;
}

void MainWindow::buildMenus()
{
    QMenu *file = menuBar()->addMenu(tr("&Archivo"));
    // En el editor abre un archivo; en «Convertir varios» añade archivos a la lista
    QAction *open = file->addAction(tr("&Abrir…"), this, [this] {
        if (m_modeSwitch->mode() == ModeSwitch::Batch)
            m_batch->addFilesDialog();
        else
            m_editor->openDialog();
    });
    open->setShortcut(QKeySequence::Open);
    file->addSeparator();
    QAction *prefs = file->addAction(tr("&Preferencias…"), this, &MainWindow::showPreferences);
    prefs->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma));
    prefs->setMenuRole(QAction::PreferencesRole);
    file->addSeparator();
    QAction *quit = file->addAction(tr("&Salir"), this, &QWidget::close);
    quit->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));
    quit->setMenuRole(QAction::QuitRole);

    QMenu *view = menuBar()->addMenu(tr("&Ver"));
    QAction *edit = view->addAction(tr("Editar un archivo"), this, [this] { m_modeSwitch->setMode(ModeSwitch::Edit); });
    edit->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_1));
    QAction *batch = view->addAction(tr("Convertir varios"), this, [this] { m_modeSwitch->setMode(ModeSwitch::Batch); });
    batch->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_2));

    QMenu *help = menuBar()->addMenu(tr("A&yuda"));
    help->addAction(tr("Atajos de &teclado"), this, &MainWindow::showShortcuts)->setShortcut(QKeySequence::HelpContents);
    help->addSeparator();
    help->addAction(tr("&Acerca de BatCut"), this, &MainWindow::showAbout)->setMenuRole(QAction::AboutRole);
}

void MainWindow::refreshFfmpeg()
{
    const bool ok = FfmpegTools::available();
    m_banner->setVisible(!ok);
    if (!ok) {
        m_ffmpegStatus->setText(tr("FFmpeg: no encontrado"));
        m_ffmpegStatus->setToolTip(QString());
        return;
    }
    QString version = FfmpegTools::version();
    // "ffmpeg version 7.1-full_build-www.gyan.dev Copyright…" → "7.1-full_build-www.gyan.dev"
    version = version.section(QLatin1Char(' '), 2, 2);
    m_ffmpegStatus->setText(version.isEmpty() ? tr("FFmpeg listo") : tr("FFmpeg %1").arg(version));
    m_ffmpegStatus->setToolTip(QDir::toNativeSeparators(FfmpegTools::ffmpeg()));
}

void MainWindow::showPreferences()
{
    PreferencesDialog::Values values;
    values.language = I18n::currentLanguage();
    values.ffmpegFolder = FfmpegTools::configuredFolder();
    values.shellIntegration = ShellIntegration::isRegistered();
    PreferencesDialog dialog(values, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const PreferencesDialog::Values chosen = dialog.values();
    FfmpegTools::setConfiguredFolder(chosen.ffmpegFolder);
    refreshFfmpeg();
    if (ShellIntegration::isSupported() && chosen.shellIntegration != values.shellIntegration) {
        QString error;
        if (!ShellIntegration::setRegistered(chosen.shellIntegration, &error))
            QMessageBox::warning(this, tr("Explorador de Windows"), error);
    }
    if (chosen.language != values.language) {
        I18n::setLanguage(chosen.language);
        QMessageBox::information(this, tr("Idioma"), tr("El nuevo idioma se aplicará la próxima vez que abras BatCut."));
    }
}

void MainWindow::chooseLanguage()
{
    QMenu menu(this);
    const I18n::Language current = I18n::currentLanguage();
    for (I18n::Language language : {I18n::Language::English, I18n::Language::Spanish}) {
        QAction *action = menu.addAction(I18n::displayName(language));
        action->setCheckable(true);
        action->setChecked(language == current);
        connect(action, &QAction::triggered, this, [this, language, current] {
            if (language == current)
                return;
            I18n::setLanguage(language);
            QMessageBox::information(this, tr("Idioma"), tr("El nuevo idioma se aplicará la próxima vez que abras BatCut."));
        });
    }
    menu.exec(m_languageButton->mapToGlobal(QPoint(0, -menu.sizeHint().height())));
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, tr("Acerca de BatCut"),
                       tr("<b>BatCut %1</b><br>Editor de video y audio con FFmpeg.<br><br>"
                          "Corta videos y audios, cambia la resolución, convierte entre formatos y extrae el "
                          "sonido de los videos.")
                               .arg(QApplication::applicationVersion())
                           + QStringLiteral("<br><br>")
                           + tr("Usa <a href=\"https://ffmpeg.org\">FFmpeg</a> (%1) y Qt %2.")
                                 .arg(FfmpegTools::version().section(QLatin1Char(' '), 2, 2).toHtmlEscaped(),
                                      QString::fromLatin1(qVersion())));
}

void MainWindow::showShortcuts()
{
    const QStringList rows = {
        tr("Editar un archivo"), QString(),
        QStringLiteral("Ctrl+O"), tr("Abrir un video o un audio"),
        QStringLiteral("Ctrl+S"), tr("Guardar como…"),
        tr("Espacio"), tr("Reproducir / pausa"),
        QStringLiteral("I / O"), tr("Marcar el inicio / el fin en la posición actual"),
        QStringLiteral("P"), tr("Ver el corte"),
        QStringLiteral("← / →"), tr("Retroceder / avanzar 5 segundos"),
        tr("Mayús") + QStringLiteral("+← / →"), tr("Retroceder / avanzar 0,1 segundos"),
        tr("Inicio / Fin"), tr("Ir al inicio / al fin del corte"),
        tr("Convertir varios"), QString(),
        QStringLiteral("Ctrl+O"), tr("Añadir archivos"),
        tr("Supr"), tr("Quitar los seleccionados"),
        tr("General"), QString(),
        QStringLiteral("Ctrl+1 / Ctrl+2"), tr("Editar un archivo / Convertir varios"),
        QStringLiteral("Ctrl+,"), tr("Preferencias"),
        QStringLiteral("F1"), tr("Esta ayuda"),
    };
    QString html = QStringLiteral("<table cellspacing='0' cellpadding='3'>");
    for (int i = 0; i + 1 < rows.size(); i += 2) {
        if (rows.at(i + 1).isEmpty())
            html += QStringLiteral("<tr><td colspan='2'><br><b>%1</b></td></tr>").arg(rows.at(i).toHtmlEscaped());
        else
            html += QStringLiteral("<tr><td style='padding-right:18px'><code>%1</code></td><td>%2</td></tr>")
                        .arg(rows.at(i).toHtmlEscaped(), rows.at(i + 1).toHtmlEscaped());
    }
    html += QStringLiteral("</table>");
    QMessageBox box(this);
    box.setWindowTitle(tr("Atajos de teclado"));
    box.setTextFormat(Qt::RichText);
    box.setText(html);
    box.setStandardButtons(QMessageBox::Close);
    box.exec();
}

void MainWindow::openPaths(const QStringList &paths, bool batch)
{
    if (paths.isEmpty())
        return;
    // Un solo archivo va al editor; varios archivos o carpetas, a «Convertir varios»
    const bool single = paths.size() == 1 && QFileInfo(paths.first()).isFile();
    if (batch || !single) {
        m_modeSwitch->setMode(ModeSwitch::Batch);
        m_batch->addPaths(paths);
    } else {
        m_modeSwitch->setMode(ModeSwitch::Edit);
        m_editor->openFile(paths.first());
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_editor->isExporting() || m_batch->isConverting()) {
        const QString text = m_editor->isExporting()
            ? tr("Hay una exportación en curso. Si cierras BatCut se cancelará y no se guardará nada. "
                 "¿Cerrar de todos modos?")
            : tr("Hay una conversión en curso. Si cierras BatCut se cancelará; los archivos ya convertidos "
                 "se conservan. ¿Cerrar de todos modos?");
        const auto answer = QMessageBox::question(this, tr("Trabajo en curso"), text,
                                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            event->ignore();
            return;
        }
        m_editor->cancelExport();
        m_batch->cancel();
    }
    QSettings settings;
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("window/mode"), int(m_modeSwitch->mode()));
    event->accept();
}
