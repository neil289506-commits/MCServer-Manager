#pragma once
#include <QWidget>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QMap>
#include <QStringList>

class ConsolePanel : public QWidget
{
    Q_OBJECT
public:
    explicit ConsolePanel(QWidget *parent = nullptr);
    void setActiveServer(const QString &serverId);

public slots:
    void appendLine(const QString &serverId, const QString &line);
    void clear();
    void clearServer(const QString &serverId);

signals:
    void commandEntered(const QString &command);

private:
    void renderActiveServerLog();

    QPlainTextEdit *m_log   = nullptr;
    QLineEdit      *m_input = nullptr;
    QPushButton    *m_send  = nullptr;
    QString         m_activeServerId;
    QMap<QString, QStringList> m_serverLogs;
};
