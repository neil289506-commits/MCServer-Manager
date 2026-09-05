#include "LanguageManager.h"
#include <QDir>
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QSettings>
#include <QApplication>
#include <QAbstractButton>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QTabWidget>
#include <QWidget>
#include <QEvent>

static void collectTranslationPairs(const QJsonValue &oldValue,
                                    const QJsonValue &newValue,
                                    QHash<QString, QString> &pairs)
{
    if (oldValue.isObject() && newValue.isObject()) {
        const auto oldObject = oldValue.toObject();
        const auto newObject = newValue.toObject();
        for (auto it = oldObject.constBegin(); it != oldObject.constEnd(); ++it)
            collectTranslationPairs(it.value(), newObject.value(it.key()), pairs);
    } else if (oldValue.isString() && newValue.isString()) {
        pairs.insert(oldValue.toString(), newValue.toString());
    }
}

static void translateWidget(QWidget *widget, const QHash<QString, QString> &pairs)
{
    const auto translate = [&pairs](const QString &text) {
        return pairs.value(text, text);
    };

    widget->setWindowTitle(translate(widget->windowTitle()));
    widget->setToolTip(translate(widget->toolTip()));

    if (auto *button = qobject_cast<QAbstractButton *>(widget))
        button->setText(translate(button->text()));
    if (auto *label = qobject_cast<QLabel *>(widget))
        label->setText(translate(label->text()));
    if (auto *group = qobject_cast<QGroupBox *>(widget))
        group->setTitle(translate(group->title()));
    if (auto *edit = qobject_cast<QLineEdit *>(widget))
        edit->setPlaceholderText(translate(edit->placeholderText()));
    if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        for (int index = 0; index < combo->count(); ++index)
            combo->setItemText(index, translate(combo->itemText(index)));
    }
    if (auto *tabs = qobject_cast<QTabWidget *>(widget)) {
        for (int index = 0; index < tabs->count(); ++index)
            tabs->setTabText(index, translate(tabs->tabText(index)));
    }
}

LanguageManager &LanguageManager::instance()
{
    static LanguageManager mgr;
    return mgr;
}

LanguageManager::LanguageManager()
{
    // 從 QSettings 讀取上次使用過的語言，預設中文
    QSettings settings;
    const int saved = settings.value("Language", static_cast<int>(Language::ChineseTraditional)).toInt();
    m_current = static_cast<Language>(saved);

    // 立刻載入對應語言的翻譯檔，讓 UI 初始化時就能用 TR() 取得正確文字
    loadLanguage(m_current);
    const QJsonObject currentTranslations = m_translations;
    const Language otherLanguage = m_current == Language::English
        ? Language::ChineseTraditional : Language::English;
    if (loadLanguage(otherLanguage)) {
        collectTranslationPairs(QJsonValue(m_translations),
                                QJsonValue(currentTranslations), m_runtimePairs);
        m_translations = currentTranslations;
    }
    const auto initialValues = m_runtimePairs.values();
    for (const QString &value : initialValues)
        m_runtimePairs.insert(value, value);
    qApp->installEventFilter(this);
}

bool LanguageManager::loadLanguage(Language lang)
{
    const QString filename = (lang == Language::English) ? "en_US.json" : "zh_TW.json";
    const QString resourcePath = ":/translations/" + filename;
    const QString filePath = QDir(QCoreApplication::applicationDirPath())
        .filePath("resources/translations/" + filename);

    QFile file(resourcePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        file.setFileName(filePath);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qWarning() << "Failed to open translation file:" << resourcePath
                       << "or" << filePath;
            return false;
        }
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject()) {
        qWarning() << "Invalid translation file format:" << file.fileName();
        return false;
    }

    m_translations = doc.object();
    return true;
}

void LanguageManager::setLanguage(Language lang)
{
    if (m_current == lang) return;

    m_previousTranslations = m_translations;
    if (!loadLanguage(lang)) {
        m_previousTranslations = QJsonObject();
        return;
    }

    m_current = lang;

    // 記住使用者的選擇，下次啟動時直接用這個語言
    QSettings settings;
    settings.setValue("Language", static_cast<int>(lang));

    // 通知所有 UI 更新自己的文字
    retranslateWidgets();
    emit languageChanged(lang);
}

void LanguageManager::retranslateWidgets()
{
    if (m_previousTranslations.isEmpty()) return;

    QHash<QString, QString> pairs;
    collectTranslationPairs(QJsonValue(m_previousTranslations),
                             QJsonValue(m_translations), pairs);
    m_runtimePairs = pairs;
    const auto translatedValues = pairs.values();
    for (const QString &value : translatedValues)
        m_runtimePairs.insert(value, value);
    for (QWidget *widget : QApplication::allWidgets())
        translateWidget(widget, m_runtimePairs);
}

bool LanguageManager::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Show && !m_runtimePairs.isEmpty()) {
        if (auto *widget = qobject_cast<QWidget *>(watched))
            translateWidget(widget, m_runtimePairs);
    }
    return QObject::eventFilter(watched, event);
}

QString LanguageManager::translate(const QString &key) const
{
    // 支援路徑式的 key（例如 "Dashboard.StartServer"），
    // 會逐層在 JSON 物件中查詢，找不到就回傳 key 本身作為 fallback。
    const QStringList parts = key.split('.');
    QJsonValue value = QJsonValue(m_translations);

    for (const QString &part : parts) {
        if (value.isObject())
            value = value.toObject().value(part);
        else
            return key; // 路徑不存在，回傳原 key
    }

    if (value.isString())
        return value.toString();

    return key;
}

QString LanguageManager::languageName(Language lang)
{
    switch (lang) {
    case Language::ChineseTraditional: return "繁體中文 (Traditional Chinese)";
    case Language::English:            return "English";
    }
    return "Unknown";
}
