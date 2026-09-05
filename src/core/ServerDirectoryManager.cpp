#include "ServerDirectoryManager.h"
#include "JarDetector.h"
#include <QDir>
#include <QFileInfo>
#include <QDirIterator>
#include <QRegularExpression>
#include <QSettings>
#include <QFile>

ServerDirectoryManager::ServerDirectoryManager(const QString &installRoot, QObject *parent)
    : QObject(parent), m_installRoot(installRoot)
{
    QDir().mkpath(serverRootDir());
}

QString ServerDirectoryManager::createServerDirectory(ModloaderType loader,
                                                        const QString &loaderVersion,
                                                        const QString &gameVersion,
                                                        const QString &serverName,
                                                        const QString &javaPath,
                                                        int minMemoryMb,
                                                        int maxMemoryMb,
                                                        QString *errorOut) const
{
    if (serverName.trimmed().isEmpty()) {
        if (errorOut) *errorOut = "伺服器名稱不可為空";
        return {};
    }
    static const QRegularExpression illegal(R"([<>:"/\\|?*])");
    if (serverName.contains(illegal)) {
        if (errorOut) *errorOut = "伺服器名稱包含不允許的字元";
        return {};
    }

    const QString path = ServerInstance::buildPath(m_installRoot, loader, loaderVersion,
                                                     gameVersion, serverName);
    if (QDir(path).exists()) {
        if (errorOut) *errorOut = "該路徑已存在同名伺服器：" + path;
        return {};
    }
    if (!QDir().mkpath(path)) {
        if (errorOut) *errorOut = "無法建立資料夾：" + path;
        return {};
    }

    // 建立 mods 資料夾（Fabric/Quilt/Forge/NeoForge 用）
    QDir().mkpath(path + "/mods");

    // 儲存伺服器基本設定到 %APPDATA%\ServerManager\servers\<name>.ini
    // 這裡把使用者在建立精靈選的 Java 路徑和記憶體設定一併寫入，
    // 之前這裡沒傳，saveServerMeta 內部寫死空字串，導致 .ini 裡
    // javaPath 永遠是空的 —— 這正是你選的 java.exe 沒被記住的原因。
    saveServerMeta(serverName, loader, loaderVersion, gameVersion, path,
                   javaPath, minMemoryMb, maxMemoryMb);

    return path;
}

void ServerDirectoryManager::saveServerMeta(const QString &serverName,
                                              ModloaderType loader,
                                              const QString &loaderVersion,
                                              const QString &gameVersion,
                                              const QString &rootDir,
                                              const QString &javaPath,
                                              int minMemoryMb,
                                              int maxMemoryMb) const
{
    // 伺服器中繼資料存在 %APPDATA%\ServerManager\servers\ 下
    const QString metaDir = m_installRoot + "/servers";
    QDir().mkpath(metaDir);

    QSettings meta(metaDir + "/" + serverName + ".ini", QSettings::IniFormat);
    meta.setValue("name",          serverName);
    meta.setValue("loaderType",    modloaderName(loader));
    meta.setValue("loaderVersion", loaderVersion);
    meta.setValue("gameVersion",   gameVersion);
    meta.setValue("rootDir",       rootDir);
    meta.setValue("javaPath",      javaPath);
    meta.setValue("minMemoryMb",   minMemoryMb);
    meta.setValue("maxMemoryMb",   maxMemoryMb);
    meta.sync();
}

QString ServerDirectoryManager::findServerJar(const QString &dir) const
{
    QDir d(dir);
    const auto jars = d.entryList({"*.jar"}, QDir::Files, QDir::Size | QDir::Reversed);
    for (const QString &jar : jars) {
        if (jar.toLower().contains("installer")) continue;
        return jar;
    }
    return jars.isEmpty() ? QString() : jars.first();
}

