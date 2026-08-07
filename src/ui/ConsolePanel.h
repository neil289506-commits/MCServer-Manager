#pragma once
#include <QWidget>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QPushButton>

class ConsolePanel : public QWidget
{
    Q_OBJECT
public:
    explicit ConsolePanel(QWidget *parent = nullptr);

public slots:
    void appendLine(const QString &serverId, const QString &line);
    void clear();

signals:
    void commandEntered(const QString &command);

private:
    QPlainTextEdit *m_log   = nullptr;
    QLineEdit      *m_input = nullptr;
    QPushButton    *m_send  = nullptr;
};
