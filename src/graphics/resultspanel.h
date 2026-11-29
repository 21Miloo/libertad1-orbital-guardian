#ifndef RESULTSPANEL_H
#define RESULTSPANEL_H

#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>

#include <array>

#include "core/matchstats.h"

// Resumen de la partida bajo el título final. Ítems creados una vez y escondidos:
// mostrarlo son unos setText por partida, nada por frame.
class ResultsPanel {

public:
    static constexpr double HEIGHT = 177.0;   // px; quien lo ubica pone la ayuda debajo

    explicit ResultsPanel(QGraphicsScene &scene);

    // Se llena al terminar la partida y se muestra cuando el guion lo pide
    void fill(const MatchStats &stats, int score, int best, bool newRecord, const QString &difficultyName);
    void showAt(double y);
    void hide();

private:
    static constexpr int COLUMNS = 4;
    static constexpr double COLUMN_WIDTH = 170.0;

    QGraphicsRectItem *root;   // sin pintar: solo agrupa, un hide() apaga todo
    std::array<QGraphicsSimpleTextItem*, COLUMNS> values;
    QGraphicsSimpleTextItem *score;
    QGraphicsSimpleTextItem *record;

    static void centerAt(QGraphicsSimpleTextItem *item, double centerX);
};

#endif // RESULTSPANEL_H
