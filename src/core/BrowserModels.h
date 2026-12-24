#pragma once

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>

inline QString defaultGroupId()
{
    return QStringLiteral("default");
}

inline QString allGroupsFilterId()
{
    return QStringLiteral("__all__");
}

enum class BrowserFamily {
    Chromium,
    Firefox,
    Generic
};

inline QString browserFamilyDisplayName(BrowserFamily family)
{
    switch (family) {
    case BrowserFamily::Chromium:
        return QCoreApplication::translate("Core", "Chromium");
    case BrowserFamily::Firefox:
        return QCoreApplication::translate("Core", "Firefox");
    case BrowserFamily::Generic:
    default:
        return QCoreApplication::translate("Core", "Generic Browser");
    }
}

struct ShortcutGroup {
    QString id;
    QString name;
    QString note;
};

struct CatalogItem {
    QString id;
    QString groupId;
    QString customName;
    QString note;
    QString lnkFileName;
};

struct InstalledBrowser {
    QString name;
    QString exePath;
    BrowserFamily family = BrowserFamily::Generic;
};

struct ShortcutWriteSpec {
    QString targetExe;
    QString arguments;
    QString workingDir;
    QString description;
    QString iconLocation;
    int iconIndex = 0;
};

struct ShortcutEntry {
    QString id;
    QString groupId;
    QString groupName;
    QString customName;
    QString note;
    QString lnkFileName;

    QString lnkPath;
    QString displayName;
    QString targetExe;
    QString arguments;
    QString workingDir;
    QString iconLocation;
    int iconIndex = 0;
    QString description;
    BrowserFamily browserFamily = BrowserFamily::Generic;
    QString profileHint;
    QString userDataDir;
    QString generatedCommand;
    bool valid = false;
    QString validationMessage;
};

struct RegistryValueInfo {
    bool keyExists = false;
    bool valueExists = false;
    QString value;
    QString valueKind;

    bool isStringType() const
    {
        return valueKind == QStringLiteral("String")
            || valueKind == QStringLiteral("ExpandString");
    }
};

struct ProgIdInfo {
    QString protocol;
    QString progId;
    QString source;
    QString effectiveCommand;
    RegistryValueInfo hkcuCommand;
    QString hklmCommand;
    bool hasDelegateExecute = false;
    QString delegateExecuteValue;
    bool isAppX = false;
};

struct OverrideEntry {
    QString progId;
    QString relativeKey;
    bool commandKeyExisted = false;
    bool previousValueExists = false;
    QString previousValue;
    QString previousValueKind;
    QStringList createdKeys;
    QString generatedCommand;
};

struct OverrideState {
    bool present = false;
    QString appliedAt;
    QString shortcutPath;
    QString shortcutName;
    QList<OverrideEntry> overrides;
};

struct AppConfig {
    int schemaVersion = 2;
    QString language = QStringLiteral("auto");
    QList<ShortcutGroup> groups;
    QList<CatalogItem> shortcuts;
    QString lastSelectedGroupId = allGroupsFilterId();
    QString lastAppliedShortcutId;
    bool minimizeToTrayOnClose = false;
    QString testUrl = QStringLiteral("https://example.com");
};

struct CatalogLoadResult {
    QList<ShortcutEntry> shortcuts;
    int invalidCount = 0;
};

struct ImportResult {
    QStringList importedIds;
    int skippedDuplicateCount = 0;
    int ignoredNonLnkCount = 0;
    int failedCount = 0;
    QStringList errorMessages;
};

struct EffectiveStatus {
    bool ok = false;
    QString errorMessage;
    QList<ProgIdInfo> protocols;
    OverrideState state;
    bool hasBlockingHandler = false;
    QString blockingReason;
    bool stateTampered = false;
    bool hasUnmanagedHkcuOverride = false;
    QString primaryEffectiveCommand;
    QString matchedShortcutId;
    QString matchedShortcutPath;
    QString matchedShortcutName;
};

struct OperationResult {
    bool ok = false;
    QString message;
    QString detail;
};
