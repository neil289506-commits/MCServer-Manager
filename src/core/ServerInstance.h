#pragma once
#include <QString>
#include <QDateTime>
#include "../ModloaderInfo.h"

// 目錄規範：%APPDATA%/ServerManager/server/<loader>/<loaderVer>/<mcVer>/<name>/
struct ServerInstance {
    QString name;
    ModloaderType loaderType = ModloaderType::Unknown;
    QString loaderVersion;
    QString gameVersion;
    QString rootDir;
    QString jarFileName;
    QString javaPath;       // 使用者選擇的 java.exe 路徑（空=系統PATH）
    int minMemoryMb = 1024;
    int maxMemoryMb = 4096;
    int port = 25565;
    bool isRunning = false;
    QDateTime lastLaunched;

    static QString buildPath(const QString &installRoot,
                              ModloaderType loader,
                              const QString &loaderVersion,
                              const QString &gameVersion,
                              const QString &serverName)
    {
        const QString seg = loaderVersion.isEmpty() ? "N-A" : loaderVersion;
        return QString("%1/server/%2/%3/%4/%5")
            .arg(installRoot, modloaderName(loader), seg, gameVersion, serverName);
    }

    QString serverJarPath() const {
        return rootDir + "/" + jarFileName;
    }

    QString propertiesPath() const {
        return rootDir + "/server.properties";
    }

    QString eulaPath() const {
        return rootDir + "/eula.txt";
    }

    QString modsDir() const {
        return rootDir + "/mods";
    }
};
