#pragma once

#include "BrowserModels.h"

#include <QString>

class CommandBuilder {
public:
    static BrowserFamily detectBrowserFamily(const QString &exePath);

    static bool hasUnsafeControlChars(const QString &text);
    static bool validateExecutablePath(const QString &exePath, QString *outNormalized, QString *outError);

    static bool buildCommand(const QString &targetExe,
                             const QString &rawArguments,
                             BrowserFamily family,
                             QString *outCommand,
                             QString *outError);

    static QString normalizeCommandForMatch(const QString &command);
    static bool commandsEquivalent(const QString &lhs, const QString &rhs);

    static void extractProfileHints(const QString &arguments,
                                    BrowserFamily family,
                                    QString *outHint,
                                    QString *outUserDataDir);
};
