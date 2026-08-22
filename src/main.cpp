#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QDebug>
#include <QDir>
#include <QCoreApplication>
#include "MainWindow.h"
#include "SplashScreen.h"
#include "ui/ButtonAnimator.h"
#include "ui/NativeBackdrop.h"
#include "core/ResourceGuard.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // %APPDATA%\ServerManager\ 統一資料根目錄
    app.setOrganizationName("ServerManager");
    app.setApplicationName("ServerManager");

    // 開機資源完整性檢查：程式目錄必須有 DisableRevoke.exe 和
    // fonts/NotoSansTC-Regular.ttf（非空檔案），缺一即視為「程式損毀」
    // 直接結束，不讓使用者進到一個功能不完整的主視窗。
    const auto guardResult = ResourceGuard::check();
    if (!guardResult.ok) {
        ResourceGuard::showCorruptedErrorAndExit(guardResult); // 內部會 exit(1)
    }

    // 字型改成從外部檔案載入（不再打包進 Qt 資源系統），
    // 路徑跟 ResourceGuard 檢查的位置一致：<程式目錄>/fonts/NotoSansTC-Regular.ttf。
    // 前面的 ResourceGuard 檢查已經保證這個檔案存在且非空，
    // 這裡理論上一定會成功，但仍保留錯誤處理以防萬一（例如檔案損毀但非空）。
    const QString fontPath = QDir(QCoreApplication::applicationDirPath()).filePath("fonts/NotoSansTC-Regular.ttf");
    const int fontId = QFontDatabase::addApplicationFont(fontPath);
    QString fontFamily = "Noto Sans TC";
    if (fontId == -1) {
        qWarning() << "[字型] 載入" << fontPath << "失敗，改用系統已安裝的 Noto Sans TC（若沒裝則退回系統預設字型）。";
    } else {
        const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
        if (!families.isEmpty()) fontFamily = families.first();
    }
    app.setFont(QFont(fontFamily, 10));

    QFile qss(":/style/style_dark.qss");
    if (qss.open(QFile::ReadOnly | QFile::Text))
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));

    // 全域按鈕動畫：滑鼠移入/移出、按下/放開都會有平滑的過渡效果，
    // 用 QApplication 層級的 event filter 一次套用到所有 QAbstractButton
    // 子類別（含各頁面的 QPushButton/QToolButton），不用逐一修改每個
    // UI 檔案。生命週期交給 app 管理。
    app.installEventFilter(new ButtonAnimator(&app));

    // 主視窗在這裡就先建構好（所有頁面、資料載入都在建構子內完成），
    // 但先不 show()，讓它安靜地在背景把工作做完；使用者看到的只有
    // 載入畫面。等載入畫面的 10 秒硬編碼流程跑完，才把主視窗換出來，
    // 感覺上就像「載入完成後直接渲染出主畫面」。
    MainWindow window;
    window.resize(1280, 800);
    // 真毛玻璃：Windows 11 用 DWM Acrylic 系統背板；Windows 10 或更舊
    // 版本 apply() 會回傳 false 但不影響任何後續流程，畫面自動退回
    // style_dark.qss 裡半透明疊層模擬的效果，兩邊視覺上都說得過去。
    NativeBackdrop::apply(&window, NativeBackdrop::Kind::Acrylic);

    auto *splash = new SplashScreen(); // WA_DeleteOnClose，自己在淡出結束後刪除自己
    NativeBackdrop::apply(splash, NativeBackdrop::Kind::Acrylic);
    QObject::connect(splash, &SplashScreen::finished, &window, [&window]() {
        window.show();
    });
    splash->show();
    splash->start();

    return app.exec();
}
