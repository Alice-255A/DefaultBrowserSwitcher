#include "BrowserDiscovery.h"
#include "CommandBuilder.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <algorithm>
#include <vector>

#include <windows.h>

namespace {

QString expandEnv(const QString &input)
{
    if (input.isEmpty() || !input.contains(QLatin1Char('%'))) {
        return input;
    }
    const std::wstring src = input.toStdWString();
    const DWORD needed = ExpandEnvironmentStringsW(src.c_str(), nullptr, 0);
    if (needed == 0) {
        return input;
    }
    std::wstring dst(needed, L'\0');
    if (ExpandEnvironmentStringsW(src.c_str(), dst.data(), needed) == 0) {
        return input;
    }
    return QString::fromWCharArray(dst.c_str());
}

QString readRegString(HKEY root, const QString &subKey, const QString &valueName = QString())
{
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subKey.toStdWString().c_str(), 0, KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) {
        return {};
    }

    DWORD type = 0;
    DWORD cbData = 0;
    const std::wstring wName = valueName.toStdWString();
    if (RegQueryValueExW(hKey, wName.c_str(), nullptr, &type, nullptr, &cbData) != ERROR_SUCCESS
        || (type != REG_SZ && type != REG_EXPAND_SZ) || cbData == 0) {
        RegCloseKey(hKey);
        return {};
    }

    std::vector<wchar_t> buf((cbData / sizeof(wchar_t)) + 2, L'\0');
    DWORD actual = cbData;
    QString value;
    if (RegQueryValueExW(hKey, wName.c_str(), nullptr, &type,
                         reinterpret_cast<LPBYTE>(buf.data()), &actual) == ERROR_SUCCESS) {
        value = QString::fromWCharArray(buf.data()).trimmed();
    }
    RegCloseKey(hKey);
    return value;
}

QString extractExeFromCommand(const QString &rawCommand)
{
    QString text = rawCommand.trimmed();
    if (text.isEmpty()) {
        return {};
    }
    if (text.startsWith(QLatin1Char('"'))) {
        const int end = text.indexOf(QLatin1Char('"'), 1);
        if (end > 1) {
            return expandEnv(text.mid(1, end - 1).trimmed());
        }
        return {};
    }
    const int exePos = text.indexOf(QStringLiteral(".exe"), 0, Qt::CaseInsensitive);
    if (exePos > 0) {
        return expandEnv(text.left(exePos + 4).trimmed());
    }
    return expandEnv(text.section(QLatin1Char(' '), 0, 0).trimmed());
}

void scanRoot(HKEY root, QList<InstalledBrowser> *outList, QSet<QString> *seenExeKeys)
{
    const QString basePath = QStringLiteral(R"(SOFTWARE\Clients\StartMenuInternet)");
    HKEY hBase = nullptr;
    if (RegOpenKeyExW(root, basePath.toStdWString().c_str(), 0, KEY_ENUMERATE_SUB_KEYS, &hBase) != ERROR_SUCCESS) {
        return;
    }

    DWORD idx = 0;
    wchar_t nameBuf[256] = {};
    while (true) {
        DWORD nameLen = 256;
        const LONG res = RegEnumKeyExW(hBase, idx++, nameBuf, &nameLen, nullptr, nullptr, nullptr, nullptr);
        if (res == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (res != ERROR_SUCCESS) {
            continue;
        }

        const QString subName = QString::fromWCharArray(nameBuf, static_cast<int>(nameLen));
        const QString fullSub = basePath + QLatin1Char('\\') + subName;
        const QString cmdRaw = readRegString(root, fullSub + QStringLiteral(R"(\shell\open\command)"));
        const QString exePath = extractExeFromCommand(cmdRaw);

        QString normalizedExe;
        if (!CommandBuilder::validateExecutablePath(exePath, &normalizedExe, nullptr)) {
            continue;
        }
        const QFileInfo fi(normalizedExe);
        if (!fi.exists() || !fi.isFile()) {
            continue;
        }
        if (fi.fileName().compare(QStringLiteral("iexplore.exe"), Qt::CaseInsensitive) == 0) {
            continue;
        }

        const QString key = normalizedExe.toLower();
        if (seenExeKeys->contains(key)) {
            continue;
        }
        seenExeKeys->insert(key);

        QString displayName = readRegString(root, fullSub);
        if (displayName.isEmpty()) {
            displayName = readRegString(root, fullSub + QStringLiteral(R"(\Capabilities)"), QStringLiteral("ApplicationName"));
        }
        if (displayName.isEmpty()) {
            displayName = fi.completeBaseName();
        }

        InstalledBrowser b;
        b.name = displayName;
        b.exePath = normalizedExe;
        b.family = CommandBuilder::detectBrowserFamily(normalizedExe);
        outList->append(b);
    }

    RegCloseKey(hBase);
}

} // namespace

QList<InstalledBrowser> BrowserDiscovery::discoverInstalledBrowsers()
{
    QList<InstalledBrowser> list;
    QSet<QString> seen;

    scanRoot(HKEY_LOCAL_MACHINE, &list, &seen);
    scanRoot(HKEY_CURRENT_USER, &list, &seen);

    std::sort(list.begin(), list.end(), [](const InstalledBrowser &a, const InstalledBrowser &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });

    return list;
}
