#include <QApplication>
#include <QMessageBox>
#include <exception>

#include "core/inventory.h"
#include "orbitwindow.h"
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Red de seguridad: un invariante roto al construir el juego (invalid_argument,
    // out_of_range) se reporta en vez de cerrar sin explicación.
    // Ojo: Qt no garantiza propagar excepciones a través del event loop;
    // dentro de los slots los datos ya vienen validados (tabla constexpr).
    try {
        // el nivel 1 llena el inventario y el nivel 2 lo usa
        Inventory inventory;
        MainWindow level1(inventory);

        // when the lab is done, open level 2 with what you collected
        QObject::connect(&level1, &MainWindow::levelCompleted, [&]() {
            level1.hide();
            OrbitWindow *level2 = new OrbitWindow(inventory);
            level2->move(level1.pos());   // same place as level 1
            level2->setAttribute(Qt::WA_DeleteOnClose);
            level2->show();
        });

        level1.show();
        return app.exec();
    } catch (const std::exception &error) {
        QMessageBox::critical(nullptr, QStringLiteral("Libertad-1"),
                              QStringLiteral("Error inesperado:\n") + QString::fromUtf8(error.what()));
        return 1;
    }
}
