#include "WorldManagementPage.h"
#include "../core/PropertiesFile.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QFrame>
#include <QFileDialog>
#include <QMessageBox>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>

WorldManagementPage::WorldManagementPage(QWidget *parent)
    : QWidget(parent), m_worldMgr(new WorldManager(this))
{
    connect(m_worldMgr, &WorldManager::progressMessage, this, &WorldManagementPage::appendLog);
    setupUi();
}

void WorldManagementPage::setupUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(12, 12, 12, 12);
    outer->setSpacing(16);

    auto *title = new QLabel("世界管理", this);
    title->setObjectName("SectionTitle");
    outer->addWidget(title);

    // ===== 區塊 1：更換世界 =====
    auto *replaceLabel = new QLabel("更換世界", this);
    replaceLabel->setStyleSheet("font-weight:bold; font-size:13px;");
    outer->addWidget(replaceLabel);

    auto *replaceDesc = new QLabel(
        "選擇一個包含世界存檔的 zip 壓縮檔，程式會自動找到 level.dat 所在的資料夾，"
        "並取代目前的世界（現有世界會先備份到 archived/ 資料夾）。", this);
    replaceDesc->setWordWrap(true);
    replaceDesc->setStyleSheet("color:#9aa0a6; font-size:11px;");
    outer->addWidget(replaceDesc);

    m_replaceBtn = new QPushButton("選擇 zip 並更換世界...", this);
    m_replaceBtn->setObjectName("PrimaryButton");
    connect(m_replaceBtn, &QPushButton::clicked, this, &WorldManagementPage::onReplaceWorld);
    outer->addWidget(m_replaceBtn);

    auto *sep1 = new QFrame(this);
    sep1->setFrameShape(QFrame::HLine);
    sep1->setStyleSheet("color:#2c2f33;");
    outer->addWidget(sep1);

    // ===== 區塊 2：檔案（開啟世界資料夾） =====
    auto *fileLabel = new QLabel("檔案", this);
    fileLabel->setStyleSheet("font-weight:bold; font-size:13px;");
    outer->addWidget(fileLabel);

    m_openFolderBtn = new QPushButton("📁 開啟世界資料夾", this);
    connect(m_openFolderBtn, &QPushButton::clicked, this, &WorldManagementPage::onOpenWorldFolder);
    outer->addWidget(m_openFolderBtn);

    auto *sep2 = new QFrame(this);
    sep2->setFrameShape(QFrame::HLine);
    sep2->setStyleSheet("color:#2c2f33;");
    outer->addWidget(sep2);

    // ===== 區塊 3：生成新世界 =====
    auto *genLabel = new QLabel("生成新世界", this);
    genLabel->setStyleSheet("font-weight:bold; font-size:13px;");
    outer->addWidget(genLabel);

    auto *genDesc = new QLabel(
        "設定新世界的生成參數，按下「生成」後會把現有世界備份到 archived/ 資料夾並刪除，"
        "伺服器下次啟動時會依照這裡的設定自動生成一個全新世界。", this);
    genDesc->setWordWrap(true);
    genDesc->setStyleSheet("color:#9aa0a6; font-size:11px;");
    outer->addWidget(genDesc);

    auto *form = new QFormLayout();
    form->setSpacing(8);

    m_seedEdit = new QLineEdit(this);
    m_seedEdit->setPlaceholderText("留空 = 隨機種子");
    form->addRow("種子碼：", m_seedEdit);

    m_levelTypeCombo = new QComboBox(this);
    m_levelTypeCombo->addItem("預設", "minecraft:normal");
    m_levelTypeCombo->addItem("超平坦", "minecraft:flat");
    m_levelTypeCombo->addItem("大型生態域", "minecraft:large_biomes");
    m_levelTypeCombo->addItem("放大化", "minecraft:amplified");
    m_levelTypeCombo->addItem("單一生態域", "minecraft:single_biome_surface");
    form->addRow("世界類型：", m_levelTypeCombo);

    m_clearDatapacksCheck = new QCheckBox("清除已安裝的資料包（datapacks）", this);
    form->addRow("", m_clearDatapacksCheck);

    m_generateStructuresCheck = new QCheckBox("生成結構（村莊、要塞等）", this);
    m_generateStructuresCheck->setChecked(true);
    form->addRow("", m_generateStructuresCheck);

    m_generateBonusChestCheck = new QCheckBox("生成獎勵箱", this);
    form->addRow("", m_generateBonusChestCheck);

    m_hardcoreCheck = new QCheckBox("極限模式（Hardcore）", this);
    form->addRow("", m_hardcoreCheck);

    outer->addLayout(form);

    m_generateBtn = new QPushButton("生成新世界", this);
    m_generateBtn->setStyleSheet(
        "QPushButton{background:#8b0000;color:#fff;border-radius:8px;padding:8px 16px;}"
        "QPushButton:hover{background:#a00000;}");
    connect(m_generateBtn, &QPushButton::clicked, this, &WorldManagementPage::onGenerateNewWorld);
    outer->addWidget(m_generateBtn);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setVisible(false);
    outer->addWidget(m_progressBar);

    m_logLabel = new QLabel(this);
    m_logLabel->setWordWrap(true);
    m_logLabel->setStyleSheet("color:#9aa0a6; font-size:11px;");
    outer->addWidget(m_logLabel);

    outer->addStretch();
}

