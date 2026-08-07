#include "PropertiesFile.h"
#include <QFile>
#include <QTextStream>

bool PropertiesFile::load(const QString &filePath)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;

    m_entries.clear();
    m_keyIndex.clear();

    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    while (!in.atEnd()) {
        const QString line = in.readLine();
        const QString trimmed = line.trimmed();

        Entry e;
        if (trimmed.isEmpty() || trimmed.startsWith('#')) {
            e.rawLine = line; // 保留原樣，含縮排
        } else {
            const int idx = trimmed.indexOf('=');
            if (idx < 0) {
                e.rawLine = line; // 不是合法 key=value，當作原樣行保留，避免資料流失
            } else {
                e.key   = trimmed.left(idx).trimmed();
                e.value = trimmed.mid(idx + 1); // Minecraft properties 值允許前導/尾隨空白，不 trim
                m_keyIndex.insert(e.key, m_entries.size());
            }
        }
        m_entries.push_back(e);
    }
    return true;
}

bool PropertiesFile::save(const QString &filePath) const
{
    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;

    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    for (const Entry &e : m_entries) {
        if (e.isComment()) {
            out << e.rawLine << '\n';
        } else {
            out << e.key << '=' << e.value << '\n';
        }
    }
    return true;
}

QString PropertiesFile::value(const QString &key, const QString &defaultValue) const
{
    const auto it = m_keyIndex.constFind(key);
    if (it == m_keyIndex.constEnd()) return defaultValue;
    return m_entries.at(it.value()).value;
}

void PropertiesFile::setValue(const QString &key, const QString &value)
{
    const auto it = m_keyIndex.constFind(key);
    if (it != m_keyIndex.constEnd()) {
        m_entries[it.value()].value = value;
        return;
    }
    Entry e;
    e.key = key;
    e.value = value;
    m_keyIndex.insert(key, m_entries.size());
    m_entries.push_back(e);
}

void PropertiesFile::removeKey(const QString &key)
{
    const auto it = m_keyIndex.constFind(key);
    if (it == m_keyIndex.constEnd()) return;
    const int idx = it.value();
    m_entries.remove(idx);
    m_keyIndex.clear();
    for (int i = 0; i < m_entries.size(); ++i) {
        if (!m_entries[i].isComment())
            m_keyIndex.insert(m_entries[i].key, i);
    }
}

int PropertiesFile::intValue(const QString &key, int defaultValue) const
{
    bool ok = false;
    const int v = value(key).toInt(&ok);
    return ok ? v : defaultValue;
}

bool PropertiesFile::boolValue(const QString &key, bool defaultValue) const
{
    const QString v = value(key).trimmed().toLower();
    if (v == "true") return true;
    if (v == "false") return false;
    return defaultValue;
}
