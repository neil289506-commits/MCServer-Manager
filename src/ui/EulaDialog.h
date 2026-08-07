#pragma once
#include <QDialog>
#include <QTextBrowser>
#include <QCheckBox>
#include <QPushButton>
#include <QString>

// 顯示 Minecraft EULA 內容，讓使用者閱讀後勾選同意
class EulaDialog : public QDialog
{
    Q_OBJECT
public:
    explicit EulaDialog(const QString &serverDir, QWidget *parent = nullptr);

    // 檢查該伺服器是否已同意過 EULA
    static bool isEulaAccepted(const QString &serverDir);

private:
    void writeEulaAccepted(const QString &serverDir);
    void loadEulaText();

    QString m_serverDir;
    QTextBrowser *m_textBrowser = nullptr;
    QCheckBox    *m_agreeCheck  = nullptr;
    QPushButton  *m_confirmBtn  = nullptr;
};
