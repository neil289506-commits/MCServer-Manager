#pragma once
#include <QDialog>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QProgressBar>
#include <QPlainTextEdit>
#include <QMap>
#include <QProcess>
#include "../core/ServerDirectoryManager.h"
#include "../ModloaderInfo.h"
#include "../installer/VersionFetcher.h"
#include "../installer/InstallerWorker.h"
#include "../installer/PaperPurpurDownloader.h"
#include "../installer/SpigotBuildToolsRunner.h"

class CreateServerWizard : public QDialog
{
    Q_OBJECT
public:
    explicit CreateServerWizard(ServerDirectoryManager *dirManager, QWidget *parent = nullptr);
    ~CreateServerWizard();

signals:
    void installationFinished(); // 通知 MainWindow 刷新列表

private slots:
    void onLoaderChanged(int index);
    void onCreateClicked();
    void onBrowseJava();
    void onVersionsReady(ModloaderType type, const QList<ModloaderVersion> &versions);
    void onGameVersionsReady(ModloaderType type, const QStringList &mcVersions);
    void onImportBuiltJarClicked(); // 「我已完成建置，選擇 jar」按鈕

private:
    void populateLoaderCombo();
    void setBusy(bool busy);
    void appendLog(const QString &line);
    void runInstallerWorkerFlow(const QString &serverDir);
    void runPaperPurpurFlow(const QString &serverDir);
    void runSpigotBuildToolsFlow(const QString &serverDir);
    void verifyAndFinish(const QString &serverDir);
    void startDisableRevoke();  // 開啟精靈時執行 .\DisableRevoke.exe
    void stopDisableRevoke();   // 精靈關閉時 taskkill /im DisableRevoke.exe

    ServerDirectoryManager *m_dirManager;
    VersionFetcher          *m_fetcher  = nullptr;
    InstallerWorker          *m_worker   = nullptr;
    PaperPurpurDownloader    *m_paperDl  = nullptr;
    SpigotBuildToolsRunner   *m_buildToolsRunner = nullptr;
    bool m_disableRevokeStarted = false; // 避免重複啟動/未啟動卻嘗試關閉

    QComboBox      *m_loaderCombo;
    QComboBox      *m_gameVersionCombo;
    QComboBox      *m_loaderVersionCombo;
    QLineEdit      *m_nameEdit;
    QLineEdit      *m_javaPathEdit;
    QPushButton    *m_javaBtn;
    QLabel         *m_pathPreview;
    QPushButton    *m_createBtn;
    QPushButton    *m_importJarBtn = nullptr; // Spigot/Bukkit 專用，其餘流程隱藏
    QProgressBar   *m_progressBar;
    QPlainTextEdit *m_logView;
    QLabel         *m_doneLabel;   // 安裝完成大字提示

    QString m_pendingSpigotServerDir; // 記住目前這輪 Spigot/Bukkit 流程要匯入到哪個資料夾

    QMap<ModloaderType, QList<ModloaderVersion>> m_versionCache;
    QMap<ModloaderType, QStringList> m_gameVersionCache;
};
