#include "StateStore.h"
#include "LanguageResolver.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QUuid>

namespace {

QByteArray stripUtf8Bom(QByteArray data)
{
    if (data.size() >= 3
        && static_cast<unsigned char>(data[0]) == 0xEF
        && static_cast<unsigned char>(data[1]) == 0xBB
        && static_cast<unsigned char>(data[2]) == 0xBF) {
        data.remove(0, 3);
    }
    return data;
}

bool writeJsonAtomically(const QString &filePath, const QJsonObject &root, QString *outError)
{
    const QFileInfo fi(filePath);
    QDir dir = fi.absoluteDir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to create config directory: %1").arg(dir.absolutePath());
        }
        return false;
    }

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    const QString tmpPath = filePath + QStringLiteral(".tmp");

    QFile file(tmpPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to write file %1: %2").arg(filePath, file.errorString());
        }
        return false;
    }

    if (file.write(payload) != payload.size() || !file.flush()) {
        const QString err = file.errorString();
        file.close();
        QFile::remove(tmpPath);
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Failed writing file %1: %2").arg(filePath, err);
        }
        return false;
    }
    file.close();

    if (QFile::exists(filePath) && !QFile::remove(filePath)) {
        QFile::remove(tmpPath);
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to replace target file: %1").arg(filePath);
        }
        return false;
    }

    if (!QFile::rename(tmpPath, filePath)) {
        QFile::remove(tmpPath);
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to rename temporary file to: %1").arg(filePath);
        }
        return false;
    }

    return true;
}

} // namespace

StateStore::StateStore(const QString &dataDir)
    : m_dataDir(QDir::toNativeSeparators(QDir::cleanPath(dataDir)))
{
}

QString StateStore::resolveDataDir(const QString &appDir, const QString &cliOverride)
{
    if (!cliOverride.trimmed().isEmpty()) {
        return QDir::toNativeSeparators(QDir::cleanPath(QFileInfo(cliOverride.trimmed()).absoluteFilePath()));
    }

    const QString cleanAppDir = QDir::cleanPath(appDir);
    if (QFileInfo::exists(cleanAppDir + QStringLiteral("/chrome-default.state.json"))
        || QFileInfo::exists(cleanAppDir + QStringLiteral("/browser-switcher.config.json"))) {
        return QDir::toNativeSeparators(cleanAppDir);
    }

    QDir probe(cleanAppDir);
    for (int depth = 0; depth < 4; ++depth) {
        if (!probe.cdUp()) {
            break;
        }
        const QString candidate = probe.absolutePath();
        if (QFileInfo::exists(candidate + QStringLiteral("/chrome-default.state.json"))
            || QFileInfo::exists(candidate + QStringLiteral("/Set-DefaultChrome.ps1"))) {
            return QDir::toNativeSeparators(QDir::cleanPath(candidate));
        }
    }

    return QDir::toNativeSeparators(cleanAppDir);
}

