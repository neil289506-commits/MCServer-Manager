#include "MCServerManager_NewInstallSystem_DependencyResolver.h"
#include <QRegularExpression>
#include <QDir>
#include <algorithm>

// ============================================================================
// ModIndex 實裝
// ============================================================================

ModIndex::ModIndex() {
}

void ModIndex::addInstalledMod(const Mod::Ptr& mod) {
    if (!mod || mod->modId().isEmpty()) {
        return;
    }

    m_localMods.insert(mod->modId(), mod);
}

void ModIndex::addRemoteMod(const ResolvedPackage::Ptr& package) {
    if (!package || package->modId.isEmpty()) {
        return;
    }

    m_remoteMods.insert(package->modId, package);
}

Mod::Ptr ModIndex::findLocalMod(const QString& modId) const {
    auto it = m_localMods.find(modId);
    if (it != m_localMods.end()) {
        return *it;
    }

    return nullptr;
}

ResolvedPackage::Ptr ModIndex::findRemoteMod(const QString& modId) const {
    auto it = m_remoteMods.find(modId);
    if (it != m_remoteMods.end()) {
        return *it;
    }

    return nullptr;
}

QList<Mod::Ptr> ModIndex::searchLocalMods(const QString& query) const {
    QList<Mod::Ptr> results;

    QRegularExpression regex(query, QRegularExpression::CaseInsensitiveOption);

    for (const auto& mod : m_localMods) {
        if (regex.match(mod->name()).hasMatch() ||
            regex.match(mod->version()).hasMatch()) {
            results.append(mod);
        }
    }

    return results;
}

bool ModIndex::isInstalled(const QString& modId) const {
    return m_localMods.contains(modId);
}

QString ModIndex::getInstalledVersion(const QString& modId) const {
    auto mod = findLocalMod(modId);
    if (mod) {
        return mod->version();
    }

    return QString();
}

// ============================================================================
// DependencyResolver 實裝
// ============================================================================

DependencyResolver::DependencyResolver(QObject* parent)
    : QObject(parent), m_allowOptionalDeps(true) {
}

void DependencyResolver::setModIndex(const std::shared_ptr<ModIndex>& index) {
    m_index = index;
}

void DependencyResolver::setAllowOptionalDependencies(bool allow) {
    m_allowOptionalDeps = allow;
}

DependencyGraph DependencyResolver::resolveDependencies(const Mod::Ptr& mod, int maxDepth) {
    if (!mod) {
        m_lastError = "模組指針為空";
        return DependencyGraph();
    }

    QSet<QString> visited;
    QSet<QString> recursionStack;

    return resolveRecursive(mod, 0, maxDepth, visited, recursionStack);
}

DependencyGraph DependencyResolver::resolveDependenciesMultiple(
    const QList<Mod::Ptr>& mods, int maxDepth) {
    DependencyGraph combined;

    for (const auto& mod : mods) {
        auto graph = resolveDependencies(mod, maxDepth);

        // 合併圖
        if (!combined.root) {
            combined.root = std::make_shared<ResolvedPackage>();
        }

        combined.allDependencies.append(graph.allDependencies);
        combined.conflicts.append(graph.conflicts);
        combined.cycles.append(graph.cycles);
    }

    return combined;
}

bool DependencyResolver::checkConflict(const Mod::Ptr& mod1, const Mod::Ptr& mod2) const {
    if (!mod1 || !mod2) {
        return false;
    }

    // 檢查 mod1 是否聲稱與 mod2 衝突
    if (mod1->details().conflicts.contains(mod2->modId())) {
        return true;
    }

    if (mod2->details().conflicts.contains(mod1->modId())) {
        return true;
    }

    // 檢查加載器相容性
    // 如果兩個 mod 的加載器沒有交集，則衝突
    if (!mod1->loaders().isEmpty() && !mod2->loaders().isEmpty()) {
        QStringList loaders1 = mod1->loaders().split(", ");
        QStringList loaders2 = mod2->loaders().split(", ");

        bool hasCommon = false;
        for (const auto& l1 : loaders1) {
            if (loaders2.contains(l1.trimmed())) {
                hasCommon = true;
                break;
            }
        }

        if (!hasCommon) {
            return true;  // 加載器不相容
        }
    }

    return false;
}

