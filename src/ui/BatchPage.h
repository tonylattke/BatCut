#pragma once

#include "core/BatchJob.h"

#include <QPointer>
#include <QWidget>

class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QRadioButton;
class QTreeWidget;
class QTreeWidgetItem;

// Modo «Convertir varios»: una lista de audios y vídeos que se convierten completos a un
// mismo formato de audio (de los vídeos se guarda solo el sonido).
class BatchPage : public QWidget
{
    Q_OBJECT
public:
    explicit BatchPage(QWidget *parent = nullptr);

    bool isConverting() const;
    void cancel();
    // Añade archivos o carpetas (con sus subcarpetas) a la lista
    void addPaths(const QStringList &paths);

public Q_SLOTS:
    void addFilesDialog();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    enum Column { NameColumn, SizeColumn, StatusColumn };
    enum Role { PathRole = Qt::UserRole, StateRole, OutputRole };

    QWidget *buildList();
    QWidget *buildSidebar();

    void addFolderDialog();
    void removeSelected();
    void clearList();
    void showContextMenu(const QPoint &pos);

    void chooseDestination();
    QString destination() const;   // vacío = junto a cada archivo

    void start();
    void onItemChanged(int jobIndex);
    void onFinished(int done, int failed, bool cancelled);
    void setRowState(QTreeWidgetItem *row, BatchJob::State state, double progress = 0.0, const QString &error = QString(),
                     const QString &output = QString());

    QList<QTreeWidgetItem *> rowsToConvert() const;
    void refresh();
    void saveSettings() const;
    void setStatus(const QString &text, bool error = false);

    QPointer<BatchJob> m_job;
    QList<QTreeWidgetItem *> m_jobRows;   // fila de cada archivo del trabajo en curso
    QString m_lastFolder;                 // para «Abrir carpeta» al terminar

    QTreeWidget *m_list;
    QLabel *m_emptyHint;
    QPushButton *m_addFiles;
    QPushButton *m_addFolder;
    QPushButton *m_remove;
    QPushButton *m_clear;
    QLabel *m_summary;

    QComboBox *m_format;
    QComboBox *m_bitrate;
    QLabel *m_formatHint;
    QRadioButton *m_besideOriginal;
    QRadioButton *m_inFolder;
    QLineEdit *m_folder;
    QPushButton *m_chooseFolder;
    QLabel *m_destinationHint;
    QPushButton *m_convert;
    QPushButton *m_cancel;
    QPushButton *m_openFolder;
    QProgressBar *m_progress;
    QLabel *m_status;
};
