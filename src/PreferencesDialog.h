#pragma once

#include "I18n.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;

// Archivo › Preferencias: idioma y carpeta de FFmpeg.
class PreferencesDialog : public QDialog
{
    Q_OBJECT
public:
    struct Values {
        I18n::Language language = I18n::Language::English;
        QString ffmpegFolder;   // vacío = buscarlo solo (junto a BatCut o en el PATH)
        bool shellIntegration = false;   // «Editar/Convertir con BatCut» en el Explorador (Windows)
    };

    explicit PreferencesDialog(const Values &values, QWidget *parent = nullptr);
    Values values() const;

private:
    void updateDetected();

    QComboBox *m_language;
    QLineEdit *m_ffmpegFolder;
    QLabel *m_detected;
    QCheckBox *m_shellIntegration = nullptr;
};
