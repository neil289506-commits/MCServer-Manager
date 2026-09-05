#include "JarDetector.h"
#include <QRegularExpression>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFileInfo>

// vcpkg: quazip[qt6] -> find_package(QuaZip-Qt6 REQUIRED)
#include <quazip/quazip.h>
#include <quazip/quazipfile.h>

void JarDetector::setIfEmpty(DetectionResult &r, Field f, const QString &value, const QString &source)
{
    if (value.isEmpty()) return;
    QString *target = nullptr;
    QString  fieldName;
    switch (f) {
    case Field::LoaderType:    target = &r.loaderType;    fieldName = "LoaderType";    break;
    case Field::LoaderVersion: target = &r.loaderVersion; fieldName = "LoaderVersion"; break;
    case Field::GameVersion:   target = &r.gameVersion;   fieldName = "GameVersion";   break;
    }
    if (target->isEmpty()) {
        *target = value;
        r.notes << QStringLiteral("%1 = \"%2\" (來源: %3)").arg(fieldName, value, source);
    }
}

QMap<QString, QString> JarDetector::parseProperties(const QString &text)
{
    QMap<QString, QString> map;
    const auto lines = text.split('\n');
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith('#') || line.startsWith('!')) continue;
        const int idx = line.indexOf('=');
        if (idx < 0) continue;
        map.insert(line.left(idx).trimmed(), line.mid(idx + 1).trimmed());
    }
    return map;
}

QMap<QString, QString> JarDetector::parseManifest(const QString &text)
{
    // MANIFEST.MF 用 "Key: Value"，續行以單一空白開頭代表接續上一行的值。
    QString unfolded;
    const auto rawLines = text.split('\n');
    for (const QString &raw : rawLines) {
        QString line = raw;
        if (line.endsWith('\r')) line.chop(1);
        if (line.startsWith(' ')) {
            unfolded += line.mid(1);
        } else {
            unfolded += '\n';
            unfolded += line;
        }
    }

    QMap<QString, QString> map;
    const auto lines = unfolded.split('\n');
    for (const QString &line : lines) {
        const int idx = line.indexOf(": ");
        if (idx < 0) continue;
        map.insert(line.left(idx).trimmed(), line.mid(idx + 2).trimmed());
    }
    return map;
}

QString JarDetector::findLibVersion(const QString &classPath, const QString &marker)
{
    const QString pattern = QRegularExpression::escape(marker) + R"(/([^/\s]+)/)";
    QRegularExpression re(pattern);
    auto m = re.match(classPath);
    return m.hasMatch() ? m.captured(1) : QString();
}

QString JarDetector::regexField(const QString &text, const QString &key)
{
    const QString pattern = QStringLiteral("\"%1\"\\s*:\\s*\"([^\"]+)\"")
                                 .arg(QRegularExpression::escape(key));
    QRegularExpression re(pattern);
    auto m = re.match(text);
    return m.hasMatch() ? m.captured(1) : QString();
}

QString JarDetector::readZipEntry(const QString &jarPath, const QString &entryName, bool *found)
{
    *found = false;
    QuaZip zip(jarPath);
    if (!zip.open(QuaZip::mdUnzip)) return {};

    if (!zip.setCurrentFile(entryName)) {
        zip.close();
        return {};
    }
    QuaZipFile file(&zip);
    if (!file.open(QIODevice::ReadOnly)) {
        zip.close();
        return {};
    }
    const QByteArray data = file.readAll();
    file.close();
    zip.close();
    *found = true;
    return QString::fromUtf8(data);
}

QStringList JarDetector::listZipEntries(const QString &jarPath)
{
    QuaZip zip(jarPath);
    if (!zip.open(QuaZip::mdUnzip)) return {};
    const QStringList names = zip.getFileNameList();
    zip.close();
    return names;
}

