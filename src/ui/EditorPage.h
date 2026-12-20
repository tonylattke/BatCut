#pragma once

#include "core/MediaProbe.h"

#include <QPointer>
#include <QWidget>

class ExportJob;
class PreviewPanel;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QGroupBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;
class TimelineWidget;
class Waveform;

// Modo «Editar un archivo»: vista previa y línea de tiempo a la izquierda; a la derecha,
// el archivo, las opciones de salida y la exportación.
class EditorPage : public QWidget
{
    Q_OBJECT
public:
    explicit EditorPage(QWidget *parent = nullptr);
    ~EditorPage() override;

    bool isExporting() const;
    void cancelExport();

public Q_SLOTS:
    void openDialog();
    void openFile(const QString &path);
    void closeFile();

Q_SIGNALS:
    void fileChanged(const QString &path);   // vacío al cerrar

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    QWidget *buildSidebar();
    QWidget *buildTrimBar();
    void applyFile(const QString &path, const MediaInfo &info);
    void setRange(double start, double end);
    void mark(bool start);

    bool loaded() const { return !m_path.isEmpty(); }
    bool audioOutput() const;
    QString outputExtension() const;
    int selectedHeight() const;   // 0 = original, -1 = personalizada sin valor

    void refreshInfo();
    void refreshCut();
    void refreshOutput();
    void refreshButtons();

    void saveAs();
    void onExportFinished(int result, const QString &error, const QString &output);
    void showInFolder();
    void setStatus(const QString &text, bool error);

    // Estado
    QString m_path;
    MediaInfo m_info;
    int m_openGeneration = 0;
    QPointer<ExportJob> m_job;
    QString m_lastOutput;

    // Izquierda
    PreviewPanel *m_preview;
    TimelineWidget *m_timeline;
    Waveform *m_waveform;
    QDoubleSpinBox *m_startSpin;
    QDoubleSpinBox *m_endSpin;
    QLabel *m_cutLength;
    QPushButton *m_markStart;
    QPushButton *m_markEnd;
    QPushButton *m_playCut;
    QPushButton *m_toEnd;

    // Derecha: archivo
    QLabel *m_fileName;
    QLabel *m_fileInfo;
    QPushButton *m_openButton;
    QPushButton *m_closeButton;
    // Derecha: salida
    QFormLayout *m_outputForm;
    QComboBox *m_outputMode;
    QLabel *m_outputModeHint;
    QComboBox *m_resolution;
    QSpinBox *m_customHeight;
    QLabel *m_resolutionHint;
    QComboBox *m_audioFormat;
    QComboBox *m_bitrate;
    QLabel *m_audioHint;
    QCheckBox *m_exact;
    QLabel *m_exactHint;
    QGroupBox *m_outputBox;
    // Derecha: exportar
    QPushButton *m_saveButton;
    QProgressBar *m_progress;
    QLabel *m_status;
    QPushButton *m_cancelButton;
    QPushButton *m_showButton;
};
