#include "ui/mainwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QStyleFactory>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Neutron"));
    QCoreApplication::setApplicationName(QStringLiteral("Neutron Launcher"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    MainWindow window;
    window.show();
    return app.exec();
}
