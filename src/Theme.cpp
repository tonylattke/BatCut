#include "Theme.h"

#include <QAbstractButton>
#include <QApplication>
#include <QFontDatabase>
#include <QLabel>
#include <QMessageBox>
#include <QPalette>
#include <QPushButton>
#include <QStyleFactory>
#include <QTimer>

namespace Theme {

namespace {

// Ajusta cada QMessageBox justo antes de mostrarse: el botón de confirmar queda por
// defecto y con el foco, para aceptar con Enter (como en BatCode).
class MessageBoxPolisher : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() != QEvent::Show)
            return false;
        auto *box = qobject_cast<QMessageBox *>(watched);
        if (!box || box->property("batcutPolished").toBool())
            return false;
        box->setProperty("batcutPolished", true);
        QPushButton *button = box->defaultButton();
        const auto confirm = [box](QAbstractButton *b) {
            const QMessageBox::ButtonRole role = box->buttonRole(b);
            return role == QMessageBox::AcceptRole || role == QMessageBox::YesRole || role == QMessageBox::DestructiveRole;
        };
        if (!button || !confirm(button)) {
            button = nullptr;
            for (QAbstractButton *b : box->buttons())
                if (!button && confirm(b))
                    button = qobject_cast<QPushButton *>(b);
        }
        if (button) {
            box->setDefaultButton(button);
            QTimer::singleShot(0, button, [button] { button->setFocus(Qt::OtherFocusReason); });
        }
        return false;
    }
};

} // namespace

const Colors &colors()
{
    static const Colors c;
    return c;
}

QFont uiFont()
{
#if defined(Q_OS_WIN)
    return QFont(QStringLiteral("Segoe UI"), 9);
#else
    return QApplication::font();
#endif
}

QFont monoFont(int pointSize)
{
    static const QString family = [] {
#if defined(Q_OS_WIN)
        const QStringList preferred = {QStringLiteral("Consolas"), QStringLiteral("Cascadia Mono")};
#elif defined(Q_OS_MACOS)
        const QStringList preferred = {QStringLiteral("Menlo"), QStringLiteral("Monaco")};
#else
        const QStringList preferred = {QStringLiteral("DejaVu Sans Mono"), QStringLiteral("Liberation Mono")};
#endif
        const QStringList families = QFontDatabase::families();
        for (const QString &name : preferred)
            if (families.contains(name))
                return name;
        return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
    }();
    QFont f(family, pointSize);
    f.setStyleHint(QFont::Monospace);
    return f;
}

void makeHint(QLabel *label)
{
    label->setWordWrap(true);
    QPalette p = label->palette();
    p.setColor(QPalette::WindowText, colors().muted);
    label->setPalette(p);
}

void apply(QApplication &app)
{
    const Colors &c = colors();
    app.installEventFilter(new MessageBoxPolisher(&app));
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    app.setFont(uiFont());

    QPalette p;
    p.setColor(QPalette::Window, c.panel);
    p.setColor(QPalette::WindowText, c.foreground);
    p.setColor(QPalette::Base, c.background);
    p.setColor(QPalette::AlternateBase, c.backgroundAlt);
    p.setColor(QPalette::Text, c.foreground);
    p.setColor(QPalette::Button, c.panel);
    p.setColor(QPalette::ButtonText, c.foreground);
    p.setColor(QPalette::Highlight, c.selection);
    p.setColor(QPalette::HighlightedText, c.foreground);
    p.setColor(QPalette::ToolTipBase, c.backgroundAlt);
    p.setColor(QPalette::ToolTipText, c.foreground);
    p.setColor(QPalette::PlaceholderText, c.muted);
    p.setColor(QPalette::Link, c.link);
    p.setColor(QPalette::Disabled, QPalette::Text, c.muted);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, c.muted);
    p.setColor(QPalette::Disabled, QPalette::WindowText, c.muted);
    app.setPalette(p);

    app.setStyleSheet(QStringLiteral(R"(
        QLineEdit, QSpinBox, QDoubleSpinBox { background: %4; border: 1px solid %1; border-radius: 3px;
            padding: 4px; color: %5; selection-background-color: %7; }
        QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus { border: 1px solid %6; }
        QPushButton, QToolButton { background: %8; border: 1px solid %1; border-radius: 3px;
            padding: 4px 10px; color: %5; }
        QPushButton:hover, QToolButton:hover, QPushButton:focus { border-color: %6; }
        QPushButton:pressed, QToolButton:checked { background: %7; }
        QPushButton#primary { background: %6; color: #1a1c22; font-weight: bold; border: none; padding: 6px 16px; }
        QPushButton#primary:disabled { background: %1; color: %3; }
        QStatusBar { background: %2; color: %3; }
        QStatusBar QLabel { color: %3; padding: 0px 6px; }
        QStatusBar QToolButton#languageButton { background: transparent; border: none; color: %3; padding: 0px 6px; }
        QStatusBar QToolButton#languageButton:hover { color: %5; }
        QMenuBar { background: %2; color: %5; }
        QMenuBar::item:selected { background: %7; }
        QMenu { background: %8; color: %5; border: 1px solid %1; }
        QMenu::item:selected { background: %7; }
        QScrollBar:vertical { background: transparent; width: 12px; }
        QScrollBar:horizontal { background: transparent; height: 12px; }
        QScrollBar::handle { background: #3a3f4b; border-radius: 4px; min-height: 24px; min-width: 24px; margin: 2px; }
        QScrollBar::handle:hover { background: #4a505e; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: none; }
        QGroupBox { border: 1px solid %1; border-radius: 4px; margin-top: 14px; padding: 12px 10px 8px 10px; }
        QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0px 4px; color: %3; font-weight: bold; }
        QComboBox { background: %4; border: 1px solid %1; border-radius: 3px; padding: 3px 6px; color: %5; }
        QComboBox:focus { border-color: %6; }
        QComboBox QAbstractItemView { background: %8; color: %5; selection-background-color: %7; }
        QWidget#topBar { background: %2; border-bottom: 1px solid %1; }
        QLabel#appTitle { color: %5; font-weight: bold; padding: 0px 4px; }
        QFrame#banner { background: rgba(229, 181, 92, 0.12); border: 1px solid %9; border-radius: 4px; }
        QFrame#banner QLabel { color: %9; }
        QLabel#pageTitle { color: %5; font-size: 16pt; font-weight: bold; }
        QProgressBar { background: %4; border: 1px solid %1; border-radius: 4px; }
        QProgressBar::chunk { background: %6; border-radius: 3px; }
    )")
                          .arg(c.border.name(), c.backgroundAlt.name(), c.muted.name(), c.background.name(),
                               c.foreground.name(), c.accent.name(), c.selection.name(), c.panel.name(),
                               c.warning.name()));
}

} // namespace Theme
