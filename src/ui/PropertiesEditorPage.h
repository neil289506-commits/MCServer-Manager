#pragma once
#include <QWidget>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>
#include <QComboBox>
#include <QMap>
#include "../core/ServerInstance.h"
#include "../core/PropertiesFile.h"

class PropertiesEditorPage : public QWidget
{
    Q_OBJECT
public:
    explicit PropertiesEditorPage(QWidget *parent = nullptr);
    void loadServer(const ServerInstance &server);

private slots:
    void onSave();
    void onSearch(const QString &text);

private:
    void buildForm();
    void clearForm();

    ServerInstance m_server;
    PropertiesFile m_props;

    QLineEdit   *m_searchBox = nullptr;
    QWidget     *m_formWidget = nullptr;
    QVBoxLayout *m_formLayout = nullptr;
    QPushButton *m_saveBtn    = nullptr;

    // 記錄每個 key 對應的 widget（用於讀回值）
    QMap<QString, QWidget*> m_editors;
};