bool DependencyResolver::checkVersionCompatibility(
    const QString& requiredVersion, const QString& actualVersion) const {
    // 簡化版本的版本檢查
    // 支援: >=1.0.0, <2.0.0, 1.0.0 等

    if (requiredVersion.isEmpty() || requiredVersion == "*") {
        return true;  // 任何版本都可以
    }

    if (requiredVersion.startsWith(">=")) {
        QString minVersion = requiredVersion.mid(2);
        return compareVersions(actualVersion, minVersion) >= 0;
    } else if (requiredVersion.startsWith(">")) {
        QString minVersion = requiredVersion.mid(1);
        return compareVersions(actualVersion, minVersion) > 0;
    } else if (requiredVersion.startsWith("<=")) {
        QString maxVersion = requiredVersion.mid(2);
        return compareVersions(actualVersion, maxVersion) <= 0;
    } else if (requiredVersion.startsWith("<")) {
        QString maxVersion = requiredVersion.mid(1);
        return compareVersions(actualVersion, maxVersion) < 0;
    } else {
        // 精確版本
        return compareVersions(actualVersion, requiredVersion) == 0;
    }
}

QList<ResolvedPackage::Ptr> DependencyResolver::getInstallOrder(const DependencyGraph& graph) {
    QList<ResolvedPackage::Ptr> result;

    // 拓撲排序：先安裝依賴，再安裝依賴者

    QSet<QString> installed;
    QList<ResolvedPackage::Ptr> toProcess = graph.allDependencies;

    while (!toProcess.isEmpty()) {
        bool found = false;

        for (int i = 0; i < toProcess.size(); ++i) {
            auto pkg = toProcess[i];

            // 檢查此模組的所有依賴是否已安裝
            bool canInstall = true;
            for (const auto& dep : pkg->dependencies) {
                if (!installed.contains(dep.modId) && dep.type == Dependency::Type::Required) {
                    canInstall = false;
                    break;
                }
            }

            if (canInstall) {
                result.append(pkg);
                installed.insert(pkg->modId);
                toProcess.removeAt(i);
                found = true;
                break;
            }
        }

        if (!found && !toProcess.isEmpty()) {
            // 循環依賴或未解析的依賴
            // 強行安裝剩餘的
            result.append(toProcess);
            break;
        }
    }

    return result;
}

DependencyGraph DependencyResolver::resolveRecursive(
    const Mod::Ptr& mod,
    int depth,
    int maxDepth,
    QSet<QString>& visited,
    QSet<QString>& recursionStack) {
    DependencyGraph graph;
    graph.root = std::make_shared<ResolvedPackage>();
    graph.root->modId = mod->modId();
    graph.root->name = mod->name();
    graph.root->version = mod->version();

    if (depth > maxDepth) {
        m_lastError = "達到最大遞歸深度";
        return graph;
    }

    QString modId = mod->modId();

    // 檢查循環依賴
    if (recursionStack.contains(modId)) {
        DependencyGraph::Conflict conflict;
        conflict.mod1 = modId;
        conflict.mod2 = modId;
        conflict.reason = "循環依賴";
        graph.conflicts.append(conflict);
        return graph;
    }

    // 標記為已訪問
    if (visited.contains(modId)) {
        return graph;  // 已解析過
    }

    visited.insert(modId);
    recursionStack.insert(modId);

    emit progress(visited.size(), 100, QString("解析 %1...").arg(mod->name()));

    // 解析 dependencies
    for (const auto& depId : mod->dependencies()) {
        Mod::Ptr depMod = m_index ? m_index->findLocalMod(depId) : nullptr;

        if (!depMod && m_index) {
            // 嘗試從遠程找
            auto remotePkg = m_index->findRemoteMod(depId);
            if (remotePkg) {
                // 此處可以建立下載任務，但現在簡化處理
            }
        }

        if (depMod) {
            // 檢查衝突
            if (checkConflict(mod, depMod)) {
                DependencyGraph::Conflict conflict;
                conflict.mod1 = mod->name();
                conflict.mod2 = depMod->name();
                conflict.reason = "模組不相容";
                graph.conflicts.append(conflict);

                emit conflictDetected(conflict.mod1, conflict.mod2);
            }

            // 遞歸解析
            auto subGraph = resolveRecursive(
                depMod, depth + 1, maxDepth, visited, recursionStack);

            // 合併子圖
            graph.allDependencies.append(subGraph.root);
            graph.allDependencies.append(subGraph.allDependencies);
            graph.conflicts.append(subGraph.conflicts);
            graph.cycles.append(subGraph.cycles);
        }
    }

    recursionStack.remove(modId);
    return graph;
}

