#include "SpigotBuildToolsRunner.h"
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

SpigotBuildToolsRunner::SpigotBuildToolsRunner(QObject *parent)
    : QObject(parent), m_nam(new QNetworkAccessManager(this))
{
}

QString SpigotBuildToolsRunner::buildToolsWorkDir() const
{
    // 獨立於任何一個伺服器資料夾之外，放在程式的資料目錄底下，
    // 這樣 BuildTools 產生的原始碼快取、Maven 依賴、.git 歷史
    // 可以在「編譯不同伺服器但相同 MC 版本」時重複利用，不用每次
    // 建立新伺服器都重新下載一次動輒數百 MB 的東西。
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(base).filePath("BuildTools");
}

void SpigotBuildToolsRunner::hideProcessWindow(QProcess *p)
{
#ifdef Q_OS_WIN
    p->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args) {
        args->flags |= CREATE_NO_WINDOW;
    });
#else
    Q_UNUSED(p);
#endif
}

void SpigotBuildToolsRunner::build(ModloaderType loader, const QString &mcVersion,
                                     const QString &destDir, const QString &javaPath)
{
    if (loader != ModloaderType::Spigot && loader != ModloaderType::Bukkit) {
        emit buildFinished(false, {}, "SpigotBuildToolsRunner 只支援 Spigot/Bukkit");
        return;
    }
    if (mcVersion.trimmed().isEmpty()) {
        emit buildFinished(false, {}, "請先填入要編譯的 Minecraft 版本號");
        return;
    }

    m_loader    = loader;
    m_mcVersion = mcVersion.trimmed();
    m_destDir   = destDir;
    m_javaPath  = javaPath;

    QDir().mkpath(buildToolsWorkDir());
    QDir().mkpath(destDir);

    emit progressMessage(QStringLiteral(
        "準備編譯 %1 %2 —— BuildTools 需要系統已安裝 git，"
        "且 JDK 版本需與此 Minecraft 版本相容（1.17+ 需要 JDK17+，"
        "1.8~1.16 用 JDK8）。整個過程視版本與網路可能需要 3~15 分鐘，請耐心等候。"
    ).arg(modloaderName(loader), m_mcVersion));

    downloadBuildToolsJar();
}

void SpigotBuildToolsRunner::downloadBuildToolsJar()
{
    emit progressMessage("正在下載最新版 BuildTools.jar...");
    emit progressPercent(-1);

    const QUrl url("https://hub.spigotmc.org/jenkins/job/BuildTools/lastSuccessfulBuild/artifact/target/BuildTools.jar");
    auto *reply = m_nam->get(QNetworkRequest(url));

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const QString jarPath = QDir(buildToolsWorkDir()).filePath("BuildTools.jar");

        if (reply->error() != QNetworkReply::NoError) {
            // 下載失敗（例如暫時斷網）不直接放棄——如果上次已經下載過、
            // 本地已經有一份 BuildTools.jar，就沿用舊版繼續編譯，總比
            // 完全無法動工好；只有真的一份都沒有時才回報錯誤中止。
            if (QFileInfo::exists(jarPath)) {
                emit progressMessage(QStringLiteral(
                    "下載最新 BuildTools.jar 失敗（%1），改用本機已快取的舊版繼續。")
                    .arg(reply->errorString()));
                onBuildToolsJarReady(true, {});
            } else {
                onBuildToolsJarReady(false, QStringLiteral(
                    "下載 BuildTools.jar 失敗：%1").arg(reply->errorString()));
            }
            return;
        }

        QFile f(jarPath);
        if (!f.open(QIODevice::WriteOnly)) {
            onBuildToolsJarReady(false, QStringLiteral("無法寫入 %1").arg(jarPath));
            return;
        }
        f.write(reply->readAll());
        f.close();
        onBuildToolsJarReady(true, {});
    });
}

void SpigotBuildToolsRunner::onBuildToolsJarReady(bool ok, const QString &errorMessage)
{
    if (!ok) {
        emit buildFinished(false, {}, errorMessage);
        return;
    }
    startBuildToolsProcess();
}

