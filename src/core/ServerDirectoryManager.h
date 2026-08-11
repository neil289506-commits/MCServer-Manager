#pragma once
#include <QObject>
#include <QString>
#include <QVector>
#include <QSet>
#include "ServerInstance.h"

class ServerDirectoryManager : public QObject
{
    Q_OBJECT
public:
    explicit ServerDirectoryManager(const QString &installRoot, QObject *parent = nullptr);

    QString installRoot() const  { return m_installRoot; }
    QString serverRootDir() const { return m_installRoot + "/server"; }

    QString createServerDirectory(ModloaderType loader,
                                   const QString &loaderVersion,
                                   const QString &gameVersion,
                                   const QString &serverName,
                                   const QString &javaPath,
                                   int minMemoryMb,
                                   int maxMemoryMb,
                                   QString *errorOut = nullptr) const;

    QVector<ServerInstance> scanServers();
    const QVector<ServerInstance> &cachedServers() const { return m_servers; }

    // 儲存/更新伺服器中繼資料（javaPath/記憶體等改變時呼叫）
    void saveServerMeta(const QString &serverName,
                        ModloaderType loader,
                        const QString &loaderVersion,
                        const QString &gameVersion,
                        const QString &rootDir,
                        const QString &javaPath = QString(),
                        int minMemoryMb = 1024,
                        int maxMemoryMb = 4096) const;

signals:
    void scanFinished(int count);
    void scanProgress(const QString &currentPath);

private:
    bool parseInstancePathSegments(const QString &relPath,
                                    ModloaderType &loader,
                                    QString &loaderVersion,
                                    QString &gameVersion,
                                    QString &serverName) const;
    QString findServerJar(const QString &dir) const;

    QString m_installRoot;
    QVector<ServerInstance> m_servers;
};
