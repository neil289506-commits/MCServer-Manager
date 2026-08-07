#include "PropertiesEditorPage.h"
#include <QScrollArea>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QMessageBox>
#include <QFrame>

// 已知的 boolean key（全部 server.properties 中值為 true/false 的欄位）
static const QStringList BOOL_KEYS = {
    "online-mode","white-list","pvp","spawn-npcs","spawn-animals",
    "spawn-monsters","generate-structures","allow-flight","allow-nether",
    "enable-command-block","enable-query","enable-rcon","hardcore",
    "force-gamemode","prevent-proxy-connections","use-native-transport",
    "enable-jmx-monitoring","sync-chunk-writes","enable-status",
    "broadcast-rcon-to-ops","broadcast-console-to-ops","preview-features",
    "log-ips","pause-when-empty-seconds","accepts-transfers"
};

// 已知的有限選項欄位
static const QMap<QString, QStringList> ENUM_KEYS = {
    {"gamemode",  {"survival","creative","adventure","spectator"}},
    {"difficulty",{"peaceful","easy","normal","hard"}},
    {"level-type",{"minecraft:default","minecraft:flat","minecraft:large_biomes",
                   "minecraft:amplified","minecraft:single_biome_surface"}},
};

PropertiesEditorPage::PropertiesEditorPage(QWidget *parent) : QWidget(parent)
{
    setObjectName("PropertiesEditorPage");
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(12, 12, 12, 12);
    outer->setSpacing(8);

    auto *topRow = new QHBoxLayout();
    auto *title = new QLabel("設定檔（server.properties）", this);
    title->setObjectName("SectionTitle");
    m_searchBox = new QLineEdit(this);
    m_searchBox->setPlaceholderText("搜尋設定項目...");
    m_searchBox->setMaximumWidth(200);
    connect(m_searchBox, &QLineEdit::textChanged, this, &PropertiesEditorPage::onSearch);
    topRow->addWidget(title);
    topRow->addStretch();
    topRow->addWidget(m_searchBox);
    outer->addLayout(topRow);

    // 捲動區域放所有設定欄位
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_formWidget = new QWidget();
    m_formLayout = new QVBoxLayout(m_formWidget);
    m_formLayout->setContentsMargins(8, 8, 8, 8);
    m_formLayout->setSpacing(6);
    m_formLayout->addStretch();

    scroll->setWidget(m_formWidget);
    outer->addWidget(scroll, 1);

    m_saveBtn = new QPushButton("儲存變更", this);
    m_saveBtn->setObjectName("PrimaryButton");
    connect(m_saveBtn, &QPushButton::clicked, this, &PropertiesEditorPage::onSave);
    auto *btnRow = new QHBoxLayout();
    btnRow->addStretch();
    btnRow->addWidget(m_saveBtn);
    outer->addLayout(btnRow);
}

void PropertiesEditorPage::clearForm()
{
    m_editors.clear();
    // 移除所有 widget（除了最後的 stretch）
    while (m_formLayout->count() > 1) {
        QLayoutItem *item = m_formLayout->takeAt(0);
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }
}

void PropertiesEditorPage::loadServer(const ServerInstance &server)
{
    m_server = server;
    if (!m_props.load(server.propertiesPath())) {
        clearForm();
        return;
    }
    buildForm();
}

void PropertiesEditorPage::buildForm()
{
    clearForm();
    const QString filter = m_searchBox->text().trimmed().toLower();

    for (const auto &entry : m_props.entries()) {
        if (entry.isComment()) continue;
        if (!filter.isEmpty() && !entry.key.toLower().contains(filter)
            && !entry.value.toLower().contains(filter))
            continue;

        // 外框行：label + editor
        auto *row = new QWidget(m_formWidget);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(12);

        auto *keyLabel = new QLabel(entry.key, row);
        keyLabel->setFixedWidth(220);
        keyLabel->setToolTip(entry.key);
        keyLabel->setStyleSheet("color:#9aa0a6;");
        rowLayout->addWidget(keyLabel);

        QWidget *editor = nullptr;

        if (BOOL_KEYS.contains(entry.key)) {
            // true/false → QCheckBox（類似 Aternos 的開關）
            auto *cb = new QCheckBox(row);
            cb->setChecked(entry.value.trimmed().toLower() == "true");
            cb->setText(cb->isChecked() ? "開啟" : "關閉");
            connect(cb, &QCheckBox::toggled, cb, [cb](bool v){ cb->setText(v ? "開啟" : "關閉"); });
            editor = cb;
        } else if (ENUM_KEYS.contains(entry.key)) {
            // 有限選項 → QComboBox
            auto *combo = new QComboBox(row);
            combo->addItems(ENUM_KEYS[entry.key]);
            int idx = combo->findText(entry.value.trimmed());
            if (idx >= 0) combo->setCurrentIndex(idx);
            editor = combo;
        } else {
            // 其餘 → QLineEdit
            auto *le = new QLineEdit(entry.value, row);
            editor = le;
        }

        rowLayout->addWidget(editor, 1);
        m_editors.insert(entry.key, editor);

        // 分隔線
        auto *sep = new QFrame(m_formWidget);
        sep->setFrameShape(QFrame::HLine);
        sep->setStyleSheet("color:#2c2f33;");

        // 插在 stretch 之前
        const int pos = m_formLayout->count() - 1;
        m_formLayout->insertWidget(pos, row);
        m_formLayout->insertWidget(pos + 1, sep);
    }
}

void PropertiesEditorPage::onSearch(const QString &)
{
    buildForm();
}

void PropertiesEditorPage::onSave()
{
    if (m_server.rootDir.isEmpty()) return;

    for (auto it = m_editors.constBegin(); it != m_editors.constEnd(); ++it) {
        const QString &key = it.key();
        QWidget *w = it.value();
        QString val;
        if (auto *cb = qobject_cast<QCheckBox*>(w))
            val = cb->isChecked() ? "true" : "false";
        else if (auto *combo = qobject_cast<QComboBox*>(w))
            val = combo->currentText();
        else if (auto *le = qobject_cast<QLineEdit*>(w))
            val = le->text();
        m_props.setValue(key, val);
    }

    if (!m_props.save(m_server.propertiesPath()))
        QMessageBox::warning(this, "儲存失敗", "無法寫入 server.properties");
    else
        QMessageBox::information(this, "已儲存", "設定已儲存，重啟伺服器後生效。");
}
