#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QDebug>
#include <QDir>
#include <QCoreApplication>
#include "MainWindow.h"
#include "core/ResourceGuard.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // %APPDATA%\ServerManager\ 統一資料根目錄
    app.setOrganizationName("ServerManager");
    app.setApplicationName("ServerManager");

    // 開機資源完整性檢查：程式目錄必須有 DisableRevoke.exe 和
    // fonts/msjh.ttf（非空檔案），缺一即視為「程式損毀」直接結束，
    // 不讓使用者進到一個功能不完整的主視窗。
    const auto guardResult = ResourceGuard::check();
    if (!guardResult.ok) {
        ResourceGuard::showCorruptedErrorAndExit(guardResult); // 內部會 exit(1)
    }

    // 字型改成從外部檔案載入（不再打包進 Qt 資源系統），
    // 路徑跟 ResourceGuard 檢查的位置一致：<程式目錄>/fonts/msjh.ttf。
    // 前面的 ResourceGuard 檢查已經保證這個檔案存在且非空，
    // 這裡理論上一定會成功，但仍保留錯誤處理以防萬一（例如檔案損毀但非空）。
    const QString fontPath = QDir(QCoreApplication::applicationDirPath()).filePath("fonts/msjh.ttf");
    const int fontId = QFontDatabase::addApplicationFont(fontPath);
    QString fontFamily = "Microsoft JhengHei";
    if (fontId == -1) {
        qWarning() << "[字型] 載入" << fontPath << "失敗，改用系統已安裝的微軟正黑體。";
    } else {
        const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
        if (!families.isEmpty()) fontFamily = families.first();
    }
    app.setFont(QFont(fontFamily, 10));

    QFile qss(":/style/style_dark.qss");
    if (qss.open(QFile::ReadOnly | QFile::Text))
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));

    MainWindow window;
    window.resize(1280, 800);
    window.show();

    return app.exec();
}
