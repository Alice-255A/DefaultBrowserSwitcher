#pragma once

#include "BrowserModels.h"
#include "RegistryBackend.h"
#include "StateStore.h"

class BrowserSwitchService {
public:
    BrowserSwitchService(IRegistryBackend *registry, StateStore *store);

    // Built-in catalog queries & status
    CatalogLoadResult loadCatalogShortcuts(const AppConfig &config) const;
    EffectiveStatus queryStatus(const QList<ShortcutEntry> &knownShortcuts) const;

    // Group CRUD
    OperationResult createGroup(AppConfig *config,
                                const QString &name,
                                const QString &note,
                                QString *outGroupId = nullptr);
    OperationResult updateGroup(AppConfig *config,
                                const QString &groupId,
                                const QString &name,
                                const QString &note);
    OperationResult moveGroup(AppConfig *config, const QString &groupId, int delta);
    OperationResult deleteGroup(AppConfig *config, const QString &groupId, bool deleteItems);

    // Built-in shortcut CRUD & import/export
    OperationResult createShortcutItem(AppConfig *config,
                                       const QString &groupId,
                                       const QString &customName,
                                       const QString &note,
                                       const ShortcutWriteSpec &spec,
                                       QString *outItemId = nullptr);
    OperationResult updateShortcutItem(AppConfig *config,
                                       const QString &itemId,
                                       const QString &groupId,
                                       const QString &customName,
                                       const QString &note,
                                       const ShortcutWriteSpec &spec);
    OperationResult renameShortcutItem(AppConfig *config,
                                       const QString &itemId,
                                       const QString &newCustomName);
    OperationResult moveShortcutToGroup(AppConfig *config,
                                        const QString &itemId,
                                        const QString &targetGroupId);
    OperationResult deleteShortcutItem(AppConfig *config, const QString &itemId);

    ImportResult importShortcutFiles(AppConfig *config,
                                     const QStringList &externalLnkPaths,
                                     const QString &targetGroupId,
                                     bool skipDuplicatesInTargetGroup = false);
    ImportResult importShortcutsFromDirectory(AppConfig *config,
                                              const QString &dirPath,
                                              const QString &targetGroupId);
    OperationResult exportShortcutFile(const ShortcutEntry &entry, const QString &destLnkPath) const;

    // Registry switch & revert
    OperationResult applyShortcut(const ShortcutEntry &entry);
    OperationResult revertToDefault();
    OperationResult clearUnmanagedHkcuOverride();

private:
    QString resolveTargetGroupId(const AppConfig &config, const QString &requestedGroupId) const;

    IRegistryBackend *m_registry = nullptr;
    StateStore *m_store = nullptr;
};
