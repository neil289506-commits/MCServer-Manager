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
#include <QMap>

// 已知的 boolean key（全部 server.properties 中值為 true/false 的欄位）
static const QStringList BOOL_KEYS = {
    "online-mode","white-list","pvp","spawn-npcs","spawn-animals",
    "spawn-monsters","generate-structures","allow-flight","allow-nether",
    "enable-command-block","enable-query","enable-rcon","hardcore",
    "force-gamemode","prevent-proxy-connections","use-native-transport",
    "enable-jmx-monitoring","sync-chunk-writes","enable-status",
    "broadcast-rcon-to-ops","broadcast-console-to-ops","preview-features",
    "log-ips","accepts-transfers","enforce-secure-profile","enforce-whitelist",
    "require-resource-pack","hide-online-players","debug","snooper-enabled"
    // 注意：pause-when-empty-seconds 是數字（秒數），之前誤放在這個清單裡
    // 導致它被畫成開關而不是輸入框，已移除。
};

// 已知的有限選項欄位
static const QMap<QString, QStringList> ENUM_KEYS = {
    {"gamemode",  {"survival","creative","adventure","spectator"}},
    {"difficulty",{"peaceful","easy","normal","hard"}},
    {"level-type",{"minecraft:default","minecraft:flat","minecraft:large_biomes",
                   "minecraft:amplified","minecraft:single_biome_surface"}},
};

// 官方 server.properties 全部欄位的中文說明對照表，
// 標籤格式顯示「中文說明 (英文 key)」，方便對照 Mojang 官方文件。
// 找不到翻譯的 key（例如未來版本新增的欄位）就直接顯示原始 key。
QString PropertiesEditorPage::translateKey(const QString &key)
{
    static const QMap<QString, QString> dict = {
        {"accepts-transfers", "允許跨伺服器轉移玩家"},
        {"allow-flight", "允許飛行（生存模式）"},
        {"allow-nether", "啟用地獄維度"},
        {"broadcast-console-to-ops", "主控台訊息廣播給 OP"},
        {"broadcast-rcon-to-ops", "RCON 訊息廣播給 OP"},
        {"bug-report-link", "錯誤回報連結"},
        {"difficulty", "難度"},
        {"enable-command-block", "啟用指令方塊"},
        {"enable-jmx-monitoring", "啟用 JMX 監控"},
        {"enable-query", "啟用查詢協定（GameSpy4）"},
        {"enable-rcon", "啟用 RCON 遠端控制"},
        {"enable-status", "允許顯示在伺服器列表"},
        {"enforce-secure-profile", "強制要求安全帳號驗證"},
        {"enforce-whitelist", "強制套用白名單"},
        {"entity-broadcast-range-percentage", "實體廣播範圍百分比"},
        {"force-gamemode", "強制玩家使用預設遊戲模式"},
        {"function-permission-level", "函式權限等級"},
        {"gamemode", "遊戲模式"},
        {"generate-structures", "生成結構（村莊、要塞等）"},
        {"generator-settings", "地形生成器設定（JSON）"},
        {"hardcore", "極限模式"},
        {"hide-online-players", "隱藏線上玩家清單"},
        {"initial-disabled-packs", "初始停用的資料包"},
        {"initial-enabled-packs", "初始啟用的資料包"},
        {"level-name", "世界名稱（存檔資料夾名）"},
        {"level-seed", "世界種子"},
        {"level-type", "世界類型"},
        {"log-ips", "記錄玩家 IP"},
        {"max-chained-neighbor-updates", "最大連鎖方塊更新次數"},
        {"max-players", "最大玩家人數"},
        {"max-tick-time", "單一 tick 最長時間（毫秒）"},
        {"max-world-size", "世界最大半徑（格）"},
        {"motd", "伺服器訊息（Message of the Day）"},
        {"network-compression-threshold", "網路封包壓縮門檻"},
        {"online-mode", "正版驗證"},
        {"op-permission-level", "OP 權限等級"},
        {"pause-when-empty-seconds", "無人時暫停世界秒數"},
        {"player-idle-timeout", "玩家閒置踢出時間（分鐘，0=不限制）"},
        {"prevent-proxy-connections", "阻擋代理伺服器連線"},
        {"pvp", "允許玩家互相攻擊"},
        {"query.port", "查詢協定連接埠"},
        {"rate-limit", "封包速率限制（0=不限制）"},
        {"rcon.password", "RCON 密碼"},
        {"rcon.port", "RCON 連接埠"},
        {"require-resource-pack", "強制要求資源包"},
        {"resource-pack", "資源包下載連結"},
        {"resource-pack-id", "資源包 ID"},
        {"resource-pack-prompt", "資源包提示訊息"},
        {"resource-pack-sha1", "資源包 SHA1 校驗碼"},
        {"server-ip", "伺服器綁定 IP（留空=全部介面）"},
        {"server-port", "伺服器連接埠"},
        {"simulation-distance", "模擬距離（區塊）"},
        {"spawn-monsters", "生成怪物"},
        {"spawn-protection", "重生點保護半徑（格）"},
        {"sync-chunk-writes", "同步區塊寫入"},
        {"text-filtering-config", "文字過濾設定"},
        {"text-filtering-version", "文字過濾版本"},
        {"use-native-transport", "使用原生網路傳輸（僅 Linux）"},
        {"view-distance", "視野距離（區塊）"},
        {"white-list", "啟用白名單"},
        // 舊版相容/曾出現過但新版已移除的欄位，保留翻譯避免顯示原始英文
        {"spawn-npcs", "生成村民 NPC"},
        {"spawn-animals", "生成動物"},
        {"snooper-enabled", "允許回傳統計資料給 Mojang"},
        {"debug", "除錯模式"},
    };

    const auto it = dict.constFind(key);
    if (it != dict.constEnd())
        return QString("%1 (%2)").arg(it.value(), key);
    return key; // 找不到翻譯，顯示原始 key
}

PropertiesEditorPage::PropertiesEditorPage(QWidget *parent) : QWidget(parent)
{
    setObjectName("PropertiesEditorPage");
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(12, 12, 12, 12);
    outer->setSpacing(8);

    auto *topRow = new QHBoxLayout();
    auto *title = new QLabel("設定檔（server.properties）", this);
    title->setObjectName("SectionTitle");
    topRow->addWidget(title);
    topRow->addStretch();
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
    // loadOrDefault：檔案不存在時（伺服器還沒啟動過一次，Minecraft 尚未
    // 自動產生 server.properties）改用內建預設範本，畫面才不會空白。
    // 之前用 load() 檔案不存在直接回傳 false，UI 就整頁清空，
    // 這正是「沒顯示」的原因。
    m_props.loadOrDefault(server.propertiesPath());
    buildForm();
}

void PropertiesEditorPage::buildForm()
{
    clearForm();

    for (const auto &entry : m_props.entries()) {
        if (entry.isComment()) continue;

        // 外框行：label + editor
        auto *row = new QWidget(m_formWidget);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(12);

        auto *keyLabel = new QLabel(translateKey(entry.key), row);
        keyLabel->setFixedWidth(260);
        keyLabel->setWordWrap(true);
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
