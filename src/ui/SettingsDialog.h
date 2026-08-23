#pragma once

#include <QDialog>
#include "i18n/LanguageManager.h"

class QComboBox;
class QLineEdit;
class QLabel;
class QGroupBox;
class QPushButton;

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);

private slots:
    void onLanguageChanged(int index);
    void onApply();
    void onCancel();

private:
    void setupUi();
    void loadCurrentSettings();
    void retranslateUi();

    QLabel *m_languageLabel = nullptr;
    QLabel *m_apiKeyLabel = nullptr;
    QGroupBox *m_languageGroup = nullptr;
    QGroupBox *m_apiKeyGroup = nullptr;
    QComboBox *m_languageCombo = nullptr;
    QLineEdit *m_apiKeyEdit = nullptr;
    QPushButton *m_applyButton = nullptr;
    QPushButton *m_cancelButton = nullptr;
    LanguageManager::Language m_initialLanguage;
};