void JarDetector::analyzeFromFilename(const QString &fileName, DetectionResult &result)
{
    const QString name = fileName.toLower();

    // fabric-server-mc.<mc>-loader.<loader>-launcher.<launcher>.jar
    {
        QRegularExpression re(R"(fabric-server-mc\.([\w.\-]+)-loader\.([\w.\-]+))");
        auto m = re.match(name);
        if (m.hasMatch()) {
            setIfEmpty(result, Field::LoaderType, "Fabric", "檔名樣式");
            setIfEmpty(result, Field::GameVersion, m.captured(1), "檔名樣式");
            setIfEmpty(result, Field::LoaderVersion, m.captured(2), "檔名樣式");
        }
    }
    // forge-<mc>-<forgeversion>-installer.jar / -universal.jar / -server.jar
    {
        QRegularExpression re(R"(^forge-([\w.\-]+?)-([\d][\w.]*)-(installer|universal|server))");
        auto m = re.match(name);
        if (m.hasMatch()) {
            setIfEmpty(result, Field::LoaderType, "Forge", "檔名樣式");
            setIfEmpty(result, Field::GameVersion, m.captured(1), "檔名樣式");
            setIfEmpty(result, Field::LoaderVersion, m.captured(2), "檔名樣式");
        }
    }
    // neoforge-<version>-installer.jar（版本內已含 MC 版本，如 20.4.237）
    {
        QRegularExpression re(R"(^neoforge-([\d][\w.]*)-(installer|server))");
        auto m = re.match(name);
        if (m.hasMatch()) {
            setIfEmpty(result, Field::LoaderType, "NeoForge", "檔名樣式");
            setIfEmpty(result, Field::LoaderVersion, m.captured(1), "檔名樣式");
        }
    }
    // paper-<mc>-<build>.jar / purpur-<mc>-<build>.jar
    {
        QRegularExpression re(R"(^(paper|purpur)-([\w.\-]+)-(\d+)\.jar$)");
        auto m = re.match(name);
        if (m.hasMatch()) {
            const QString loader = (m.captured(1) == "paper") ? "Paper" : "Purpur";
            setIfEmpty(result, Field::LoaderType, loader, "檔名樣式");
            setIfEmpty(result, Field::GameVersion, m.captured(2), "檔名樣式");
            setIfEmpty(result, Field::LoaderVersion, m.captured(3), "檔名樣式");
        }
    }
    // spigot-<mc>.jar
    {
        QRegularExpression re(R"(^spigot-([\w.\-]+)\.jar$)");
        auto m = re.match(name);
        if (m.hasMatch()) {
            setIfEmpty(result, Field::LoaderType, "Spigot", "檔名樣式");
            setIfEmpty(result, Field::GameVersion, m.captured(1), "檔名樣式");
        }
    }
    // quilt-server-launch.jar 檔名不含版本，略過。

    // minecraft_server.<mc>.jar（舊式 Vanilla 命名）
    {
        QRegularExpression re(R"(minecraft_server\.([\w.\-]+)\.jar)");
        auto m = re.match(name);
        if (m.hasMatch()) {
            setIfEmpty(result, Field::LoaderType, "Vanilla", "檔名樣式");
            setIfEmpty(result, Field::GameVersion, m.captured(1), "檔名樣式");
        }
    }
}

