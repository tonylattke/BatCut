#pragma once

#include "ModeSwitch.h"

#include <QMainWindow>

class BatchPage;
class EditorPage;
class QFrame;
class QLabel;
class QStackedWidget;
class QToolButton;

// Ventana principal: barra superior con el interruptor de modo y una página por modo.
class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    // Rutas de la línea de comandos o del Explorador: un archivo abre el editor; varios archivos,
    // carpetas o `batch` los añaden a «Convertir varios»
    void openPaths(const QStringList &paths, bool batch);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildMenus();
    QWidget *buildTopBar();
    void refreshFfmpeg();
    void showPreferences();
    void showAbout();
    void showShortcuts();
    void chooseLanguage();

    ModeSwitch *m_modeSwitch;
    EditorPage *m_editor;
    BatchPage *m_batch;
    QStackedWidget *m_pages;
    QFrame *m_banner;
    QLabel *m_ffmpegStatus;
    QToolButton *m_languageButton;
};
