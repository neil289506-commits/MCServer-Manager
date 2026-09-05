#pragma once
#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QCheckBox>
#include <QLabel>
#include <QProgressBar>
#include "../core/ServerInstance.h"
#include "../core/WorldManager.h"

// 世界管理分頁：更換世界（匯入 zip）、開啟世界資料夾、生成新世界
class WorldManagementPage : public QWidget
{
    Q_OBJECT
public:
    explicit WorldManagementPage(QWidget *parent = nullptr);
    void loadServer(const ServerInstance &server);

private slots:
    void onReplaceWorld();
    void onOpenWorldFolder();
    void onGenerateNewWorld();

private:
    void setupUi();
    void appendLog(const QString &line);

    ServerInstance m_server;
    WorldManager *m_worldMgr;

    // ---- 更換世界 ----
    QPushButton *m_replaceBtn;

    // ---- 開啟資料夾 ----
    QPushButton *m_openFolderBtn;

    // ---- 生成新世界 ----
    QLineEdit   *m_seedEdit;
    QComboBox   *m_levelTypeCombo;
    QCheckBox   *m_clearDatapacksCheck;
    QCheckBox   *m_generateStructuresCheck;
    QCheckBox   *m_generateBonusChestCheck;
    QCheckBox   *m_hardcoreCheck;
    QPushButton *m_generateBtn;

    QProgressBar *m_progressBar;
    QLabel       *m_logLabel;
};
