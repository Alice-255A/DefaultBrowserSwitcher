#include "RegistryBackend.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <vector>

#include <windows.h>
#include <shlobj.h>

namespace {

QString winErrorMessage(LONG code)
{
    wchar_t *buf = nullptr;
    const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
    const DWORD len = FormatMessageW(flags,
                                     nullptr,
                                     static_cast<DWORD>(code),
                                     MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                                     reinterpret_cast<LPWSTR>(&buf),
                                     0,
                                     nullptr);
    QString msg;
    if (len > 0 && buf != nullptr) {
        msg = QString::fromWCharArray(buf, static_cast<int>(len)).trimmed();
        LocalFree(buf);
    }
    if (msg.isEmpty()) {
        msg = QCoreApplication::translate("Core", "Windows error code %1").arg(code);
    }
    return msg;
}

QString regTypeToKind(DWORD type)
{
    switch (type) {
    case REG_SZ:
        return QStringLiteral("String");
    case REG_EXPAND_SZ:
        return QStringLiteral("ExpandString");
    case REG_DWORD:
        return QStringLiteral("DWord");
    case REG_QWORD:
        return QStringLiteral("QWord");
    case REG_BINARY:
        return QStringLiteral("Binary");
    case REG_MULTI_SZ:
        return QStringLiteral("MultiString");
    default:
        return QStringLiteral("Type_%1").arg(type);
    }
}

RegistryValueInfo queryValueInfo(HKEY root, const QString &subKey, const QString &valueName)
{
    RegistryValueInfo info;
    HKEY hKey = nullptr;
    const std::wstring wSubKey = subKey.toStdWString();
    const LONG openRes = RegOpenKeyExW(root, wSubKey.c_str(), 0, KEY_QUERY_VALUE, &hKey);
    if (openRes != ERROR_SUCCESS) {
        return info;
    }

    info.keyExists = true;

    const std::wstring wValueName = valueName.toStdWString();
    DWORD type = 0;
    DWORD cbData = 0;
    const LONG sizeRes = RegQueryValueExW(hKey, wValueName.c_str(), nullptr, &type, nullptr, &cbData);
    if (sizeRes != ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return info;
    }

    info.valueExists = true;
    info.valueKind = regTypeToKind(type);

    if (type == REG_SZ || type == REG_EXPAND_SZ) {
        const size_t wcharCount = (cbData / sizeof(wchar_t)) + 2;
        std::vector<wchar_t> buffer(wcharCount, L'\0');
        DWORD actualBytes = cbData;
        if (RegQueryValueExW(hKey,
                             wValueName.c_str(),
                             nullptr,
                             &type,
                             reinterpret_cast<LPBYTE>(buffer.data()),
                             &actualBytes) == ERROR_SUCCESS) {
            info.value = QString::fromWCharArray(buffer.data());
        }
    }

    RegCloseKey(hKey);
    return info;
}

} // namespace

bool WinRegistryBackend::readDefaultUrlProgId(const QString &protocol,
                                              QString *outProgId,
                                              QString *outSource,
                                              QString *outError) const
{
    struct Candidate {
        QString subKey;
        QString source;
    };

    const QList<Candidate> candidates = {
        { QStringLiteral(R"(Software\Microsoft\Windows\Shell\Associations\UrlAssociations\%1\UserChoiceLatest\ProgId)").arg(protocol),
          QStringLiteral(R"(UserChoiceLatest\ProgId)") },
        { QStringLiteral(R"(Software\Microsoft\Windows\Shell\Associations\UrlAssociations\%1\UserChoiceLatest)").arg(protocol),
          QStringLiteral("UserChoiceLatest") },
        { QStringLiteral(R"(Software\Microsoft\Windows\Shell\Associations\UrlAssociations\%1\UserChoice)").arg(protocol),
          QStringLiteral("UserChoice") }
    };

    QString foundProgId;
    QString foundSource;

    for (const auto &c : candidates) {
        const RegistryValueInfo info = queryValueInfo(HKEY_CURRENT_USER, c.subKey, QStringLiteral("ProgId"));
        if (info.valueExists && info.isStringType() && !info.value.trimmed().isEmpty()) {
            foundProgId = info.value.trimmed();
            foundSource = c.source;
            break;
        }
    }

    if (foundProgId.isEmpty()) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to read default browser ProgId for %1. Please select a default browser in Windows Settings first.").arg(protocol);
        }
        return false;
    }

    static const QRegularExpression validProgIdRe(QStringLiteral(R"(^[A-Za-z0-9._-]+$)"));
    if (!validProgIdRe.match(foundProgId).hasMatch()) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "ProgId for %1 contains invalid characters: %2").arg(protocol, foundProgId);
        }
        return false;
    }

    if (outProgId) {
        *outProgId = foundProgId;
    }
    if (outSource) {
        *outSource = foundSource;
    }
    return true;
}

QString WinRegistryBackend::readEffectiveCommand(const QString &progId) const
{
    const QString subKey = QStringLiteral(R"(%1\shell\open\command)").arg(progId);
    const RegistryValueInfo info = queryValueInfo(HKEY_CLASSES_ROOT, subKey, QString());
    if (!info.valueExists || !info.isStringType()) {
        return {};
    }
    return info.value;
}

QString WinRegistryBackend::readHklmCommand(const QString &progId) const
{
    const QString subKey = QStringLiteral(R"(Software\Classes\%1\shell\open\command)").arg(progId);
    const RegistryValueInfo info = queryValueInfo(HKEY_LOCAL_MACHINE, subKey, QString());
    if (!info.valueExists || !info.isStringType()) {
        return {};
    }
    return info.value;
}