void StateStore::normalizeConfig(AppConfig *config)
{
    if (!config) {
        return;
    }
    config->schemaVersion = 2;
    config->language = LanguageResolver::sanitizeConfigLanguage(config->language);

    QSet<QString> validGroupIds;
    QList<ShortcutGroup> cleanedGroups;
    bool hasDefault = false;

    for (ShortcutGroup g : config->groups) {
        g.id = g.id.trimmed();
        g.name = g.name.trimmed();
        g.note = g.note.trimmed();
        if (g.id.isEmpty() || validGroupIds.contains(g.id)) {
            continue;
        }
        if (g.name.isEmpty()) {
            g.name = (g.id == defaultGroupId()) ? QCoreApplication::translate("Core", "Default Group") : g.id;
        }
        if (g.id == defaultGroupId()) {
            hasDefault = true;
        }
        validGroupIds.insert(g.id);
        cleanedGroups.append(g);
    }

    if (!hasDefault) {
        ShortcutGroup def;
        def.id = defaultGroupId();
        def.name = QCoreApplication::translate("Core", "Default Group");
        def.note.clear();
        cleanedGroups.prepend(def);
        validGroupIds.insert(def.id);
    }
    config->groups = cleanedGroups;

    QSet<QString> seenItemIds;
    QList<CatalogItem> cleanedItems;
    for (CatalogItem item : config->shortcuts) {
        item.id = item.id.trimmed();
        item.groupId = item.groupId.trimmed();
        item.customName = item.customName.trimmed();
        item.note = item.note.trimmed();
        item.lnkFileName = QFileInfo(item.lnkFileName.trimmed()).fileName();

        if (item.lnkFileName.isEmpty()) {
            continue;
        }
        if (item.id.isEmpty() || seenItemIds.contains(item.id)) {
            item.id = QStringLiteral("sc_") + QUuid::createUuid().toString(QUuid::Id128).left(12);
        }
        if (!validGroupIds.contains(item.groupId)) {
            item.groupId = defaultGroupId();
        }
        if (item.customName.isEmpty()) {
            item.customName = QFileInfo(item.lnkFileName).completeBaseName();
        }
        seenItemIds.insert(item.id);
        cleanedItems.append(item);
    }
    config->shortcuts = cleanedItems;

    if (config->lastSelectedGroupId != allGroupsFilterId()
        && !validGroupIds.contains(config->lastSelectedGroupId)) {
        config->lastSelectedGroupId = allGroupsFilterId();
    }

    if (config->testUrl.trimmed().isEmpty()) {
        config->testUrl = QStringLiteral("https://example.com");
    }
}

QString StateStore::shortcutsDirPath() const
{
    return QDir::toNativeSeparators(QDir(m_dataDir).filePath(QStringLiteral("shortcuts")));
}

QString StateStore::stateFilePath() const
{
    return QDir::toNativeSeparators(QDir(m_dataDir).filePath(QStringLiteral("chrome-default.state.json")));
}

QString StateStore::configFilePath() const
{
    return QDir::toNativeSeparators(QDir(m_dataDir).filePath(QStringLiteral("browser-switcher.config.json")));
}

bool StateStore::ensureShortcutsDir(QString *outError) const
{
    QDir dir(shortcutsDirPath());
    if (dir.exists()) {
        return true;
    }
    if (!dir.mkpath(QStringLiteral("."))) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to create built-in shortcuts directory: %1").arg(shortcutsDirPath());
        }
        return false;
    }
    return true;
}

QString StateStore::peekLanguagePreference() const
{
    QFile file(configFilePath());
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return LanguageResolver::autoLanguageCode();
    }
    const QByteArray raw = stripUtf8Bom(file.readAll());
    file.close();
    if (raw.trimmed().isEmpty()) {
        return LanguageResolver::autoLanguageCode();
    }
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return LanguageResolver::autoLanguageCode();
    }
    return LanguageResolver::sanitizeConfigLanguage(doc.object().value(QStringLiteral("Language")).toString());
}

