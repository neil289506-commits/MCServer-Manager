#include "SettingsDialog.h"
#include "security/CurseForgeSecureStorage.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent),
      m_initialLanguage(LanguageManager::instance().currentLanguage())
{
    setupUi();
    loadCurrentSettings();
    retranslateUi();

    connect(&LanguageManager::instance(), &LanguageManager::languageChanged,
            this, &SettingsDialog::retranslateUi);
}

void SettingsDialog::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);

    m_languageGroup = new QGroupBox(this);
    auto *languageLayout = new QFormLayout(m_languageGroup);
    m_languageLabel = new QLabel(m_languageGroup);
    m_languageCombo = new QComboBox(m_languageGroup);
    m_languageCombo->addItem(
        LanguageManager::languageName(LanguageManager::Language::ChineseTraditional),
        static_cast<int>(LanguageManager::Language::ChineseTraditional));
    m_languageCombo->addItem(
        LanguageManager::languageName(LanguageManager::Language::English),
        static_cast<int>(LanguageManager::Language::English));
    languageLayout->addRow(m_languageLabel, m_languageCombo);

    m_apiKeyGroup = new QGroupBox(this);
    auto *apiKeyLayout = new QFormLayout(m_apiKeyGroup);
    m_apiKeyLabel = new QLabel(m_apiKeyGroup);
    m_apiKeyEdit = new QLineEdit(m_apiKeyGroup);
    m_apiKeyEdit->setEchoMode(QLineEdit::Password);
    apiKeyLayout->addRow(m_apiKeyLabel, m_apiKeyEdit);

    auto *buttonBox = new QDialogButtonBox(this);
    m_applyButton = buttonBox->addButton(QDialogButtonBox::Save);
    m_cancelButton = buttonBox->addButton(QDialogButtonBox::Cancel);

    mainLayout->addWidget(m_languageGroup);
    mainLayout->addWidget(m_apiKeyGroup);
    mainLayout->addWidget(buttonBox);

    connect(m_languageCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsDialog::onLanguageChanged);
    connect(m_applyButton, &QPushButton::clicked, this, &SettingsDialog::onApply);
    connect(m_cancelButton, &QPushButton::clicked, this, &SettingsDialog::onCancel);
}

void SettingsDialog::loadCurrentSettings()
{
    const auto currentLanguage = LanguageManager::instance().currentLanguage();
    for (int index = 0; index < m_languageCombo->count(); ++index) {
        if (m_languageCombo->itemData(index).toInt() == static_cast<int>(currentLanguage)) {
            m_languageCombo->setCurrentIndex(index);
            break;
        }
    }

    m_apiKeyEdit->setText(CurseForgeSecureStorage::loadApiKey());
}

void SettingsDialog::retranslateUi()
{
    setWindowTitle(TR("Settings.Title"));
    m_languageGroup->setTitle(TR("Settings.Language"));
    m_languageLabel->setText(TR("Settings.Language"));
    m_apiKeyGroup->setTitle(TR("Settings.APIKey"));
    m_apiKeyLabel->setText(TR("Settings.APIKey"));
    m_applyButton->setText(TR("Settings.Save"));
    m_cancelButton->setText(TR("Settings.Cancel"));
}

void SettingsDialog::onLanguageChanged(int index)
{
    const auto language = static_cast<LanguageManager::Language>(
        m_languageCombo->itemData(index).toInt());
    LanguageManager::instance().setLanguage(language);
}

void SettingsDialog::onApply()
{
    if (!CurseForgeSecureStorage::saveApiKey(m_apiKeyEdit->text())) {
        QMessageBox::warning(this, TR("Common.Warning"),
            TR("Settings.Save") + ":\n" + CurseForgeSecureStorage::lastError());
        return;
    }

    accept();
}

void SettingsDialog::onCancel()
{
    if (LanguageManager::instance().currentLanguage() != m_initialLanguage)
        LanguageManager::instance().setLanguage(m_initialLanguage);
    reject();
}