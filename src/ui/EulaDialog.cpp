#include "EulaDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QFile>
#include <QTextStream>

EulaDialog::EulaDialog(const QString &serverDir, QWidget *parent)
    : QDialog(parent), m_serverDir(serverDir)
{
    setWindowTitle("Minecraft 最終使用者授權合約（EULA）");
    setMinimumSize(640, 480);

    auto *layout = new QVBoxLayout(this);

    auto *title = new QLabel("請閱讀以下授權合約，閱讀完畢後勾選「我同意」才能繼續。", this);
    title->setWordWrap(true);
    layout->addWidget(title);

    m_textBrowser = new QTextBrowser(this);
    m_textBrowser->setOpenExternalLinks(true);
    loadEulaText();
    layout->addWidget(m_textBrowser, 1);

    m_agreeCheck = new QCheckBox("我已閱讀並同意 Minecraft 最終使用者授權合約", this);
    layout->addWidget(m_agreeCheck);

    auto *btnLayout = new QHBoxLayout();
    m_confirmBtn = new QPushButton("確認同意並繼續", this);
    m_confirmBtn->setObjectName("PrimaryButton");
    m_confirmBtn->setEnabled(false);
    auto *cancelBtn = new QPushButton("取消", this);
    btnLayout->addStretch();
    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(m_confirmBtn);
    layout->addLayout(btnLayout);

    connect(m_agreeCheck, &QCheckBox::toggled, m_confirmBtn, &QPushButton::setEnabled);
    connect(m_confirmBtn, &QPushButton::clicked, this, [this]() {
        writeEulaAccepted(m_serverDir);
        accept();
    });
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
}

void EulaDialog::loadEulaText()
{
    // 優先讀取伺服器目錄下已生成的 eula.txt（首次啟動後伺服器會產生這個檔案）
    QFile eulaFile(m_serverDir + "/eula.txt");
    if (eulaFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_textBrowser->setPlainText(QString::fromUtf8(eulaFile.readAll()));
        return;
    }

    // 若 eula.txt 尚未生成，顯示 Mojang EULA 連結與摘要
    m_textBrowser->setHtml(
        "<h3>Minecraft 最終使用者授權合約 (EULA)</h3>"
        "<p>在啟動伺服器之前，您必須同意 Minecraft 的 EULA。</p>"
        "<p>完整合約內容請參閱：<a href='https://www.minecraft.net/zh-hant/eula'>"
        "https://www.minecraft.net/zh-hant/eula</a></p>"
        "<p><b>重點摘要：</b></p>"
        "<ul>"
        "<li>您可以免費架設非商業用途的 Minecraft 伺服器</li>"
        "<li>不得對遊戲本身或所需客戶端收費</li>"
        "<li>不得以商業目的分發或販售 Minecraft</li>"
        "<li>Mojang AB 保留隨時修改此合約的權利</li>"
        "</ul>"
        "<p>同意即代表您接受上述條款及完整 EULA 的所有內容。</p>"
    );
}

void EulaDialog::writeEulaAccepted(const QString &serverDir)
{
    QFile eulaFile(serverDir + "/eula.txt");
    if (eulaFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&eulaFile);
        out << "#By changing the setting below to TRUE you are indicating your agreement to our EULA\n";
        out << "#(https://aka.ms/MinecraftEULA)\n";
        out << "eula=true\n";
    }
}

bool EulaDialog::isEulaAccepted(const QString &serverDir)
{
    QFile f(serverDir + "/eula.txt");
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    const QString content = QString::fromUtf8(f.readAll());
    return content.contains("eula=true", Qt::CaseInsensitive);
}