bool StateStore::loadState(OverrideState *outState, QString *outError) const
{
    if (!outState) {
        return false;
    }
    *outState = OverrideState{};

    const QString path = stateFilePath();
    QFile file(path);
    if (!file.exists()) {
        return true;
    }

    if (!file.open(QIODevice::ReadOnly)) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to read state file %1: %2").arg(path, file.errorString());
        }
        return false;
    }

    const QByteArray raw = stripUtf8Bom(file.readAll());
    file.close();

    if (raw.trimmed().isEmpty()) {
        return true;
    }

    QJsonParseError parseErr{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "State file is corrupted %1: %2").arg(path, parseErr.errorString());
        }
        return false;
    }

    const QJsonObject root = doc.object();
    outState->present = true;
    outState->appliedAt = root.value(QStringLiteral("AppliedAt")).toString();
    outState->shortcutPath = root.value(QStringLiteral("ShortcutPath")).toString();
    outState->shortcutName = root.value(QStringLiteral("ShortcutName")).toString();

    const QJsonValue overridesVal = root.value(QStringLiteral("Overrides"));
    QJsonArray overridesArr;
    if (overridesVal.isArray()) {
        overridesArr = overridesVal.toArray();
    } else if (overridesVal.isObject()) {
        overridesArr.append(overridesVal.toObject());
    }

    for (const QJsonValue &itemVal : overridesArr) {
        if (!itemVal.isObject()) {
            continue;
        }
        const QJsonObject obj = itemVal.toObject();
        OverrideEntry entry;
        entry.progId = obj.value(QStringLiteral("ProgId")).toString();
        entry.relativeKey = obj.value(QStringLiteral("RelativeKey")).toString();
        entry.commandKeyExisted = obj.value(QStringLiteral("CommandKeyExisted")).toBool(false);
        entry.previousValueExists = obj.value(QStringLiteral("PreviousValueExists")).toBool(false);
        if (entry.previousValueExists) {
            entry.previousValue = obj.value(QStringLiteral("PreviousValue")).toString();
            entry.previousValueKind = obj.value(QStringLiteral("PreviousValueKind")).toString();
        }
        entry.generatedCommand = obj.value(QStringLiteral("GeneratedCommand")).toString();

        const QJsonValue createdVal = obj.value(QStringLiteral("CreatedKeys"));
        if (createdVal.isArray()) {
            for (const QJsonValue &k : createdVal.toArray()) {
                const QString ks = k.toString();
                if (!ks.isEmpty()) {
                    entry.createdKeys.append(ks);
                }
            }
        } else if (createdVal.isString() && !createdVal.toString().isEmpty()) {
            entry.createdKeys.append(createdVal.toString());
        }

        if (!entry.progId.isEmpty() && !entry.relativeKey.isEmpty()) {
            outState->overrides.append(entry);
        }
    }

    return true;
}

bool StateStore::saveState(const OverrideState &state, QString *outError) const
{
    QJsonArray overridesArr;
    for (const OverrideEntry &entry : state.overrides) {
        QJsonObject obj;
        obj.insert(QStringLiteral("ProgId"), entry.progId);
        obj.insert(QStringLiteral("RelativeKey"), entry.relativeKey);
        obj.insert(QStringLiteral("CommandKeyExisted"), entry.commandKeyExisted);
        obj.insert(QStringLiteral("PreviousValueExists"), entry.previousValueExists);
        if (entry.previousValueExists) {
            obj.insert(QStringLiteral("PreviousValue"), entry.previousValue);
            obj.insert(QStringLiteral("PreviousValueKind"), entry.previousValueKind);
        } else {
            obj.insert(QStringLiteral("PreviousValue"), QJsonValue::Null);
            obj.insert(QStringLiteral("PreviousValueKind"), QString());
        }

        QJsonArray createdArr;
        for (const QString &k : entry.createdKeys) {
            createdArr.append(k);
        }
        obj.insert(QStringLiteral("CreatedKeys"), createdArr);
        obj.insert(QStringLiteral("GeneratedCommand"), entry.generatedCommand);
        overridesArr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("AppliedAt"), state.appliedAt);
    if (!state.shortcutPath.isEmpty()) {
        root.insert(QStringLiteral("ShortcutPath"), state.shortcutPath);
    }
    if (!state.shortcutName.isEmpty()) {
        root.insert(QStringLiteral("ShortcutName"), state.shortcutName);
    }
    root.insert(QStringLiteral("Overrides"), overridesArr);

    return writeJsonAtomically(stateFilePath(), root, outError);
}

bool StateStore::removeState(QString *outError) const
{
    const QString path = stateFilePath();
    if (!QFile::exists(path)) {
        return true;
    }
    if (!QFile::remove(path)) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to delete state file: %1").arg(path);
        }
        return false;
    }
    return true;
}

