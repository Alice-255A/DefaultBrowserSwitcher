#pragma once

#include "BrowserModels.h"

#include <QIcon>

class IconHelper {
public:
    static QIcon iconForShortcut(const ShortcutEntry &entry);
    static QIcon appBadgeIcon();
};
