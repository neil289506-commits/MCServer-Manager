#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include "MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // %APPDATA%\ServerManager\ 統一資料根目錄
    app.setOrganizationName("ServerManager");
    app.setApplicationName("ServerManager");

    QFontDatabase::addApplicationFont(":/fonts/msjh.ttf");
    app.setFont(QFont("Microsoft JhengHei", 10));

    QFile qss(":/style/style_dark.qss");
    if (qss.open(QFile::ReadOnly | QFile::Text))
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));

    MainWindow window;
    window.resize(1280, 800);
    window.show();

    return app.exec();
}
