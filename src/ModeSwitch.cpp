#include "ModeSwitch.h"

#include "Theme.h"

#include <QButtonGroup>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QSizePolicy>
#include <QToolButton>

ModeSwitch::ModeSwitch(QWidget *parent)
    : QWidget(parent)
    , m_edit(new QToolButton(this))
    , m_batch(new QToolButton(this))
{
    const Theme::Colors &c = Theme::colors();
    m_edit->setText(tr("✂  Editar un archivo"));
    m_edit->setToolTip(tr("Cortar un video o un audio, cambiar su resolución o guardar solo el audio (Ctrl+1)"));
    m_batch->setText(tr("⇉  Convertir varios"));
    m_batch->setToolTip(tr("Convertir muchos archivos a un mismo formato de audio (Ctrl+2)"));

    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    const int barHeight = QFontMetrics(m_edit->font()).height() + 12;
    for (QToolButton *b : {m_edit, m_batch}) {
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumWidth(120);
        b->setFixedHeight(barHeight);
        b->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
        group->addButton(b);
    }
    m_edit->setChecked(true);

    // Pastilla segmentada, como la de BatCode
    const QString base = QStringLiteral(
        "QToolButton { background:%1; color:%2; border:1px solid %3; padding:2px 14px; margin:0; }"
        "QToolButton:hover { color:%4; }"
        "QToolButton:checked { background:%5; color:%6; border-color:%5; }");
    const QString style = base.arg(c.backgroundAlt.name(), c.muted.name(), c.border.name(), c.foreground.name(),
                                   c.accent.name(), c.background.name());
    m_edit->setStyleSheet(style + QStringLiteral("QToolButton { border-top-left-radius:4px; border-bottom-left-radius:4px; border-right:none; }"));
    m_batch->setStyleSheet(style
                           + QStringLiteral("QToolButton { border-top-right-radius:4px; border-bottom-right-radius:4px; "
                                            "margin-left:-1px; }"));

    connect(m_edit, &QToolButton::clicked, this, [this] { setMode(Edit); });
    connect(m_batch, &QToolButton::clicked, this, [this] { setMode(Batch); });

    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_edit, 0, Qt::AlignVCenter);
    layout->addWidget(m_batch, 0, Qt::AlignVCenter);
}

void ModeSwitch::setMode(Mode mode)
{
    m_edit->setChecked(mode == Edit);
    m_batch->setChecked(mode == Batch);
    if (mode == m_mode)
        return;
    m_mode = mode;
    Q_EMIT modeChanged(mode);
}
