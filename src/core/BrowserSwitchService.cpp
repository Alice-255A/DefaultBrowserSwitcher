#include "BrowserSwitchService.h"
#include "CommandBuilder.h"
#include "ShortcutParser.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QUuid>
#include <algorithm>

#include <windows.h>

namespace {

int keyDepth(const QString &relativeKey)
{
    return relativeKey.count(QLatin1Char('\\'));
}

QStringList sortKeysDeepestFirst(QStringList keys)
{
    std::sort(keys.begin(), keys.end(), [](const QString &a, const QString &b) {
        const int da = keyDepth(a);
        const int db = keyDepth(b);
        if (da != db) {
            return da > db;
        }
        return a.compare(b, Qt::CaseInsensitive) > 0;
    });
    return keys;
}

QList<ProgIdInfo> deduplicateProgIds(const QList<ProgIdInfo> &protocols)
{
    QList<ProgIdInfo> unique;
    QSet<QString> seen;
    for (const ProgIdInfo &info : protocols) {
        const QString key = info.progId.toLower();
        if (!seen.contains(key)) {
            seen.insert(key);
            unique.append(info);
        }
    }
    return unique;
}

QString generateId(const QString &prefix)
{
    return prefix + QUuid::createUuid().toString(QUuid::Id128).left(12);
}

QString sanitizeFileStem(const QString &raw)
{
    QString s = raw.trimmed();
    static const QRegularExpression badChars(QStringLiteral(R"([\\/:*?"<>|\x00-\x1F])"));
    s.replace(badChars, QStringLiteral("_"));
    s = s.trimmed();
    while (s.endsWith(QLatin1Char('.')) || s.endsWith(QLatin1Char(' '))) {
        s.chop(1);
    }
    if (s.isEmpty()) {
        s = QStringLiteral("browser");
    }
    if (s.size() > 36) {
        s = s.left(36).trimmed();
    }
    return s;
}

QString generateUniqueLnkFileName(const QString &baseName)
{
    const QString stem = sanitizeFileStem(baseName);
    const QString suffix = QUuid::createUuid().toString(QUuid::Id128).left(8);
    return QStringLiteral("%1_%2.lnk").arg(stem, suffix);
}

bool rawFileExists(const QString &path)
{
    const DWORD attrs = GetFileAttributesW(QDir::toNativeSeparators(path).toStdWString().c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool copyRawFile(const QString &srcPath, const QString &dstPath)
{
    const std::wstring wSrc = QDir::toNativeSeparators(srcPath).toStdWString();
    const std::wstring wDst = QDir::toNativeSeparators(dstPath).toStdWString();
    return CopyFileW(wSrc.c_str(), wDst.c_str(), FALSE) != 0;
}

bool deleteRawFile(const QString &path)
{
    const std::wstring wPath = QDir::toNativeSeparators(path).toStdWString();
    return DeleteFileW(wPath.c_str()) != 0;
}

} // namespace

BrowserSwitchService::BrowserSwitchService(IRegistryBackend *registry, StateStore *store)
    : m_registry(registry)
    , m_store(store)
{
}

QString BrowserSwitchService::resolveTargetGroupId(const AppConfig &config, const QString &requestedGroupId) const
{
    for (const ShortcutGroup &g : config.groups) {
        if (g.id == requestedGroupId) {
            return g.id;
        }
    }
    return defaultGroupId();
}

CatalogLoadResult BrowserSwitchService::loadCatalogShortcuts(const AppConfig &config) const
{
    CatalogLoadResult result;
    if (!m_store) {
        return result;
    }

    QHash<QString, QString> groupNames;
    for (const ShortcutGroup &g : config.groups) {
        groupNames.insert(g.id, g.name);
    }

    const QDir shortcutsDir(m_store->shortcutsDirPath());
    for (const CatalogItem &item : config.shortcuts) {
        const QString fullPath = QDir::toNativeSeparators(shortcutsDir.filePath(item.lnkFileName));
        ShortcutEntry entry = ShortcutParser::parseShortcut(fullPath);

        entry.id = item.id;
        entry.groupId = groupNames.contains(item.groupId) ? item.groupId : defaultGroupId();
        entry.groupName = groupNames.value(entry.groupId, QCoreApplication::translate("Core", "Default Group"));
        entry.customName = item.customName;
        entry.displayName = item.customName.isEmpty() ? entry.displayName : item.customName;
        entry.note = item.note;
        entry.lnkFileName = item.lnkFileName;

        if (!entry.valid) {
            ++result.invalidCount;
        }
        result.shortcuts.append(entry);
    }

    return result;
}

EffectiveStatus BrowserSwitchService::queryStatus(const QList<ShortcutEntry> &knownShortcuts) const
{
    EffectiveStatus status;
    if (!m_registry || !m_store) {
        status.errorMessage = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return status;
    }

    const QStringList protos = { QStringLiteral("http"), QStringLiteral("https") };
    for (const QString &proto : protos) {
        ProgIdInfo info;
        info.protocol = proto;
        QString err;
        if (!m_registry->readDefaultUrlProgId(proto, &info.progId, &info.source, &err)) {
            status.errorMessage = err;
            return status;
        }

        const QString relativeKey = QStringLiteral(R"(Software\Classes\%1\shell\open\command)").arg(info.progId);
        info.effectiveCommand = m_registry->readEffectiveCommand(info.progId);
        info.hkcuCommand = m_registry->readHkcuDefaultValue(relativeKey);
        info.hklmCommand = m_registry->readHklmCommand(info.progId);
        info.hasDelegateExecute = m_registry->readDelegateExecute(info.progId, &info.delegateExecuteValue);
        info.isAppX = info.progId.startsWith(QStringLiteral("AppX"), Qt::CaseInsensitive);

        if (info.isAppX && !status.hasBlockingHandler) {
            status.hasBlockingHandler = true;
            status.blockingReason = QCoreApplication::translate("Core",
                "Current default handler for %1 is a Store AppX protocol (%2), which does not support user-level command redirection. "
                "Please set any desktop browser (Chrome/Edge/Firefox) as default in Windows Settings first.")
                .arg(proto, info.progId);
        } else if (info.hasDelegateExecute && !status.hasBlockingHandler) {
            status.hasBlockingHandler = true;
            status.blockingReason = QCoreApplication::translate("Core",
                "Current default handler for %1 (%2) uses DelegateExecute (%3), which may bypass shell\\open\\command. "
                "Please switch your default browser to desktop Chrome/Edge/Firefox in Windows Settings.")
                .arg(proto, info.progId, info.delegateExecuteValue);
        }

        if (status.primaryEffectiveCommand.isEmpty() && !info.effectiveCommand.isEmpty()) {
            status.primaryEffectiveCommand = info.effectiveCommand;
        }

        status.protocols.append(info);
    }

    QString stateErr;
    if (!m_store->loadState(&status.state, &stateErr)) {
        status.errorMessage = stateErr;
        return status;
    }

    if (status.state.present && !status.state.overrides.isEmpty()) {
        for (const OverrideEntry &entry : status.state.overrides) {
            const RegistryValueInfo cur = m_registry->readHkcuDefaultValue(entry.relativeKey);
            if (!cur.keyExists || !cur.valueExists || cur.value != entry.generatedCommand) {
                status.stateTampered = true;
                break;
            }
        }
    } else {
        for (const ProgIdInfo &info : status.protocols) {
            if (info.hkcuCommand.valueExists && !info.hklmCommand.isEmpty()
                && !CommandBuilder::commandsEquivalent(info.hkcuCommand.value, info.hklmCommand)) {
                status.hasUnmanagedHkcuOverride = true;
                break;
            }
        }
    }

    if (!status.primaryEffectiveCommand.isEmpty()) {
        for (const ShortcutEntry &sc : knownShortcuts) {
            if (!sc.valid) {
                continue;
            }
            if (CommandBuilder::commandsEquivalent(status.primaryEffectiveCommand, sc.generatedCommand)) {
                status.matchedShortcutId = sc.id;
                status.matchedShortcutPath = sc.lnkPath;
                status.matchedShortcutName = sc.displayName;
                break;
            }
        }
    }

    status.ok = true;
    return status;
}

OperationResult BrowserSwitchService::createGroup(AppConfig *config,
                                                  const QString &name,
                                                  const QString &note,
                                                  QString *outGroupId)
{
    OperationResult res;
    if (!config || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty()) {
        res.message = QCoreApplication::translate("Core", "Group name cannot be empty.");
        return res;
    }

    for (const ShortcutGroup &g : config->groups) {
        if (g.name.compare(trimmedName, Qt::CaseInsensitive) == 0) {
            res.message = QCoreApplication::translate("Core", "A group named \"%1\" already exists.").arg(trimmedName);
            return res;
        }
    }

    ShortcutGroup group;
    group.id = generateId(QStringLiteral("grp_"));
    group.name = trimmedName;
    group.note = note.trimmed();
    config->groups.append(group);

    QString saveErr;
    if (!m_store->saveConfig(*config, &saveErr)) {
        config->groups.removeLast();
        res.message = saveErr;
        return res;
    }

    if (outGroupId) {
        *outGroupId = group.id;
    }
    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Created group \"%1\".").arg(group.name);
    return res;
}

OperationResult BrowserSwitchService::updateGroup(AppConfig *config,
                                                  const QString &groupId,
                                                  const QString &name,
                                                  const QString &note)
{
    OperationResult res;
    if (!config || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty()) {
        res.message = QCoreApplication::translate("Core", "Group name cannot be empty.");
        return res;
    }

    int targetIdx = -1;
    for (int i = 0; i < config->groups.size(); ++i) {
        if (config->groups[i].id == groupId) {
            targetIdx = i;
        } else if (config->groups[i].name.compare(trimmedName, Qt::CaseInsensitive) == 0) {
            res.message = QCoreApplication::translate("Core", "A group named \"%1\" already exists.").arg(trimmedName);
            return res;
        }
    }

    if (targetIdx < 0) {
        res.message = QCoreApplication::translate("Core", "Group to update was not found.");
        return res;
    }

    const ShortcutGroup oldGroup = config->groups[targetIdx];
    config->groups[targetIdx].name = trimmedName;
    config->groups[targetIdx].note = note.trimmed();

    QString saveErr;
    if (!m_store->saveConfig(*config, &saveErr)) {
        config->groups[targetIdx] = oldGroup;
        res.message = saveErr;
        return res;
    }

    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Updated group \"%1\".").arg(trimmedName);
    return res;
}

