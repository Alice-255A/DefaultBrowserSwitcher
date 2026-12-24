#pragma once

#include "BrowserModels.h"

#include <QString>

class ShortcutParser {
public:
    static ShortcutEntry parseShortcut(const QString &lnkPath);

    static bool writeShortcut(const QString &lnkPath,
                              const ShortcutWriteSpec &spec,
                              QString *outError = nullptr);
};