bool ServerDirectoryManager::parseInstancePathSegments(const QString &relPath,
                                                         ModloaderType &loader,
                                                         QString &loaderVersion,
                                                         QString &gameVersion,
                                                         QString &serverName) const
{
    const QStringList parts = relPath.split('/', Qt::SkipEmptyParts);
    if (parts.size() != 4) return false;
    loader = modloaderFromName(parts[0]);
    if (loader == ModloaderType::Unknown) return false;
    loaderVersion = (parts[1] == "N-A") ? QString() : parts[1];
    gameVersion   = parts[2];
    serverName    = parts[3];
    return true;
}

QVector<ServerInstance> ServerDirectoryManager::scanServers()
{
    m_servers.clear();
    QDir root(serverRootDir());
    if (!root.exists()) { emit scanFinished(0); return m_servers; }

    // 從 %APPDATA%\ServerManager\servers\*.ini 讀取各伺服器的完整設定
    const QString metaDir = m_installRoot + "/servers";
    QDir metaDirObj(metaDir);
    const auto iniFiles = metaDirObj.entryList({"*.ini"}, QDir::Files);

    // 先嘗試從 .ini 中繼資料重建（有額外設定如 javaPath/記憶體）
    QSet<QString> loadedFromMeta;
    for (const QString &ini : iniFiles) {
        QSettings meta(metaDir + "/" + ini, QSettings::IniFormat);
        const QString rootDir = meta.value("rootDir").toString();
        if (rootDir.isEmpty() || !QDir(rootDir).exists()) continue;

        ServerInstance inst;
        inst.name          = meta.value("name").toString();
        inst.loaderType    = modloaderFromName(meta.value("loaderType").toString());
        inst.loaderVersion = meta.value("loaderVersion").toString();
        inst.gameVersion   = meta.value("gameVersion").toString();
        inst.rootDir       = rootDir;
        inst.javaPath      = meta.value("javaPath").toString();
        inst.minMemoryMb   = meta.value("minMemoryMb", 1024).toInt();
        inst.maxMemoryMb   = meta.value("maxMemoryMb", 4096).toInt();
        inst.jarFileName   = findServerJar(rootDir);
        inst.isRunning     = QFile::exists(rootDir + "/.server.lock");

        m_servers.push_back(inst);
        loadedFromMeta.insert(rootDir);
    }

    // 掃描資料夾結構補上沒有 .ini 的舊伺服器（相容性）
    QDirIterator loaderIt(root.absolutePath(), QDir::Dirs | QDir::NoDotAndDotDot);
    while (loaderIt.hasNext()) {
        const QString loaderDir = loaderIt.next();
        QDirIterator lverIt(loaderDir, QDir::Dirs | QDir::NoDotAndDotDot);
        while (lverIt.hasNext()) {
            const QString lverDir = lverIt.next();
            QDirIterator mcIt(lverDir, QDir::Dirs | QDir::NoDotAndDotDot);
            while (mcIt.hasNext()) {
                const QString mcDir = mcIt.next();
                QDirIterator nameIt(mcDir, QDir::Dirs | QDir::NoDotAndDotDot);
                while (nameIt.hasNext()) {
                    const QString instanceDir = nameIt.next();
                    if (loadedFromMeta.contains(instanceDir)) continue;
                    emit scanProgress(instanceDir);

                    const QString relPath = root.relativeFilePath(instanceDir);
                    ServerInstance inst;
                    ModloaderType loader;
                    QString lv, mcv, name;
                    if (!parseInstancePathSegments(relPath, loader, lv, mcv, name)) continue;

                    inst.loaderType    = loader;
                    inst.loaderVersion = lv;
                    inst.gameVersion   = mcv;
                    inst.name          = name;
                    inst.rootDir       = instanceDir;
                    inst.jarFileName   = findServerJar(instanceDir);
                    inst.isRunning     = QFile::exists(instanceDir + "/.server.lock");

                    // 補寫 .ini
                    saveServerMeta(name, loader, lv, mcv, instanceDir);
                    m_servers.push_back(inst);
                }
            }
        }
    }

    emit scanFinished(m_servers.size());
    return m_servers;
}
