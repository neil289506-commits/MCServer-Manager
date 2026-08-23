#include "SidebarWidget.h"
#include "i18n/LanguageManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QStyle>

SidebarWidget::SidebarWidget(QWidget *parent) : QWidget(parent)
{
    setObjectName("SidebarWidget");
    setFixedWidth(240);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 16, 12, 16);
    layout->setSpacing(12);

    auto *titleRow = new QHBoxLayout();
    m_titleLabel = new QLabel(this);
    m_titleLabel->setObjectName("SidebarTitle");
    m_refreshBtn = new QPushButton(this);
    m_refreshBtn->setObjectName("IconButton");
    m_refreshBtn->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    m_refreshBtn->setFixedSize(28, 28);
    m_refreshBtn->setToolTip("刷新伺服器清單");
    m_refreshBtn->setCursor(Qt::PointingHandCursor);
    connect(m_refreshBtn, &QPushButton::clicked, this, &SidebarWidget::refreshClicked);
    titleRow->addWidget(m_titleLabel, 1);
    titleRow->addWidget(m_refreshBtn);
    layout->addLayout(titleRow);

    m_createBtn = new QPushButton(this);
    m_createBtn->setObjectName("PrimaryButton");
    connect(m_createBtn, &QPushButton::clicked, this, &SidebarWidget::createServerClicked);
    layout->addWidget(m_createBtn);

    m_list = new QListWidget(this);
    m_list->setObjectName("ServerList");
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        emit serverSelected(item->data(Qt::UserRole).toString());
    });
    layout->addWidget(m_list, 1);

    m_settingsBtn = new QPushButton(this);
    connect(m_settingsBtn, &QPushButton::clicked, this, &SidebarWidget::settingsClicked);
    layout->addWidget(m_settingsBtn);

    connect(&LanguageManager::instance(), &LanguageManager::languageChanged,
            this, [this](LanguageManager::Language) { retranslateUi(); });
    retranslateUi();
}

void SidebarWidget::retranslateUi()
{
    m_titleLabel->setText(TR("App.Title"));
    m_createBtn->setText(TR("App.NewServer"));
    m_refreshBtn->setToolTip(TR("Common.Refresh"));
    m_settingsBtn->setText(TR("Settings.Title"));
}

void SidebarWidget::setServerList(const QVector<ServerInstance> &servers)
{
    m_list->clear();
    for (const auto &s : servers) {
        const auto cap = capabilityOf(s.loaderType);
        auto *item = new QListWidgetItem(QString("%1  [%2 %3]")
                                          .arg(s.name, modloaderName(s.loaderType), s.gameVersion));
        item->setData(Qt::UserRole, s.rootDir);
        item->setForeground(QColor(cap.color));
        m_list->addItem(item);
    }
}
