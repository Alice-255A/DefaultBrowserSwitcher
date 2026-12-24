#pragma once

#include "BrowserModels.h"

#include <QList>

class BrowserDiscovery {
public:
    static QList<InstalledBrowser> discoverInstalledBrowsers();
};
