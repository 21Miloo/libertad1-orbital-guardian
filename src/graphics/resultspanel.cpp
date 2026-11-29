#include "resultspanel.h"

#include <QFont>
#include <QLocale>

#include "core/constants.h"

namespace {
const QColor CAPTION_COLOR(120, 200, 255);
const QColor VALUE_COLOR(235, 235, 242);
const QColor MUTED_COLOR(140, 145, 160);
const QColor RECORD_COLOR(250, 200, 40);

constexpr double VALUE_Y = 20.0;
constexpr double SCORE_CAPTION_Y = 82.0;
constexpr double SCORE_Y = 100.0;
constexpr double RECORD_Y = 152.0;

QFont makeFont(int size, bool bold, double spacing = 0.0)
{
    QFont font;
    font.setPointSize(size);
    font.setBold(bold);
    if (spacing > 0.0) font.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
    return font;
}
}


ResultsPanel::ResultsPanel(QGraphicsScene &scene)
{
    root = scene.addRect(0, 0, 0, 0, Qt::NoPen, Qt::NoBrush);
    root->setZValue(10.0);   // sobre el velo, con los textos finales
    root->hide();

    auto addText = [this](const QString &text, const QFont &font, const QColor &color, double y) {
        QGraphicsSimpleTextItem *item = new QGraphicsSimpleTextItem(text, root);
        item->setFont(font);
        item->setBrush(color);
        item->setY(y);
        return item;
    };

    const double left = (config::WINDOW_WIDTH - COLUMNS * COLUMN_WIDTH) / 2.0;
    const std::array<QString, COLUMNS> captions = {
        QStringLiteral("TRANSMISIÓN"), QStringLiteral("DRONES"),
        QStringLiteral("ROCAS"), QStringLiteral("PRECISIÓN"),
    };
    for (int i = 0; i < COLUMNS; ++i) {
        const double center = left + (i + 0.5) * COLUMN_WIDTH;
        centerAt(addText(captions[i], makeFont(9, true, 3.0), CAPTION_COLOR, 0.0), center);
        values[i] = addText(QString(), makeFont(22, true), VALUE_COLOR, VALUE_Y);
    }

    centerAt(addText(QStringLiteral("PUNTAJE"), makeFont(9, true, 3.0), CAPTION_COLOR, SCORE_CAPTION_Y),
             config::WINDOW_WIDTH / 2.0);
    score = addText(QString(), makeFont(28, true), VALUE_COLOR, SCORE_Y);
    record = addText(QString(), makeFont(11, true), MUTED_COLOR, RECORD_Y);
}


void ResultsPanel::fill(const MatchStats &stats, int scoreValue, int best, bool newRecord,
                        const QString &difficultyName)
{
    const QLocale spanish(QLocale::Spanish);
    const std::array<QString, COLUMNS> texts = {
        QStringLiteral("%1 %").arg(stats.transmissionPercent),
        QString::number(stats.dronesDestroyed),
        QString::number(stats.debrisDestroyed),
        QStringLiteral("%1 %").arg(stats.accuracyPercent()),
    };

    const double left = (config::WINDOW_WIDTH - COLUMNS * COLUMN_WIDTH) / 2.0;
    for (int i = 0; i < COLUMNS; ++i) {
        values[i]->setText(texts[i]);
        centerAt(values[i], left + (i + 0.5) * COLUMN_WIDTH);
    }

    score->setText(spanish.toString(scoreValue));
    centerAt(score, config::WINDOW_WIDTH / 2.0);

    record->setText(newRecord
        ? QStringLiteral("¡NUEVO RÉCORD EN %1!").arg(difficultyName)
        : QStringLiteral("Récord en %1: %2").arg(difficultyName, spanish.toString(best)));
    record->setBrush(newRecord ? RECORD_COLOR : MUTED_COLOR);
    centerAt(record, config::WINDOW_WIDTH / 2.0);
}


void ResultsPanel::showAt(double y)
{
    root->setY(y);
    root->show();
}


void ResultsPanel::hide()
{
    root->hide();
}


void ResultsPanel::centerAt(QGraphicsSimpleTextItem *item, double centerX)
{
    item->setX(centerX - item->boundingRect().width() / 2.0);
}