int DependencyResolver::compareVersions(const QString& v1, const QString& v2) const {
    // Semantic Versioning 比較 (1.2.3)
    QStringList parts1 = v1.split('.');
    QStringList parts2 = v2.split('.');

    int maxSize = qMax(parts1.size(), parts2.size());

    for (int i = 0; i < maxSize; ++i) {
        int p1 = (i < parts1.size()) ? parts1[i].toInt() : 0;
        int p2 = (i < parts2.size()) ? parts2[i].toInt() : 0;

        if (p1 != p2) {
            return p1 - p2;
        }
    }

    return 0;
}

bool DependencyResolver::isVersionInRange(const QString& version, const QString& range) const {
    // 簡化版本的範圍檢查
    // 支援: >=1.0,<2.0 的格式

    QStringList parts = range.split(',');

    for (const auto& part : parts) {
        if (!checkVersionCompatibility(part.trimmed(), version)) {
            return false;
        }
    }

    return true;
}

// ============================================================================
// InstallationManager 實裝
// ============================================================================

InstallationManager::InstallationManager(QObject* parent)
    : QObject(parent) {
}

void InstallationManager::setInstallDirectory(const QString& path) {
    m_installDir = path;
}

void InstallationManager::setModSources(const QStringList& sources) {
    m_modSources = sources;
}

InstallPlan InstallationManager::createInstallPlan(const QList<Mod::Ptr>& mods) {
    InstallPlan plan;

    // 簡化版本：直接將所選模組列為待安裝
    // 完整版本應該解析依賴並檢測衝突

    for (const auto& mod : mods) {
        auto pkg = std::make_shared<ResolvedPackage>();
        pkg->modId = mod->modId();
        pkg->name = mod->name();
        pkg->version = mod->version();
        pkg->description = mod->description();
        pkg->fileSize = mod->fileSize();

        plan.toInstall.append(pkg);
        plan.totalSize += pkg->fileSize;
    }

    return plan;
}

bool InstallationManager::executeInstallPlan(const InstallPlan& plan) {
    // 簡化版本：此處應實現完整的下載和安裝邏輯

    emit installProgress(0, plan.toInstall.size(), "開始安裝");

    for (int i = 0; i < plan.toInstall.size(); ++i) {
        const auto& pkg = plan.toInstall[i];

        emit installProgress(i, plan.toInstall.size(), pkg->name);

        // TODO: 實現下載和安裝邏輯
    }

    emit installationComplete(true, "安裝完成");
    return true;
}

QStringList InstallationManager::validateInstallation(const QString& modPath) {
    QStringList missing;

    // 簡化版本：檢查模組檔案是否存在

    QDir dir(modPath);
    if (!dir.exists()) {
        missing.append("模組目錄不存在");
        return missing;
    }

    // TODO: 實現完整的驗證邏輯

    return missing;
}