OperationResult BrowserSwitchService::moveGroup(AppConfig *config, const QString &groupId, int delta)
{
    OperationResult res;
    if (!config || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    int idx = -1;
    for (int i = 0; i < config->groups.size(); ++i) {
        if (config->groups[i].id == groupId) {
            idx = i;
            break;
        }
    }
    const int newIdx = idx + delta;
    if (idx < 0 || newIdx < 0 || newIdx >= config->groups.size()) {
        res.message = QCoreApplication::translate("Core", "Cannot move this group further.");
        return res;
    }

    config->groups.swapItemsAt(idx, newIdx);
    QString saveErr;
    if (!m_store->saveConfig(*config, &saveErr)) {
        config->groups.swapItemsAt(idx, newIdx);
        res.message = saveErr;
        return res;
    }

    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Group order updated.");
    return res;
}

OperationResult BrowserSwitchService::deleteGroup(AppConfig *config, const QString &groupId, bool deleteItems)
{
    OperationResult res;
    if (!config || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    if (groupId == defaultGroupId()) {
        res.message = QCoreApplication::translate("Core", "The default group cannot be deleted (you can edit its name and note).");
        return res;
    }

    int groupIdx = -1;
    for (int i = 0; i < config->groups.size(); ++i) {
        if (config->groups[i].id == groupId) {
            groupIdx = i;
            break;
        }
    }
    if (groupIdx < 0) {
        res.message = QCoreApplication::translate("Core", "Group to delete was not found.");
        return res;
    }

    const QString groupName = config->groups[groupIdx].name;
    const AppConfig backup = *config;
    QStringList filesToDelete;

    if (deleteItems) {
        QList<CatalogItem> kept;
        const QDir scDir(m_store->shortcutsDirPath());
        for (const CatalogItem &item : config->shortcuts) {
            if (item.groupId == groupId) {
                filesToDelete.append(scDir.filePath(item.lnkFileName));
            } else {
                kept.append(item);
            }
        }
        config->shortcuts = kept;
    } else {
        for (CatalogItem &item : config->shortcuts) {
            if (item.groupId == groupId) {
                item.groupId = defaultGroupId();
            }
        }
    }

    config->groups.removeAt(groupIdx);
    if (config->lastSelectedGroupId == groupId) {
        config->lastSelectedGroupId = allGroupsFilterId();
    }

    QString saveErr;
    if (!m_store->saveConfig(*config, &saveErr)) {
        *config = backup;
        res.message = saveErr;
        return res;
    }

    for (const QString &filePath : filesToDelete) {
        deleteRawFile(filePath);
    }

    res.ok = true;
    res.message = deleteItems
        ? QCoreApplication::translate("Core", "Deleted group \"%1\" and %2 shortcut(s).").arg(groupName).arg(filesToDelete.size())
        : QCoreApplication::translate("Core", "Deleted group \"%1\"; shortcuts were moved to the default group.").arg(groupName);
    return res;
}

OperationResult BrowserSwitchService::createShortcutItem(AppConfig *config,
                                                         const QString &groupId,
                                                         const QString &customName,
                                                         const QString &note,
                                                         const ShortcutWriteSpec &spec,
                                                         QString *outItemId)
{
    OperationResult res;
    if (!config || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    const QString trimmedName = customName.trimmed();
    if (trimmedName.isEmpty()) {
        res.message = QCoreApplication::translate("Core", "Shortcut display name cannot be empty.");
        return res;
    }

    QString dirErr;
    if (!m_store->ensureShortcutsDir(&dirErr)) {
        res.message = dirErr;
        return res;
    }

    const QString lnkFileName = generateUniqueLnkFileName(trimmedName);
    const QString fullPath = QDir(m_store->shortcutsDirPath()).filePath(lnkFileName);

    ShortcutWriteSpec finalSpec = spec;
    if (finalSpec.description.trimmed().isEmpty()) {
        finalSpec.description = note.trimmed().isEmpty() ? trimmedName : note.trimmed();
    }

    QString writeErr;
    if (!ShortcutParser::writeShortcut(fullPath, finalSpec, &writeErr)) {
        res.message = writeErr;
        return res;
    }

    CatalogItem item;
    item.id = generateId(QStringLiteral("sc_"));
    item.groupId = resolveTargetGroupId(*config, groupId);
    item.customName = trimmedName;
    item.note = note.trimmed();
    item.lnkFileName = lnkFileName;
    config->shortcuts.append(item);

    QString saveErr;
    if (!m_store->saveConfig(*config, &saveErr)) {
        config->shortcuts.removeLast();
        deleteRawFile(fullPath);
        res.message = saveErr;
        return res;
    }

    if (outItemId) {
        *outItemId = item.id;
    }
    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Created shortcut \"%1\".").arg(item.customName);
    return res;
}

OperationResult BrowserSwitchService::updateShortcutItem(AppConfig *config,
                                                         const QString &itemId,
                                                         const QString &groupId,
                                                         const QString &customName,
                                                         const QString &note,
                                                         const ShortcutWriteSpec &spec)
{
    OperationResult res;
    if (!config || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    const QString trimmedName = customName.trimmed();
    if (trimmedName.isEmpty()) {
        res.message = QCoreApplication::translate("Core", "Shortcut display name cannot be empty.");
        return res;
    }

    int idx = -1;
    for (int i = 0; i < config->shortcuts.size(); ++i) {
        if (config->shortcuts[i].id == itemId) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        res.message = QCoreApplication::translate("Core", "Shortcut to edit was not found.");
        return res;
    }

    QString dirErr;
    if (!m_store->ensureShortcutsDir(&dirErr)) {
        res.message = dirErr;
        return res;
    }

    const QString fullPath = QDir(m_store->shortcutsDirPath()).filePath(config->shortcuts[idx].lnkFileName);
    ShortcutWriteSpec finalSpec = spec;
    if (finalSpec.description.trimmed().isEmpty()) {
        finalSpec.description = note.trimmed().isEmpty() ? trimmedName : note.trimmed();
    }

    QString writeErr;
    if (!ShortcutParser::writeShortcut(fullPath, finalSpec, &writeErr)) {
        res.message = writeErr;
        return res;
    }

    const CatalogItem oldItem = config->shortcuts[idx];
    config->shortcuts[idx].groupId = resolveTargetGroupId(*config, groupId);
    config->shortcuts[idx].customName = trimmedName;
    config->shortcuts[idx].note = note.trimmed();

    QString saveErr;
    if (!m_store->saveConfig(*config, &saveErr)) {
        config->shortcuts[idx] = oldItem;
        res.message = saveErr;
        return res;
    }

    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Updated shortcut \"%1\".").arg(trimmedName);
    return res;
}

OperationResult BrowserSwitchService::renameShortcutItem(AppConfig *config,
                                                         const QString &itemId,
                                                         const QString &newCustomName)
{
    OperationResult res;
    if (!config || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    const QString trimmed = newCustomName.trimmed();
    if (trimmed.isEmpty()) {
        res.message = QCoreApplication::translate("Core", "Display name cannot be empty.");
        return res;
    }

    int idx = -1;
    for (int i = 0; i < config->shortcuts.size(); ++i) {
        if (config->shortcuts[i].id == itemId) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        res.message = QCoreApplication::translate("Core", "Shortcut to rename was not found.");
        return res;
    }

    const QString oldName = config->shortcuts[idx].customName;
    config->shortcuts[idx].customName = trimmed;

    QString saveErr;
    if (!m_store->saveConfig(*config, &saveErr)) {
        config->shortcuts[idx].customName = oldName;
        res.message = saveErr;
        return res;
    }

    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Renamed shortcut to \"%1\".").arg(trimmed);
    return res;
}

OperationResult BrowserSwitchService::moveShortcutToGroup(AppConfig *config,
                                                          const QString &itemId,
                                                          const QString &targetGroupId)
{
    OperationResult res;
    if (!config || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    int idx = -1;
    for (int i = 0; i < config->shortcuts.size(); ++i) {
        if (config->shortcuts[i].id == itemId) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        res.message = QCoreApplication::translate("Core", "Shortcut was not found.");
        return res;
    }

    const QString resolvedGroup = resolveTargetGroupId(*config, targetGroupId);
    const QString oldGroup = config->shortcuts[idx].groupId;
    if (oldGroup == resolvedGroup) {
        res.ok = true;
        res.message = QCoreApplication::translate("Core", "Shortcut is already in the target group.");
        return res;
    }

    config->shortcuts[idx].groupId = resolvedGroup;
    QString saveErr;
    if (!m_store->saveConfig(*config, &saveErr)) {
        config->shortcuts[idx].groupId = oldGroup;
        res.message = saveErr;
        return res;
    }

    QString groupName = QCoreApplication::translate("Core", "Default Group");
    for (const ShortcutGroup &g : config->groups) {
        if (g.id == resolvedGroup) {
            groupName = g.name;
            break;
        }
    }

    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Moved \"%1\" to group \"%2\".").arg(config->shortcuts[idx].customName, groupName);
    return res;
}

OperationResult BrowserSwitchService::deleteShortcutItem(AppConfig *config, const QString &itemId)
{
    OperationResult res;
    if (!config || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    int idx = -1;
    for (int i = 0; i < config->shortcuts.size(); ++i) {
        if (config->shortcuts[i].id == itemId) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        res.message = QCoreApplication::translate("Core", "Shortcut to delete was not found.");
        return res;
    }

    const CatalogItem removed = config->shortcuts[idx];
    config->shortcuts.removeAt(idx);

    QString saveErr;
    if (!m_store->saveConfig(*config, &saveErr)) {
        config->shortcuts.insert(idx, removed);
        res.message = saveErr;
        return res;
    }

    const QString filePath = QDir(m_store->shortcutsDirPath()).filePath(removed.lnkFileName);
    deleteRawFile(filePath);

    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Deleted shortcut \"%1\".").arg(removed.customName);
    return res;
}

ImportResult BrowserSwitchService::importShortcutFiles(AppConfig *config,
                                                       const QStringList &externalLnkPaths,
                                                       const QString &targetGroupId,
                                                       bool skipDuplicatesInTargetGroup)
{
    ImportResult result;
    if (!config || !m_store) {
        result.failedCount = externalLnkPaths.size();
        result.errorMessages.append(QCoreApplication::translate("Core", "Internal service is not initialized."));
        return result;
    }

    QString dirErr;
    if (!m_store->ensureShortcutsDir(&dirErr)) {
        result.failedCount = externalLnkPaths.size();
        result.errorMessages.append(dirErr);
        return result;
    }

    const QString resolvedGroup = resolveTargetGroupId(*config, targetGroupId);

    QSet<QString> existingGroupCommands;
    if (skipDuplicatesInTargetGroup) {
        const CatalogLoadResult current = loadCatalogShortcuts(*config);
        for (const ShortcutEntry &e : current.shortcuts) {
            if (e.groupId == resolvedGroup && e.valid && !e.generatedCommand.isEmpty()) {
                existingGroupCommands.insert(CommandBuilder::normalizeCommandForMatch(e.generatedCommand));
            }
        }
    }

    const QDir destDir(m_store->shortcutsDirPath());
    bool anyAdded = false;

    for (const QString &rawPath : externalLnkPaths) {
        const QFileInfo fi(rawPath);
        if (!rawFileExists(fi.absoluteFilePath())) {
            ++result.failedCount;
            result.errorMessages.append(QCoreApplication::translate("Core", "File does not exist: %1").arg(rawPath));
            continue;
        }
        if (fi.suffix().compare(QStringLiteral("lnk"), Qt::CaseInsensitive) != 0) {
            ++result.ignoredNonLnkCount;
            continue;
        }

        const ShortcutEntry parsed = ShortcutParser::parseShortcut(fi.absoluteFilePath());
        if (!parsed.valid) {
            ++result.failedCount;
            result.errorMessages.append(QStringLiteral("%1: %2").arg(fi.fileName(), parsed.validationMessage));
            continue;
        }

        const QString normCmd = CommandBuilder::normalizeCommandForMatch(parsed.generatedCommand);
        if (skipDuplicatesInTargetGroup && existingGroupCommands.contains(normCmd)) {
            ++result.skippedDuplicateCount;
            continue;
        }

        const QString baseName = fi.completeBaseName();
        const QString lnkFileName = generateUniqueLnkFileName(baseName);
        const QString destPath = destDir.filePath(lnkFileName);

        if (!copyRawFile(fi.absoluteFilePath(), destPath)) {
            ++result.failedCount;
            result.errorMessages.append(QCoreApplication::translate("Core", "Failed to copy shortcut: %1").arg(fi.fileName()));
            continue;
        }

        CatalogItem item;
        item.id = generateId(QStringLiteral("sc_"));
        item.groupId = resolvedGroup;
        item.customName = baseName;
        item.note = parsed.description;
        item.lnkFileName = lnkFileName;

        config->shortcuts.append(item);
        result.importedIds.append(item.id);
        if (skipDuplicatesInTargetGroup) {
            existingGroupCommands.insert(normCmd);
        }
        anyAdded = true;
    }

    if (anyAdded) {
        QString saveErr;
        if (!m_store->saveConfig(*config, &saveErr)) {
            result.errorMessages.append(QCoreApplication::translate("Core", "Failed to save configuration: %1").arg(saveErr));
        }
    }

    return result;
}

ImportResult BrowserSwitchService::importShortcutsFromDirectory(AppConfig *config,
                                                                const QString &dirPath,
                                                                const QString &targetGroupId)
{
    ImportResult result;
    const QFileInfo dirInfo(dirPath);
    if (!dirInfo.exists() || !dirInfo.isDir()) {
        result.failedCount = 1;
        result.errorMessages.append(QCoreApplication::translate("Core", "Directory does not exist: %1").arg(dirPath));
        return result;
    }

    const QDir dir(dirPath);
    const QFileInfoList entries = dir.entryInfoList(
        QDir::Files | QDir::System | QDir::NoDotAndDotDot,
        QDir::Name | QDir::IgnoreCase);

    QStringList lnkFiles;
    int ignoredNonLnk = 0;
    for (const QFileInfo &fi : entries) {
        if (fi.isDir() && !fi.isSymLink()) {
            continue;
        }
        if (fi.suffix().compare(QStringLiteral("lnk"), Qt::CaseInsensitive) != 0) {
            ++ignoredNonLnk;
            continue;
        }
        lnkFiles.append(fi.absoluteFilePath());
    }

    result = importShortcutFiles(config, lnkFiles, targetGroupId, true);
    result.ignoredNonLnkCount += ignoredNonLnk;
    return result;
}

OperationResult BrowserSwitchService::exportShortcutFile(const ShortcutEntry &entry, const QString &destLnkPath) const
{
    OperationResult res;
    if (entry.lnkPath.isEmpty() || !rawFileExists(entry.lnkPath)) {
        res.message = QCoreApplication::translate("Core", "Built-in source shortcut file does not exist; cannot export.");
        return res;
    }

    QString target = QDir::toNativeSeparators(QDir::cleanPath(destLnkPath.trimmed()));
    if (!target.endsWith(QStringLiteral(".lnk"), Qt::CaseInsensitive)) {
        target += QStringLiteral(".lnk");
    }

    if (!copyRawFile(entry.lnkPath, target)) {
        res.message = QCoreApplication::translate("Core", "Failed to export shortcut: %1").arg(target);
        return res;
    }

    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Exported shortcut to: %1").arg(target);
    return res;
}

OperationResult BrowserSwitchService::applyShortcut(const ShortcutEntry &entry)
{
    OperationResult res;
    if (!m_registry || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    if (!entry.valid || entry.generatedCommand.trimmed().isEmpty()) {
        res.message = entry.validationMessage.isEmpty()
            ? QCoreApplication::translate("Core", "Selected shortcut is invalid and cannot be applied.")
            : entry.validationMessage;
        return res;
    }

    const EffectiveStatus curStatus = queryStatus({});
    if (!curStatus.ok) {
        res.message = curStatus.errorMessage;
        return res;
    }

    if (curStatus.hasBlockingHandler) {
        res.message = curStatus.blockingReason;
        return res;
    }

    OverrideState state = curStatus.state;
    const QList<ProgIdInfo> uniqueProgIds = deduplicateProgIds(curStatus.protocols);
    if (uniqueProgIds.isEmpty()) {
        res.message = QCoreApplication::translate("Core", "No valid HTTP/HTTPS ProgId detected.");
        return res;
    }

    for (const ProgIdInfo &info : uniqueProgIds) {
        const QString relativeKey = QStringLiteral(R"(Software\Classes\%1\shell\open\command)").arg(info.progId);
        const RegistryValueInfo existing = m_registry->readHkcuDefaultValue(relativeKey);

        int existingIndex = -1;
        for (int i = 0; i < state.overrides.size(); ++i) {
            if (state.overrides[i].progId.compare(info.progId, Qt::CaseInsensitive) == 0) {
                existingIndex = i;
                break;
            }
        }

        if (existingIndex < 0) {
            if (existing.valueExists && !existing.isStringType()) {
                res.message = QCoreApplication::translate("Core", "HKCU command value for %1 has unsupported type (%2); aborted safely.")
                                  .arg(info.progId, existing.valueKind);
                return res;
            }

            OverrideEntry backup;
            backup.progId = info.progId;
            backup.relativeKey = relativeKey;
            backup.commandKeyExisted = existing.keyExists;
            backup.previousValueExists = existing.valueExists;
            if (existing.valueExists) {
                backup.previousValue = existing.value;
                backup.previousValueKind = existing.valueKind;
            }
            backup.generatedCommand = entry.generatedCommand;

            QString cursor = QStringLiteral(R"(Software\Classes)");
            const QStringList segments = { info.progId, QStringLiteral("shell"), QStringLiteral("open"), QStringLiteral("command") };
            for (const QString &seg : segments) {
                cursor += QLatin1Char('\\') + seg;
                if (!m_registry->hkcuKeyExists(cursor)) {
                    backup.createdKeys.append(cursor);
                }
            }
            backup.createdKeys = sortKeysDeepestFirst(backup.createdKeys);
            state.overrides.append(backup);
        } else {
            state.overrides[existingIndex].generatedCommand = entry.generatedCommand;
        }
    }

    for (const ProgIdInfo &info : uniqueProgIds) {
        const QString relativeKey = QStringLiteral(R"(Software\Classes\%1\shell\open\command)").arg(info.progId);
        QString err;
        if (!m_registry->setHkcuDefaultValue(relativeKey, entry.generatedCommand, QStringLiteral("String"), &err)) {
            res.message = err;
            return res;
        }
    }

    state.present = true;
    state.appliedAt = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
    state.shortcutPath = entry.lnkPath;
    state.shortcutName = entry.displayName;

    QString saveErr;
    if (!m_store->saveState(state, &saveErr)) {
        res.message = QCoreApplication::translate("Core", "Registry was updated, but saving backup state failed: %1").arg(saveErr);
        return res;
    }

    m_registry->notifyAssociationChanged();

    QStringList progNames;
    for (const ProgIdInfo &info : uniqueProgIds) {
        progNames.append(info.progId);
    }

    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Switched default browser to \"%1\".").arg(entry.displayName);
    res.detail = QStringLiteral("ProgId: %1\nCommand: %2")
                     .arg(progNames.join(QStringLiteral(", ")), entry.generatedCommand);
    return res;
}

OperationResult BrowserSwitchService::revertToDefault()
{
    OperationResult res;
    if (!m_registry || !m_store) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    OverrideState state;
    QString loadErr;
    if (!m_store->loadState(&state, &loadErr)) {
        res.message = loadErr;
        return res;
    }

    if (!state.present) {
        res.message = QCoreApplication::translate("Core", "No backup state file found; nothing to restore.");
        return res;
    }

    if (state.overrides.isEmpty()) {
        m_store->removeState();
        res.ok = true;
        res.message = QCoreApplication::translate("Core", "State file was empty and has been cleaned up.");
        return res;
    }

    for (const OverrideEntry &entry : state.overrides) {
        QString err;
        if (entry.commandKeyExisted) {
            if (entry.previousValueExists) {
                const QString kind = entry.previousValueKind.isEmpty()
                    ? QStringLiteral("String")
                    : entry.previousValueKind;
                if (!m_registry->setHkcuDefaultValue(entry.relativeKey, entry.previousValue, kind, &err)) {
                    res.message = err;
                    return res;
                }
            } else {
                if (!m_registry->deleteHkcuDefaultValue(entry.relativeKey, &err)) {
                    res.message = err;
                    return res;
                }
            }
        } else {
            const RegistryValueInfo cur = m_registry->readHkcuDefaultValue(entry.relativeKey);
            if (cur.keyExists && cur.valueExists && cur.value == entry.generatedCommand) {
                if (!m_registry->deleteHkcuDefaultValue(entry.relativeKey, &err)) {
                    res.message = err;
                    return res;
                }
            }
        }

        const QStringList sortedKeys = sortKeysDeepestFirst(entry.createdKeys);
        for (const QString &createdKey : sortedKeys) {
            if (!m_registry->deleteHkcuKeyIfEmpty(createdKey, &err)) {
                res.message = err;
                return res;
            }
        }
    }

    QString rmErr;
    if (!m_store->removeState(&rmErr)) {
        res.message = QCoreApplication::translate("Core", "Registry was restored, but removing state file failed: %1").arg(rmErr);
        return res;
    }

    m_registry->notifyAssociationChanged();

    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Restored previous system default browser command.");
    return res;
}

OperationResult BrowserSwitchService::clearUnmanagedHkcuOverride()
{
    OperationResult res;
    if (!m_registry) {
        res.message = QCoreApplication::translate("Core", "Internal service is not initialized.");
        return res;
    }

    const EffectiveStatus cur = queryStatus({});
    if (!cur.ok) {
        res.message = cur.errorMessage;
        return res;
    }

    const QList<ProgIdInfo> uniqueProgIds = deduplicateProgIds(cur.protocols);
    bool clearedAny = false;

    for (const ProgIdInfo &info : uniqueProgIds) {
        if (!info.hkcuCommand.valueExists || info.hklmCommand.isEmpty()) {
            continue;
        }
        const QString relativeKey = QStringLiteral(R"(Software\Classes\%1\shell\open\command)").arg(info.progId);
        QString err;
        if (!m_registry->deleteHkcuDefaultValue(relativeKey, &err)) {
            res.message = err;
            return res;
        }
        const QStringList keysToClean = {
            QStringLiteral(R"(Software\Classes\%1\shell\open\command)").arg(info.progId),
            QStringLiteral(R"(Software\Classes\%1\shell\open)").arg(info.progId),
            QStringLiteral(R"(Software\Classes\%1\shell)").arg(info.progId),
            QStringLiteral(R"(Software\Classes\%1)").arg(info.progId)
        };
        for (const QString &k : keysToClean) {
            m_registry->deleteHkcuKeyIfEmpty(k, nullptr);
        }
        clearedAny = true;
    }

    if (!clearedAny) {
        res.message = QCoreApplication::translate("Core", "No unmanaged HKCU command override found.");
        return res;
    }

    m_registry->notifyAssociationChanged();
    res.ok = true;
    res.message = QCoreApplication::translate("Core", "Removed HKCU command override and fell back to system default.");
    return res;
}
