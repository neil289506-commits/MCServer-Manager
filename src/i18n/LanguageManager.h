#pragma once
#include <QString>
#include <QMap>
#include <QHash>
#include <QJsonObject>

// 全域翻譯管理：在執行時切換中文／英文，所有 UI 控制項的文字
// 都從這裡查詢，不是硬編碼在 .cpp 檔裡。語言設定儲存在 settings，
// 重啟程式會記住使用者的選擇。
class LanguageManager : public QObject
{
    Q_OBJECT
public:
    enum class Language {
        ChineseTraditional = 0,  // 繁體中文
        English = 1,
    };

    static LanguageManager &instance();

    // 載入指定語言的翻譯檔（resources/translations/zh_TW.json 或 en_US.json），
    // 如果載入失敗則當作「還沒選語言」的狀態，此時 translate() 會回傳
    // 英文字串（作為 fallback）。
    bool loadLanguage(Language lang);

    // 切換語言並重新載入 UI——發送 languageChanged signal，
    // 各個 UI 元件連接到這個 signal 就能自動更新文字。
    void setLanguage(Language lang);

    Language currentLanguage() const { return m_current; }

    // 查詢翻譯：key 通常是英文（例如 "Dashboard.StartServer"），
    // 回傳該 key 對應的當前語言文字，或找不到時回傳 key 本身當作保底。
    QString translate(const QString &key) const;

    // 將目前已存在的 Qt 控制項文字從舊語言同步到新語言。
    void retranslateWidgets();

    // 語言名稱（用於下拉選單）
    static QString languageName(Language lang);

signals:
    // UI 各個地方都可以連接到這個 signal，刷新自己的文字
    void languageChanged(Language newLanguage);

private:
    bool eventFilter(QObject *watched, QEvent *event) override;

    LanguageManager();
    Q_DISABLE_COPY_MOVE(LanguageManager)

    QJsonObject m_translations;
    QJsonObject m_previousTranslations;
    QHash<QString, QString> m_runtimePairs;
    Language m_current = Language::ChineseTraditional;
};

// 簡寫宏，比起每次都 LanguageManager::instance().translate() 方便些
#define TR(key) LanguageManager::instance().translate(key)
