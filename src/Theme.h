#pragma once

#include <QColor>
#include <QFont>

class QApplication;
class QLabel;

// Paleta oscura "Noche", la misma de BatCode.
namespace Theme {

struct Colors {
    QColor background      {0x1a, 0x1c, 0x22};
    QColor backgroundAlt   {0x14, 0x16, 0x1b};
    QColor panel           {0x22, 0x25, 0x2d};
    QColor border          {0x2e, 0x32, 0x3c};
    QColor foreground      {0xd6, 0xd9, 0xe0};
    QColor muted           {0x6c, 0x73, 0x82};
    QColor selection       {0x34, 0x4a, 0x6e};
    QColor accent          {0xf5, 0xc5, 0x42};
    QColor link            {0x7a, 0xa8, 0xf0};
    QColor ok              {0x7e, 0xc6, 0x7a};
    QColor error           {0xe8, 0x6f, 0x6f};
    QColor warning         {0xe5, 0xb5, 0x5c};
};

const Colors &colors();
QFont uiFont();
// Fuente de ancho fijo para tiempos y cifras que cambian (no bailan al actualizarse)
QFont monoFont(int pointSize = 10);
void apply(QApplication &app);

// Texto secundario (gris) para pistas bajo los controles
void makeHint(QLabel *label);

} // namespace Theme