void SpigotBuildToolsRunner::startBuildToolsProcess()
{
    const QString java = m_javaPath.isEmpty() ? "java" : m_javaPath;
    const QString jarPath = QDir(buildToolsWorkDir()).filePath("BuildTools.jar");

    // --compile 只影響「最後編出哪些產物」，Spigot 一定會連 CraftBukkit
    // 一起編（Spigot 是疊在 CraftBukkit 上面的分支），所以選 Spigot 時
    // 兩個 jar 都會出現在工作目錄，我們只挑需要的那個搬走；選 Bukkit
    // 則只編 CraftBukkit，省下編 Spigot 那一段時間。
    const QString compileTarget = (m_loader == ModloaderType::Bukkit) ? "CRAFTBUKKIT" : "SPIGOT";

    QStringList args;
    args << "-Xmx2G" << "-jar" << jarPath
         << "--rev" << m_mcVersion
         << "--compile" << compileTarget;

    emit progressMessage("Running: " + java + " " + args.join(' '));
    emit progressPercent(-1);

    m_process = new QProcess(this);
    m_process->setWorkingDirectory(buildToolsWorkDir());
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    hideProcessWindow(m_process);

    connect(m_process, &QProcess::readyReadStandardOutput,
            this, &SpigotBuildToolsRunner::onProcessOutput);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &SpigotBuildToolsRunner::onProcessFinished);

    m_process->start(java, args);
}

void SpigotBuildToolsRunner::onProcessOutput()
{
    const QString out = QString::fromUtf8(m_process->readAllStandardOutput()).trimmed();
    if (!out.isEmpty()) emit progressMessage(out);
}

void SpigotBuildToolsRunner::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    m_process->deleteLater();
    m_process = nullptr;

    if (exitCode != 0 || status != QProcess::NormalExit) {
        emit buildFinished(false, {}, QStringLiteral(
            "BuildTools 編譯失敗（結束碼 %1），請往上檢查紀錄——"
            "常見原因是 JDK 版本跟這個 Minecraft 版本不相容，或是網路連線中斷。")
            .arg(exitCode));
        return;
    }

    // BuildTools 編譯完成後的產物固定放在工作目錄根層，命名規則是
    // spigot-<版本>.jar / craftbukkit-<版本>.jar，但版本字串在少數
    // 情況下跟 --rev 傳入的不完全一樣（例如 BuildTools 內部會把某些
    // 快照版本號正規化），所以先找精準檔名，找不到再退而求其次抓
    // 工作目錄裡最新修改的同前綴 jar。
    const QDir workDir(buildToolsWorkDir());
    const QString prefix = (m_loader == ModloaderType::Bukkit) ? "craftbukkit-" : "spigot-";
    const QString exactName = prefix + m_mcVersion + ".jar";

    QString sourceJar = workDir.filePath(exactName);
    if (!QFileInfo::exists(sourceJar)) {
        QFileInfoList candidates = workDir.entryInfoList({prefix + "*.jar"}, QDir::Files, QDir::Time);
        if (!candidates.isEmpty())
            sourceJar = candidates.first().absoluteFilePath(); // QDir::Time 預設由新到舊排序
        else
            sourceJar.clear();
    }

    if (sourceJar.isEmpty()) {
        emit buildFinished(false, {}, QStringLiteral(
            "BuildTools 執行完成，但找不到編譯出來的 %1*.jar，"
            "請往上檢查完整紀錄確認是否有隱藏的錯誤。").arg(prefix));
        return;
    }

    const QString destJar = QDir(m_destDir).filePath(prefix + m_mcVersion + ".jar");
    QFile::remove(destJar); // QFile::copy 若目的檔已存在會直接失敗，先清掉舊檔
    if (!QFile::copy(sourceJar, destJar)) {
        emit buildFinished(false, {}, QStringLiteral("編譯成功，但複製到伺服器資料夾失敗：%1").arg(destJar));
        return;
    }

    emit progressPercent(100);
    emit buildFinished(true, QFileInfo(destJar).fileName(), {});
}

void SpigotBuildToolsRunner::cancel()
{
    if (m_process) {
        m_process->kill();
    }
}