bool StateStore::loadConfig(AppConfig *outConfig, QString *outError) const
{
    if (!outConfig) {
        return false;
    }
    *outConfig = AppConfig{};

    const QString path = configFilePath();
    QFile file(path);
    if (!file.exists()) {
        normalizeConfig(outConfig);
        return true;
    }

    if (!file.open(QIODevice::ReadOnly)) {
        normalizeConfig(outConfig);
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to read config file %1: %2").arg(path, file.errorString());
        }
        return false;
    }

    const QByteArray raw = stripUtf8Bom(file.readAll());
    file.close();
    if (raw.trimmed().isEmpty()) {
        normalizeConfig(outConfig);
        return true;
    }

    QJsonParseError parseErr{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        normalizeConfig(outConfig);
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Config file format is invalid %1: %2").arg(path, parseErr.errorString());
        }
        return false;
    }

    const QJsonObject root = doc.object();
    outConfig->language = LanguageResolver::sanitizeConfigLanguage(
        root.value(QStringLiteral("Language")).toString());
    outConfig->minimizeToTrayOnClose = root.value(QStringLiteral("MinimizeToTrayOnClose")).toBool(false);

    const QString testUrl = root.value(QStringLiteral("TestUrl")).toString().trimmed();
    if (!testUrl.isEmpty()) {
        outConfig->testUrl = testUrl;
    }

    const QString lastGroup = root.value(QStringLiteral("LastSelectedGroupId")).toString().trimmed();
    if (!lastGroup.isEmpty()) {
        outConfig->lastSelectedGroupId = lastGroup;
    }

    outConfig->lastAppliedShortcutId = root.value(QStringLiteral("LastAppliedShortcutId")).toString().trimmed();

    const QJsonArray groupsArr = root.value(QStringLiteral("Groups")).toArray();
    for (const QJsonValue &gv : groupsArr) {
        if (!gv.isObject()) {
            continue;
        }
        const QJsonObject obj = gv.toObject();
        ShortcutGroup g;
        g.id = obj.value(QStringLiteral("Id")).toString();
        g.name = obj.value(QStringLiteral("Name")).toString();
        g.note = obj.value(QStringLiteral("Note")).toString();
        outConfig->groups.append(g);
    }

    const QJsonArray shortcutsArr = root.value(QStringLiteral("Shortcuts")).toArray();
    for (const QJsonValue &sv : shortcutsArr) {
        if (!sv.isObject()) {
            continue;
        }
        const QJsonObject obj = sv.toObject();
        CatalogItem item;
        item.id = obj.value(QStringLiteral("Id")).toString();
        item.groupId = obj.value(QStringLiteral("GroupId")).toString();
        item.customName = obj.value(QStringLiteral("CustomName")).toString();
        item.note = obj.value(QStringLiteral("Note")).toString();
        item.lnkFileName = obj.value(QStringLiteral("LnkFileName")).toString();
        outConfig->shortcuts.append(item);
    }

    normalizeConfig(outConfig);
    return true;
}

bool StateStore::saveConfig(const AppConfig &config, QString *outError) const
{
    AppConfig copy = config;
    normalizeConfig(&copy);

    QJsonArray groupsArr;
    for (const ShortcutGroup &g : copy.groups) {
        QJsonObject obj;
        obj.insert(QStringLiteral("Id"), g.id);
        obj.insert(QStringLiteral("Name"), g.name);
        obj.insert(QStringLiteral("Note"), g.note);
        groupsArr.append(obj);
    }

    QJsonArray shortcutsArr;
    for (const CatalogItem &item : copy.shortcuts) {
        QJsonObject obj;
        obj.insert(QStringLiteral("Id"), item.id);
        obj.insert(QStringLiteral("GroupId"), item.groupId);
        obj.insert(QStringLiteral("CustomName"), item.customName);
        obj.insert(QStringLiteral("Note"), item.note);
        obj.insert(QStringLiteral("LnkFileName"), item.lnkFileName);
        shortcutsArr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("SchemaVersion"), 2);
    root.insert(QStringLiteral("Language"), copy.language);
    root.insert(QStringLiteral("MinimizeToTrayOnClose"), copy.minimizeToTrayOnClose);
    root.insert(QStringLiteral("TestUrl"), copy.testUrl);
    root.insert(QStringLiteral("LastSelectedGroupId"), copy.lastSelectedGroupId);
    root.insert(QStringLiteral("LastAppliedShortcutId"), copy.lastAppliedShortcutId);
    root.insert(QStringLiteral("Groups"), groupsArr);
    root.insert(QStringLiteral("Shortcuts"), shortcutsArr);

    return writeJsonAtomically(configFilePath(), root, outError);
}
