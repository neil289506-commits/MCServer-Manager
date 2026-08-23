#pragma once
#include <QWidget>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QVector>
#include "../core/ServerInstance.h"

// 左側導航：頂部「+ 新增伺服器」按鈕、下方伺服器清單（依 loader 顯示圖示與顏色標籤）、
// 底部「⚙ 設定」按鈕（目前只用來輸入 CurseForge API Key，之後可擴充成完整設定頁）。
class SidebarWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SidebarWidget(QWidget *parent = nullptr);

    void setServerList(const QVector<ServerInstance> &servers);
    void retranslateUi();

signals:
    void createServerClicked();
    void serverSelected(const QString &serverId); // serverId = rootDir
    void settingsClicked();
    void refreshClicked();

private:
    QLabel *m_titleLabel = nullptr;
    QListWidget *m_list = nullptr;
    QPushButton *m_createBtn = nullptr;
    QPushButton *m_refreshBtn = nullptr;
    QPushButton *m_settingsBtn = nullptr;
};