DetectionResult JarDetector::analyze(const QString &jarFilePath)
{
    DetectionResult result;

    QuaZip probe(jarFilePath);
    if (!probe.open(QuaZip::mdUnzip)) {
        result.notes << QStringLiteral("不是有效的 .jar/.zip 檔案，或無法開啟：%1").arg(jarFilePath);
        return result;
    }
    probe.close();

    const QStringList names = listZipEntries(jarFilePath);
    bool found = false;

    // ---- 1. install.properties -> Fabric/Quilt 備援訊號 ----
    // 注意：真正的 fabric-server-launch.jar 不含此檔（已對照 FabricMC/fabric-installer
    // 原始碼確認），保留給第三方打包工具可能附加的情況；正式判斷來源見第 5 步。
    {
        const QString text = readZipEntry(jarFilePath, "install.properties", &found);
        if (found) {
            const auto props = parseProperties(text);
            const bool isQuilt = names.contains(QRegularExpression("^org/quiltmc/.*"));
            setIfEmpty(result, Field::LoaderType, isQuilt ? "Quilt" : "Fabric", "install.properties");

            QString loaderVer = props.value("fabric-loader-version");
            if (loaderVer.isEmpty()) loaderVer = props.value("loader-version");
            if (!loaderVer.isEmpty())
                setIfEmpty(result, Field::LoaderVersion, loaderVer, "install.properties");

            if (props.contains("game-version"))
                setIfEmpty(result, Field::GameVersion, props.value("game-version"), "install.properties");
        }
    }

    // ---- 2. version.json -> Vanilla / 多數現代伺服器 jar ----
    {
        const QString text = readZipEntry(jarFilePath, "version.json", &found);
        if (found) {
            QJsonParseError err;
            const auto doc = QJsonDocument::fromJson(text.toUtf8(), &err);
            if (err.error == QJsonParseError::NoError && doc.isObject() && doc.object().contains("id")) {
                setIfEmpty(result, Field::GameVersion, doc.object().value("id").toString(), "version.json");
            } else {
                const QString id = regexField(text, "id");
                if (!id.isEmpty())
                    setIfEmpty(result, Field::GameVersion, id, "version.json（regex 備援）");
            }
        }
    }

    // ---- 3. patch.properties（僅存在性）-> Paperclip (Paper/Purpur) ----
    // 已對照 PaperMC/Paperclip 原始碼確認：現代版本此檔只存放以 TAB 分隔的
    // patch hash，沒有明文版本欄位；此處只用「存在與否」判斷是不是 Paperclip，
    // 實際版本/build 號留給 analyzeFromFilename() 從檔名取得。
    {
        readZipEntry(jarFilePath, "patch.properties", &found);
        if (found) {
            setIfEmpty(result, Field::LoaderType, "Paper", "patch.properties（存在性）");
        }
    }

    // ---- 4. install_profile.json -> Forge / NeoForge 安裝器 jar ----
    {
        const QString text = readZipEntry(jarFilePath, "install_profile.json", &found);
        if (found) {
            const bool isNeo = names.contains(QRegularExpression(".*neoforge.*", QRegularExpression::CaseInsensitiveOption))
                             || names.contains(QRegularExpression(".*neoforged.*", QRegularExpression::CaseInsensitiveOption));
            setIfEmpty(result, Field::LoaderType, isNeo ? "NeoForge" : "Forge", "install_profile.json");

            const QString mc = regexField(text, "minecraft");
            if (!mc.isEmpty())
                setIfEmpty(result, Field::GameVersion, mc, "install_profile.json");

            // "version" 欄位通常形如 "1.20.1-forge-47.2.0"
            const QString v = regexField(text, "version");
            if (!v.isEmpty()) {
                const int lastDash = v.lastIndexOf('-');
                const QString loaderVer = (lastDash >= 0) ? v.mid(lastDash + 1) : v;
                setIfEmpty(result, Field::LoaderVersion, loaderVer, "install_profile.json");
            }
        }
    }

    // ---- 5. META-INF/MANIFEST.MF -> Main-Class / Class-Path（最可靠來源）----
    {
        const QString text = readZipEntry(jarFilePath, "META-INF/MANIFEST.MF", &found);
        if (found) {
            const auto props = parseManifest(text);
            const QString mainClass = props.value("Main-Class");

            if (mainClass.contains("paperclip") || mainClass.contains("io.papermc"))
                setIfEmpty(result, Field::LoaderType, "Paper", "MANIFEST.MF Main-Class");
            else if (mainClass.contains("fabricmc"))
                setIfEmpty(result, Field::LoaderType, "Fabric", "MANIFEST.MF Main-Class");
            else if (mainClass.contains("quiltmc"))
                setIfEmpty(result, Field::LoaderType, "Quilt", "MANIFEST.MF Main-Class");
            else if (mainClass.contains("minecraftforge"))
                setIfEmpty(result, Field::LoaderType, "Forge", "MANIFEST.MF Main-Class");
            else if (mainClass.contains("neoforge") || mainClass.contains("neoforged"))
                setIfEmpty(result, Field::LoaderType, "NeoForge", "MANIFEST.MF Main-Class");
            else if (mainClass == "net.minecraft.server.Main" || mainClass == "net.minecraft.bundler.Main")
                setIfEmpty(result, Field::LoaderType, "Vanilla", "MANIFEST.MF Main-Class");

            if (props.contains("Implementation-Version"))
                setIfEmpty(result, Field::LoaderVersion, props.value("Implementation-Version"),
                           "MANIFEST.MF Implementation-Version");

            // Class-Path：真正的 fabric-server-launch.jar（及類似的「薄」launcher jar）
            // 把 loader/game 版本存在這裡，格式為 maven 風格相對路徑，例如：
            // "libraries/net/fabricmc/fabric-loader/0.15.11/fabric-loader-0.15.11.jar
            //  libraries/net/fabricmc/intermediary/1.20.4/intermediary-1.20.4.jar ..."
            // 已對照 FabricMC/fabric-installer 的 ServerInstaller.java 原始碼確認。
            if (props.contains("Class-Path")) {
                const QString cp = props.value("Class-Path");

                QString v = findLibVersion(cp, "net/fabricmc/fabric-loader");
                if (!v.isEmpty()) {
                    setIfEmpty(result, Field::LoaderType, "Fabric", "MANIFEST.MF Class-Path (fabric-loader)");
                    setIfEmpty(result, Field::LoaderVersion, v, "MANIFEST.MF Class-Path (fabric-loader)");
                }
                v = findLibVersion(cp, "net/fabricmc/intermediary");
                if (!v.isEmpty())
                    setIfEmpty(result, Field::GameVersion, v, "MANIFEST.MF Class-Path (intermediary)");

                v = findLibVersion(cp, "org/quiltmc/quilt-loader");
                if (!v.isEmpty()) {
                    setIfEmpty(result, Field::LoaderType, "Quilt", "MANIFEST.MF Class-Path (quilt-loader)");
                    setIfEmpty(result, Field::LoaderVersion, v, "MANIFEST.MF Class-Path (quilt-loader)");
                }
                v = findLibVersion(cp, "org/quiltmc/hashed");
                if (!v.isEmpty())
                    setIfEmpty(result, Field::GameVersion, v, "MANIFEST.MF Class-Path (hashed)");

                v = findLibVersion(cp, "net/minecraftforge/forge");
                if (!v.isEmpty()) {
                    setIfEmpty(result, Field::LoaderType, "Forge", "MANIFEST.MF Class-Path (forge)");
                    // Forge 的 library 資料夾名為 "<mcVersion>-<forgeVersion>"
                    const int dash = v.indexOf('-');
                    if (dash >= 0) {
                        setIfEmpty(result, Field::GameVersion, v.left(dash), "MANIFEST.MF Class-Path (forge)");
                        setIfEmpty(result, Field::LoaderVersion, v.mid(dash + 1), "MANIFEST.MF Class-Path (forge)");
                    } else {
                        setIfEmpty(result, Field::LoaderVersion, v, "MANIFEST.MF Class-Path (forge)");
                    }
                }
                v = findLibVersion(cp, "net/neoforged/neoforge");
                if (!v.isEmpty()) {
                    setIfEmpty(result, Field::LoaderType, "NeoForge", "MANIFEST.MF Class-Path (neoforge)");
                    setIfEmpty(result, Field::LoaderVersion, v, "MANIFEST.MF Class-Path (neoforge)");
                }
            }
        }
    }

    // ---- 6. 內含 class 路徑前綴 -> 最後手段判斷 loader type ----
    if (result.loaderType.isEmpty()) {
        auto has = [&](const QString &prefix) {
            for (const QString &n : names) if (n.startsWith(prefix)) return true;
            return false;
        };
        if (has("org/quiltmc/loader/"))
            setIfEmpty(result, Field::LoaderType, "Quilt", "內含類別路徑");
        else if (has("net/fabricmc/loader/"))
            setIfEmpty(result, Field::LoaderType, "Fabric", "內含類別路徑");
        else if (has("net/neoforged/"))
            setIfEmpty(result, Field::LoaderType, "NeoForge", "內含類別路徑");
        else if (has("net/minecraftforge/"))
            setIfEmpty(result, Field::LoaderType, "Forge", "內含類別路徑");
        else if (has("io/papermc/paper/") || has("com/destroystokyo/paper/"))
            setIfEmpty(result, Field::LoaderType, "Paper", "內含類別路徑");
        else if (has("org/spigotmc/"))
            setIfEmpty(result, Field::LoaderType, "Spigot", "內含類別路徑");
        else if (has("org/bukkit/"))
            setIfEmpty(result, Field::LoaderType, "Bukkit", "內含類別路徑");
        else if (has("net/minecraft/server/") || has("net/minecraft/world/"))
            setIfEmpty(result, Field::LoaderType, "Vanilla", "內含類別路徑");
    }

    // ---- 7. 檔名樣式補齊缺漏欄位 ----
    analyzeFromFilename(QFileInfo(jarFilePath).fileName(), result);

    if (result.loaderType.isEmpty()) {
        result.notes << QStringLiteral(
            "無法從 jar 內容判斷載入器類型。1.17+ 的 Forge/NeoForge 安裝完成後"
            "不會產生單一 fat server jar（而是 run.bat/run.sh + libraries/ 資料夾），"
            "若手上是這種情況，請改指向「安裝器 jar」"
            "（forge-<mc>-<版本>-installer.jar / neoforge-<版本>-installer.jar）。");
    }
    if (result.gameVersion.isEmpty()) {
        result.notes << QStringLiteral("無法從 jar 內容判斷遊戲版本。");
    }
    if (result.loaderVersion.isEmpty()) {
        if (result.loaderType == "Vanilla") {
            result.loaderVersion = QStringLiteral("N/A（Vanilla 無模組載入器版本）");
        } else {
            result.notes << QStringLiteral("無法從 jar 內容判斷載入器版本。");
        }
    }

    return result;
}
