#include "spritelibrary.h"

#include <QPainter>
#include <QPen>

namespace {
struct SpriteFile {
    const char *path;
    int frames;       // frames en fila horizontal
    bool hitTint;     // variante teñida: el cambio de estado es cambiar de pixmap, no filtrar por frame
};

// Mismo orden que Sprite
constexpr std::array<SpriteFile, 13> FILES = {{
    { ":/sprites/ship_sheet.png",      3, false },
    { ":/sprites/soundwave.png",       1, false },
    { ":/sprites/drone.png",           1, false },
    { ":/sprites/drone.png",           1, true  },
    { ":/sprites/satellite.png",       1, false },
    { ":/sprites/debris1.png",         1, false },
    { ":/sprites/debris2.png",         1, false },
    { ":/sprites/debris3.png",         1, false },
    { ":/sprites/explosion_sheet.png", 6, false },
    { ":/sprites/icon_blaster.png",    1, false },
    { ":/sprites/icon_shield.png",     1, false },
    { ":/sprites/icon_booster.png",    1, false },
    { ":/sprites/earth.png",           1, false },
}};

// Los PNG vienen al doble del tamaño en pantalla: margen para retocar escalas sin regenerar arte
constexpr double EXPORT_SCALE = 0.5;
}

static_assert(FILES.size() == static_cast<std::size_t>(Sprite::Count), "Un archivo por sprite");


SpriteLibrary::SpriteLibrary()
{
    for (std::size_t i = 0; i < FILES.size(); ++i) {
        const QPixmap sheet(QString::fromLatin1(FILES[i].path));
        if (sheet.isNull()) continue;

        // Recortar antes de escalar: el filtrado no mezcla bordes de frames vecinos
        const int width = sheet.width() / FILES[i].frames;
        frames[i].reserve(FILES[i].frames);

        for (int f = 0; f < FILES[i].frames; ++f) {
            QPixmap pixmap = sheet.copy(f * width, 0, width, sheet.height())
                                 .scaled(qRound(width * EXPORT_SCALE), qRound(sheet.height() * EXPORT_SCALE),
                                         Qt::KeepAspectRatio, Qt::SmoothTransformation);
            if (FILES[i].hitTint) {
                QPainter painter(&pixmap);
                painter.setCompositionMode(QPainter::CompositionMode_SourceAtop);  // solo donde hay sprite
                painter.fillRect(pixmap.rect(), QColor(255, 70, 90, 140));
            }
            frames[i].push_back(pixmap);
        }
    }
}


QGraphicsPixmapItem *SpriteLibrary::attach(QAbstractGraphicsShapeItem *parent, Sprite id) const
{
    if (!has(id)) return nullptr;

    const QPixmap &pixmap = frame(id);
    QGraphicsPixmapItem *sprite = new QGraphicsPixmapItem(pixmap, parent);  // Qt libera al hijo con el padre
    sprite->setOffset(-pixmap.width() / 2.0, -pixmap.height() / 2.0);
    sprite->setTransformationMode(Qt::SmoothTransformation);

    parent->setBrush(Qt::NoBrush);
    parent->setPen(Qt::NoPen);
    return sprite;
}
