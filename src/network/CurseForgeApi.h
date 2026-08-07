#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QString>
#include <QVector>

struct CurseForgeModSummary {
    qint64  modId = 0;
    QString slug;
    QString name;
    QString summary;
    QString iconUrl;
    int     downloadCount = 0;
};

class CurseForgeApi : public QObject
{
    Q_OBJECT
public:
    explicit CurseForgeApi(QObject *parent = nullptr);

    void setApiKey(const QString &apiKey) { m_apiKey = apiKey; }
    bool hasApiKey() const { return !m_apiKey.isEmpty(); }

    // classId: 6=Mod, 12=ResourcePack, 6945=DataPack
    void searchMods(const QString &query,
                    const QString &gameVersion,
                    int modLoaderType,
                    int classId = 6);

    void fetchDownloadUrl(qint64 modId, qint64 fileId);

signals:
    void searchFinished(const QVector<CurseForgeModSummary> &results);
    void downloadUrlFinished(const QString &url);
    void errorOccurred(const QString &message);

private:
    QNetworkAccessManager *m_nam;
    QString m_apiKey;
    static constexpr const char *kBaseUrl = "https://api.curseforge.com/v1";
};
