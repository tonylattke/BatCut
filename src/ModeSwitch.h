#pragma once

#include <QWidget>

class QToolButton;

// Interruptor segmentado de la barra superior: [ Editar | Convertir varios ]
class ModeSwitch : public QWidget
{
    Q_OBJECT
public:
    enum Mode { Edit = 0, Batch = 1 };

    explicit ModeSwitch(QWidget *parent = nullptr);
    Mode mode() const { return m_mode; }

public Q_SLOTS:
    void setMode(ModeSwitch::Mode mode);

Q_SIGNALS:
    void modeChanged(ModeSwitch::Mode mode);

private:
    QToolButton *m_edit;
    QToolButton *m_batch;
    Mode m_mode = Edit;
};
