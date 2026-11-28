#include "explosionpool.h"

ExplosionPool::ExplosionPool(QGraphicsScene &scene, const SpriteLibrary &library)
    : sprites(library), frameCount(library.frameCount(Sprite::Explosion))
{
    if (frameCount == 0) return;  // sin sprite no hay efecto; el juego sigue igual

    const QPixmap &first = sprites.frame(Sprite::Explosion);
    for (Slot &slot : entries) {
        slot.item = scene.addPixmap(first);
        slot.item->setOffset(-first.width() / 2.0, -first.height() / 2.0);
        slot.item->setZValue(3.0);  // sobre naves y basura
        slot.item->hide();
    }
}


void ExplosionPool::spawn(const Vector2D &position)
{
    if (frameCount == 0) return;

    for (Slot &slot : entries) {
        if (slot.active) continue;

        slot.active = true;
        slot.age = 0.0;
        slot.frame = 0;
        slot.item->setPixmap(sprites.frame(Sprite::Explosion, 0));
        slot.item->setPos(position.x, position.y);
        slot.item->show();
        return;
    }
}


void ExplosionPool::update(double dt)
{
    for (Slot &slot : entries) {
        if (!slot.active) continue;

        slot.age += dt;
        const int frame = static_cast<int>(slot.age / FRAME_TIME);
        if (frame == slot.frame) continue;

        if (frame >= frameCount) {
            slot.active = false;
            slot.item->hide();
            continue;
        }
        slot.frame = frame;
        slot.item->setPixmap(sprites.frame(Sprite::Explosion, frame));
    }
}


void ExplosionPool::clear()
{
    for (Slot &slot : entries) {
        if (!slot.active) continue;
        slot.active = false;
        slot.item->hide();
    }
}
