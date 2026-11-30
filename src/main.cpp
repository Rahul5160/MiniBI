#include "MainWindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("MiniBI");
    QApplication::setOrganizationName("MiniBI");
    QApplication::setApplicationVersion("1.0.0");
    MainWindow w;
    w.show();
    return app.exec();
}
