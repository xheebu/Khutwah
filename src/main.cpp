#include "authwindow.h"
#include "database.h"

#include <QApplication>
#include <QMessageBox>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Khutwah"));
    QCoreApplication::setApplicationName(QStringLiteral("Khutwah"));

    Database database;
    QString databaseError;
    if (!database.initialize(&databaseError)) {
        QMessageBox::critical(nullptr, QStringLiteral("Khutwah startup error"), databaseError);
        return 1;
    }

    AuthWindow window(&database);
    window.show();

    return app.exec();
}
