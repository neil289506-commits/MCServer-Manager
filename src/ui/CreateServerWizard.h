#pragma once
#include <QDialog>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QProgressBar>
#include <QPlainTextEdit>
#include <QMap>
#include "../core/ServerDirectoryManager.h"
#include "../ModloaderInfo.h"
#include "../installer/VersionFetcher.h"
#include "../installer/InstallerWorker.h"
#include "../installer/PaperPurpurDownloader.h"

class CreateServerWizard : public QDialog
{
    Q_OBJECT
public:
    explicit CreateServerWizard(ServerDirectoryManager *dirManager, QWidget *parent = nullptr);

signals:
    void installationFinished(); // 通知 MainWindow 刷新列表

private slots:
    void onLoaderChanged(int index);
    void onCreateClicked();
    void onBrowseJava();
    void onVersionsReady(ModloaderType type, const QList<ModloaderVersion> &versions);
    void onGameVersionsReady(ModloaderType type, const QStringList &mcVersions);

private:
    void populateLoaderCombo();
    void setBusy(bool busy);
    void appendLog(const QString &line);
    void runInstallerWorkerFlow(const QString &serverDir);
    void runPaperPurpurFlow(const QString &serverDir);
    void verifyAndFinish(const QString &serverDir);

    ServerDirectoryManager *m_dirManager;
    VersionFetcher          *m_fetcher  = nullptr;
    InstallerWorker          *m_worker   = nullptr;
    PaperPurpurDownloader    *m_paperDl  = nullptr;

    QComboBox      *m_loaderCombo;
    QComboBox      *m_gameVersionCombo;
    QComboBox      *m_loaderVersionCombo;
    QLineEdit      *m_nameEdit;
    QLineEdit      *m_javaPathEdit;
    QPushButton    *m_javaBtn;
    QLabel         *m_pathPreview;
    QPushButton    *m_createBtn;
    QProgressBar   *m_progressBar;
    QPlainTextEdit *m_logView;
    QLabel         *m_doneLabel;   // 安裝完成大字提示

    QMap<ModloaderType, QList<ModloaderVersion>> m_versionCache;
    QMap<ModloaderType, QStringList> m_gameVersionCache;
};