void WorldManagementPage::loadServer(const ServerInstance &server)
{
    m_server = server;
}

void WorldManagementPage::appendLog(const QString &line)
{
    m_logLabel->setText(m_logLabel->text() + (m_logLabel->text().isEmpty() ? "" : "\n") + line);
}

void WorldManagementPage::onReplaceWorld()
{
    if (m_server.rootDir.isEmpty()) {
        QMessageBox::warning(this, "錯誤", "請先在左側選擇一個伺服器");
        return;
    }

    const QString zipPath = QFileDialog::getOpenFileName(
        this, "選擇世界存檔 zip", QDir::homePath(), "Zip 壓縮檔 (*.zip)");
    if (zipPath.isEmpty()) return;

    // 先確認找得到 level.dat，讓使用者在真正動手（備份、刪除）之前
    // 就知道這個 zip 是不是有效的世界存檔。
    QString internalFolder, findError;
    if (!m_worldMgr->findWorldFolderInZip(zipPath, internalFolder, &findError)) {
        QMessageBox::warning(this, "無效的世界檔案", findError);
        return;
    }

    if (QMessageBox::warning(this, "確認更換世界",
            "即將更換目前的世界。\n\n"
            "現有世界檔案將被刪除，並備份到 archived\\ 資料夾。\n"
            "此操作在備份完成後無法復原原本的世界（除非從備份還原）。\n\n"
            "確定要繼續嗎？",
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    m_logLabel->clear();
    m_replaceBtn->setEnabled(false);
    m_progressBar->setVisible(true);
    m_progressBar->setRange(0, 0);

    QString error;
    const bool ok = m_worldMgr->replaceWorld(m_server.rootDir, zipPath, &error);

    m_progressBar->setVisible(false);
    m_replaceBtn->setEnabled(true);

    if (!ok) {
        QMessageBox::warning(this, "更換失敗", error);
        return;
    }
    QMessageBox::information(this, "完成", "世界已成功更換！若伺服器正在執行中，需重啟才會套用。");
}

void WorldManagementPage::onOpenWorldFolder()
{
    if (m_server.rootDir.isEmpty()) {
        QMessageBox::warning(this, "錯誤", "請先在左側選擇一個伺服器");
        return;
    }
    const QString worldDir = m_server.rootDir + "/world";
    QDir().mkpath(worldDir); // 世界資料夾可能還不存在（伺服器沒啟動過），先建立好再開啟
    QDesktopServices::openUrl(QUrl::fromLocalFile(worldDir));
}

void WorldManagementPage::onGenerateNewWorld()
{
    if (m_server.rootDir.isEmpty()) {
        QMessageBox::warning(this, "錯誤", "請先在左側選擇一個伺服器");
        return;
    }

    if (QMessageBox::warning(this, "確認生成新世界",
            "即將生成一個全新世界。\n\n"
            "現有世界檔案將被刪除，並備份到 archived\\ 資料夾。\n"
            "此操作完成後，伺服器下次啟動時會依照設定的參數自動生成新世界。\n\n"
            "確定要繼續嗎？",
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    m_logLabel->clear();
    m_generateBtn->setEnabled(false);
    m_progressBar->setVisible(true);
    m_progressBar->setRange(0, 0);

    QString error;
    const bool ok = m_worldMgr->prepareNewWorld(m_server.rootDir, &error);

    m_progressBar->setVisible(false);
    m_generateBtn->setEnabled(true);

    if (!ok) {
        QMessageBox::warning(this, "操作失敗", error);
        return;
    }

    // 備份/刪除完成後，把使用者設定的生成參數寫進 server.properties，
    // 讓伺服器下次啟動時依照這些設定生成新世界。
    PropertiesFile props;
    props.loadOrDefault(m_server.propertiesPath());

    if (!m_seedEdit->text().trimmed().isEmpty())
        props.setValue("level-seed", m_seedEdit->text().trimmed());
    else
        props.setValue("level-seed", "");

    props.setValue("level-type", m_levelTypeCombo->currentData().toString());
    props.setValue("generate-structures", m_generateStructuresCheck->isChecked() ? "true" : "false");
    props.setValue("hardcore", m_hardcoreCheck->isChecked() ? "true" : "false");

    if (m_clearDatapacksCheck->isChecked()) {
        props.setValue("initial-enabled-packs", "vanilla");
        props.setValue("initial-disabled-packs", "");
    }

    // 獎勵箱不是 server.properties 的標準欄位（那是單機版創建世界視窗的選項），
    // 專用伺服器要生成獎勵箱得透過資料包或指令實現；這裡先把使用者的選擇
    // 記錄在註解裡，避免選項看起來「消失」卻沒有任何效果的困惑。
    if (m_generateBonusChestCheck->isChecked()) {
        appendLog("提示：專用伺服器沒有內建的「獎勵箱」設定欄位，"
                  "如需要獎勵箱效果，建議在伺服器啟動後用資料包或指令另外實現。");
    }

    if (!props.save(m_server.propertiesPath())) {
        QMessageBox::warning(this, "警告",
            "世界備份/清除已完成，但寫入 server.properties 設定時發生錯誤，"
            "請至「設定檔」分頁手動確認相關設定。");
        return;
    }

    QMessageBox::information(this, "完成",
        "已備份並清除現有世界，生成參數已寫入設定檔。\n啟動伺服器時會自動生成新世界。");
}