bool WinRegistryBackend::readDelegateExecute(const QString &progId, QString *outValue) const
{
    const QString subKey = QStringLiteral(R"(%1\shell\open\command)").arg(progId);
    const RegistryValueInfo info = queryValueInfo(HKEY_CLASSES_ROOT, subKey, QStringLiteral("DelegateExecute"));
    if (info.valueExists && info.isStringType() && !info.value.trimmed().isEmpty()) {
        if (outValue) {
            *outValue = info.value.trimmed();
        }
        return true;
    }
    return false;
}

RegistryValueInfo WinRegistryBackend::readHkcuDefaultValue(const QString &relativeKey) const
{
    return queryValueInfo(HKEY_CURRENT_USER, relativeKey, QString());
}

bool WinRegistryBackend::hkcuKeyExists(const QString &relativeKey) const
{
    HKEY hKey = nullptr;
    const std::wstring wSubKey = relativeKey.toStdWString();
    const LONG res = RegOpenKeyExW(HKEY_CURRENT_USER, wSubKey.c_str(), 0, KEY_QUERY_VALUE, &hKey);
    if (res == ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return true;
    }
    return false;
}

bool WinRegistryBackend::setHkcuDefaultValue(const QString &relativeKey,
                                             const QString &value,
                                             const QString &kind,
                                             QString *outError)
{
    HKEY hKey = nullptr;
    const std::wstring wSubKey = relativeKey.toStdWString();
    const LONG createRes = RegCreateKeyExW(HKEY_CURRENT_USER,
                                           wSubKey.c_str(),
                                           0,
                                           nullptr,
                                           REG_OPTION_NON_VOLATILE,
                                           KEY_SET_VALUE,
                                           nullptr,
                                           &hKey,
                                           nullptr);
    if (createRes != ERROR_SUCCESS) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to open or create registry key HKCU\\%1: %2")
                            .arg(relativeKey, winErrorMessage(createRes));
        }
        return false;
    }

    const DWORD regType = (kind == QStringLiteral("ExpandString")) ? REG_EXPAND_SZ : REG_SZ;
    const std::wstring wVal = value.toStdWString();
    const DWORD cbData = static_cast<DWORD>((wVal.size() + 1) * sizeof(wchar_t));
    const LONG setRes = RegSetValueExW(hKey,
                                       L"",
                                       0,
                                       regType,
                                       reinterpret_cast<const BYTE *>(wVal.c_str()),
                                       cbData);
    RegCloseKey(hKey);

    if (setRes != ERROR_SUCCESS) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to write registry key HKCU\\%1: %2")
                            .arg(relativeKey, winErrorMessage(setRes));
        }
        return false;
    }
    return true;
}

bool WinRegistryBackend::deleteHkcuDefaultValue(const QString &relativeKey, QString *outError)
{
    HKEY hKey = nullptr;
    const std::wstring wSubKey = relativeKey.toStdWString();
    const LONG openRes = RegOpenKeyExW(HKEY_CURRENT_USER, wSubKey.c_str(), 0, KEY_SET_VALUE, &hKey);
    if (openRes == ERROR_FILE_NOT_FOUND) {
        return true;
    }
    if (openRes != ERROR_SUCCESS) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to open registry key HKCU\\%1: %2")
                            .arg(relativeKey, winErrorMessage(openRes));
        }
        return false;
    }

    const LONG delRes = RegDeleteValueW(hKey, L"");
    RegCloseKey(hKey);

    if (delRes != ERROR_SUCCESS && delRes != ERROR_FILE_NOT_FOUND) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to delete registry default value HKCU\\%1: %2")
                            .arg(relativeKey, winErrorMessage(delRes));
        }
        return false;
    }
    return true;
}

bool WinRegistryBackend::deleteHkcuKeyIfEmpty(const QString &relativeKey, QString *outError)
{
    HKEY hKey = nullptr;
    const std::wstring wSubKey = relativeKey.toStdWString();
    const LONG openRes = RegOpenKeyExW(HKEY_CURRENT_USER,
                                       wSubKey.c_str(),
                                       0,
                                       KEY_QUERY_VALUE | KEY_ENUMERATE_SUB_KEYS,
                                       &hKey);
    if (openRes == ERROR_FILE_NOT_FOUND) {
        return true;
    }
    if (openRes != ERROR_SUCCESS) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to query registry key HKCU\\%1: %2")
                            .arg(relativeKey, winErrorMessage(openRes));
        }
        return false;
    }

    DWORD subKeyCount = 0;
    DWORD valueCount = 0;
    const LONG infoRes = RegQueryInfoKeyW(hKey,
                                          nullptr, nullptr, nullptr,
                                          &subKeyCount, nullptr, nullptr,
                                          &valueCount, nullptr, nullptr,
                                          nullptr, nullptr);
    RegCloseKey(hKey);

    if (infoRes != ERROR_SUCCESS) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to get registry key info HKCU\\%1: %2")
                            .arg(relativeKey, winErrorMessage(infoRes));
        }
        return false;
    }

    if (subKeyCount > 0 || valueCount > 0) {
        return true;
    }

    const LONG delRes = RegDeleteKeyW(HKEY_CURRENT_USER, wSubKey.c_str());
    if (delRes != ERROR_SUCCESS && delRes != ERROR_FILE_NOT_FOUND) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Unable to delete empty registry key HKCU\\%1: %2")
                            .arg(relativeKey, winErrorMessage(delRes));
        }
        return false;
    }
    return true;
}

void WinRegistryBackend::notifyAssociationChanged()
{
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
