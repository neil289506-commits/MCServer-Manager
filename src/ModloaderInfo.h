#pragma once
#include <QString>
#include <QStringList>

// 合併版本：前 6 個 enumerator 順序刻意跟舊版 MCModloaderInstaller 的
// ModloaderInfo.h 完全一致，這樣 InstallerWorker.cpp / VersionFetcher.cpp
// 裡對 ModloaderType::Vanilla ~ OptiFine 的 switch/case 完全不用改一行。
// Paper/Purpur/Spigot/Bukkit 是新專案加的，InstallerWorker 不支援這 4 種：
// Paper/Purpur 由 PaperPurpurDownloader 處理（官方直接提供編譯好的 jar）；
// Spigot/Bukkit 由 SpigotBuildToolsRunner 處理（沒有官方預編譯 jar，
// 靠使用者本機執行 BuildTools.jar 現場編譯，見該類別開頭的說明）。
enum class ModloaderType {
    Vanilla, Fabric, Quilt, Forge, NeoForge, OptiFine,   // <- 舊專案原有，順序不可變動
    Paper, Purpur, Spigot, Bukkit,                        // <- 新增
    Unknown
};

enum class InstallTarget {
    Client, Server, Both
};

struct ModloaderVersion {
    QString mcVersion;
    QString loaderVersion;
    QString displayName;
    bool    isStable = true;
};

struct InstallConfig {
    ModloaderType    type;
    ModloaderVersion version;
    InstallTarget    target;
    QString          installDir;
    bool             createProfile = true;
    QString          javaPath;
    bool             useNogui = true;
};

struct ModloaderCapability {
    bool    supportsClient;
    bool    supportsServer;
    QString iconResource;
    QString color;
    QString description;
};

inline QString modloaderName(ModloaderType t) {
    switch (t) {
    case ModloaderType::Vanilla:  return "Vanilla";
    case ModloaderType::Fabric:   return "Fabric";
    case ModloaderType::Quilt:    return "Quilt";
    case ModloaderType::Forge:    return "Forge";
    case ModloaderType::NeoForge: return "NeoForge";
    case ModloaderType::OptiFine: return "OptiFine";
    case ModloaderType::Paper:    return "Paper";
    case ModloaderType::Purpur:   return "Purpur";
    case ModloaderType::Spigot:   return "Spigot";
    case ModloaderType::Bukkit:   return "Bukkit";
    default:                      return "Unknown";
    }
}

inline ModloaderType modloaderFromName(const QString &name) {
    const QString n = name.trimmed().toLower();
    if (n == "vanilla")  return ModloaderType::Vanilla;
    if (n == "fabric")   return ModloaderType::Fabric;
    if (n == "quilt")    return ModloaderType::Quilt;
    if (n == "forge")    return ModloaderType::Forge;
    if (n == "neoforge") return ModloaderType::NeoForge;
    if (n == "optifine") return ModloaderType::OptiFine;
    if (n == "paper")    return ModloaderType::Paper;
    if (n == "purpur")   return ModloaderType::Purpur;
    if (n == "spigot")   return ModloaderType::Spigot;
    if (n == "bukkit")   return ModloaderType::Bukkit;
    return ModloaderType::Unknown;
}

inline ModloaderCapability capabilityOf(ModloaderType t) {
    switch (t) {
    case ModloaderType::Vanilla:  return {false,true, ":/icons/vanilla.png",  "#5B8A3C", "官方 Minecraft 伺服器主程式"};
    case ModloaderType::Fabric:   return {true, true, ":/icons/fabric.png",   "#DBB689", "輕量、現代化的模組載入器"};
    case ModloaderType::Quilt:    return {true, true, ":/icons/quilt.png",    "#9A77CF", "社群驅動的 Fabric 分支"};
    case ModloaderType::Forge:    return {true, true, ":/icons/forge.png",    "#E07433", "經典模組平台"};
    case ModloaderType::NeoForge: return {true, true, ":/icons/neoforge.png", "#F4A623", "Forge 的現代延續"};
    case ModloaderType::OptiFine: return {true, false,":/icons/unknown.png",  "#4FC3F7", "效能與畫面增強（僅限用戶端）"};
    case ModloaderType::Paper:    return {false,true, ":/icons/paper.png",    "#4FC3F7", "高效能外掛伺服器核心"};
    case ModloaderType::Purpur:   return {false,true, ":/icons/purpur.png",   "#8E5FE0", "Paper 分支，更多客製選項"};
    case ModloaderType::Spigot:   return {false,true, ":/icons/spigot.png",   "#F0A500", "外掛伺服器核心（本機用 BuildTools 現場編譯）"};
    case ModloaderType::Bukkit:   return {false,true, ":/icons/bukkit.png",   "#C77B32", "外掛 API 基礎核心（本機用 BuildTools 現場編譯）"};
    default:                      return {false,false,":/icons/unknown.png", "#777777", "未知類型"};
    }
}
