#pragma once
#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QComboBox>
#include <QProgressBar>
#include <QTabWidget>
#include <QLabel>
#include "../network/ModrinthApi.h"

class ModBrowserPage : public QWidget
{
    Q_OBJECT
public:
    explicit ModBrowserPage(const QString &gameVersion,
                             const QString &loader,
                             QWidget *parent = nullptr);

    // 切換伺服器時更新版本/loader/modsDir
    void setContext(const QString &gameVersion, const QString &loader, const QString &serverDir);

private slots:
    // ---- 搜尋頁 ----
    void onSearchClicked();
    void onModSelected(int row);
    void onVersionsReady(const QVector<ModrinthFileInfo> &files);
    void onSearchResults(const QVector<ModrinthModSummary> &results);
    void onDownloadClicked();

    // ---- 已安裝頁 ----
    void refreshInstalledList();
    void onToggleMod();
    void onDeleteMod();

private:
    void setupUi();
    void downloadFile(const QString &url, const QString &filename);

    QString m_gameVersion;
    QString m_loader;
    QString m_serverDir;
    ModrinthApi *m_api;

    QTabWidget *m_tabs;

    // 搜尋頁
    QLineEdit   *m_searchInput;
    QComboBox   *m_filterCombo;
    QPushButton *m_searchBtn;
    QTableWidget *m_resultTable;
    QTableWidget *m_filesTable;
    QPushButton *m_downloadBtn;
    QProgressBar *m_progressBar;
    QLabel      *m_statusLabel;
    QString m_currentProjectId;

    // 已安裝頁
    QTableWidget *m_installedTable;
    QPushButton  *m_toggleBtn;
    QPushButton  *m_deleteBtn;
};
