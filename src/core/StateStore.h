#pragma once

#include "BrowserModels.h"

#include <QString>

class StateStore {
public:
    explicit StateStore(const QString &dataDir);

    static QString resolveDataDir(const QString &appDir, const QString &cliOverride = QString());
    static void normalizeConfig(AppConfig *config);

    QString dataDir() const { return m_dataDir; }
    QString shortcutsDirPath() const;
    QString stateFilePath() const;
    QString configFilePath() const;

    bool ensureShortcutsDir(QString *outError = nullptr) const;
    QString peekLanguagePreference() const;

    bool loadState(OverrideState *outState, QString *outError = nullptr) const;
    bool saveState(const OverrideState &state, QString *outError = nullptr) const;
    bool removeState(QString *outError = nullptr) const;

    bool loadConfig(AppConfig *outConfig, QString *outError = nullptr) const;
    bool saveConfig(const AppConfig &config, QString *outError = nullptr) const;

private:
    QString m_dataDir;
};
