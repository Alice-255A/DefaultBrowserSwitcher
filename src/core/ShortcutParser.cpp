#include "ShortcutParser.h"
#include "CommandBuilder.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <iterator>

#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>

namespace {

class ScopedComInit {
public:
    ScopedComInit()
    {
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        if (hr == S_OK || hr == S_FALSE) {
            m_shouldUninit = true;
            m_ok = true;
        } else if (hr == RPC_E_CHANGED_MODE) {
            m_ok = true;
        }
    }

    ~ScopedComInit()
    {
        if (m_shouldUninit) {
            CoUninitialize();
        }
    }

    bool ok() const { return m_ok; }

private:
    bool m_shouldUninit = false;
    bool m_ok = false;
};

QString expandEnvVars(const QString &input)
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
    const DWORD written = ExpandEnvironmentStringsW(src.c_str(), dst.data(), needed);
    if (written == 0) {
        return input;
    }

    return QString::fromWCharArray(dst.c_str());
}

QString extractTargetFromShellLink(IShellLinkW *link)
{
    wchar_t pathBuf[MAX_PATH * 4] = {};

    if (SUCCEEDED(link->GetPath(pathBuf, static_cast<int>(std::size(pathBuf)), nullptr, SLGP_RAWPATH))
        && pathBuf[0] != L'\0') {
        return expandEnvVars(QString::fromWCharArray(pathBuf));
    }

    IShellLinkDataList *dataList = nullptr;
    if (SUCCEEDED(link->QueryInterface(IID_IShellLinkDataList, reinterpret_cast<void **>(&dataList)))
        && dataList != nullptr) {
        void *block = nullptr;
        if (SUCCEEDED(dataList->CopyDataBlock(EXP_SZ_LINK_SIG, &block)) && block != nullptr) {
            const auto *szLink = reinterpret_cast<const EXP_SZ_LINK *>(block);
            QString rawTarget;
            if (szLink->swzTarget[0] != L'\0') {
                rawTarget = QString::fromWCharArray(szLink->swzTarget);
            } else if (szLink->szTarget[0] != '\0') {
                rawTarget = QString::fromLocal8Bit(szLink->szTarget);
            }
            LocalFree(block);
            dataList->Release();
            if (!rawTarget.isEmpty()) {
                return expandEnvVars(rawTarget);
            }
        } else {
            dataList->Release();
        }
    }

    pathBuf[0] = L'\0';
    if (SUCCEEDED(link->GetPath(pathBuf, static_cast<int>(std::size(pathBuf)), nullptr, 0))
        && pathBuf[0] != L'\0') {
        return expandEnvVars(QString::fromWCharArray(pathBuf));
    }

    PIDLIST_ABSOLUTE pidl = nullptr;
    if (SUCCEEDED(link->GetIDList(&pidl)) && pidl != nullptr) {
        pathBuf[0] = L'\0';
        const BOOL ok = SHGetPathFromIDListW(pidl, pathBuf);
        CoTaskMemFree(pidl);
        if (ok && pathBuf[0] != L'\0') {
            return expandEnvVars(QString::fromWCharArray(pathBuf));
        }
    }

    return {};
}

QString sanitizeDescription(QString desc)
{
    desc.replace(QLatin1Char('\r'), QLatin1Char(' '));
    desc.replace(QLatin1Char('\n'), QLatin1Char(' '));
    desc = desc.trimmed();
    if (desc.size() > 240) {
        desc = desc.left(240);
    }
    return desc;
}

} // namespace

ShortcutEntry ShortcutParser::parseShortcut(const QString &lnkPath)
{
    ShortcutEntry entry;
    const QFileInfo fi(lnkPath);
    entry.lnkPath = QDir::toNativeSeparators(QDir::cleanPath(fi.absoluteFilePath()));
    entry.displayName = fi.completeBaseName();

    const DWORD attrs = GetFileAttributesW(entry.lnkPath.toStdWString().c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        entry.valid = false;
        entry.validationMessage = QCoreApplication::translate("Core", "Shortcut file does not exist.");
        return entry;
    }

    if (fi.suffix().compare(QStringLiteral("lnk"), Qt::CaseInsensitive) != 0) {
        entry.valid = false;
        entry.validationMessage = QCoreApplication::translate("Core", "Not a Windows shortcut (.lnk) file.");
        return entry;
    }

    ScopedComInit com;
    if (!com.ok()) {
        entry.valid = false;
        entry.validationMessage = QCoreApplication::translate("Core", "COM initialization failed; cannot parse shortcut.");
        return entry;
    }

    IShellLinkW *shellLink = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink,
                                  nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW,
                                  reinterpret_cast<void **>(&shellLink));
    if (FAILED(hr) || shellLink == nullptr) {
        entry.valid = false;
        entry.validationMessage = QCoreApplication::translate("Core", "Failed to create ShellLink COM object.");
        return entry;
    }

    IPersistFile *persistFile = nullptr;
    hr = shellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void **>(&persistFile));
    if (FAILED(hr) || persistFile == nullptr) {
        shellLink->Release();
        entry.valid = false;
        entry.validationMessage = QCoreApplication::translate("Core", "Failed to acquire IPersistFile interface.");
        return entry;
    }

    const std::wstring wPath = entry.lnkPath.toStdWString();
    hr = persistFile->Load(wPath.c_str(), STGM_READ);
    persistFile->Release();

    if (FAILED(hr)) {
        shellLink->Release();
        entry.valid = false;
        entry.validationMessage = QCoreApplication::translate("Core", "Shortcut file is unreadable or corrupted.");
        return entry;
    }

    entry.targetExe = extractTargetFromShellLink(shellLink);

    wchar_t argsBuf[4096] = {};
    if (SUCCEEDED(shellLink->GetArguments(argsBuf, static_cast<int>(std::size(argsBuf))))) {
        entry.arguments = QString::fromWCharArray(argsBuf).trimmed();
    }

    wchar_t workBuf[MAX_PATH * 2] = {};
    if (SUCCEEDED(shellLink->GetWorkingDirectory(workBuf, static_cast<int>(std::size(workBuf))))) {
        entry.workingDir = expandEnvVars(QString::fromWCharArray(workBuf).trimmed());
    }

    wchar_t descBuf[1024] = {};
    if (SUCCEEDED(shellLink->GetDescription(descBuf, static_cast<int>(std::size(descBuf))))) {
        entry.description = QString::fromWCharArray(descBuf).trimmed();
    }

    wchar_t iconBuf[MAX_PATH * 2] = {};
    int iconIndex = 0;
    if (SUCCEEDED(shellLink->GetIconLocation(iconBuf, static_cast<int>(std::size(iconBuf)), &iconIndex))) {
        entry.iconLocation = expandEnvVars(QString::fromWCharArray(iconBuf).trimmed());
        entry.iconIndex = iconIndex;
    }

    shellLink->Release();

    if (entry.targetExe.isEmpty()) {
        entry.valid = false;
        entry.validationMessage = QCoreApplication::translate("Core", "Shortcut does not point to a valid local executable.");
        return entry;
    }

    QString normalizedExe;
    QString err;
    if (!CommandBuilder::validateExecutablePath(entry.targetExe, &normalizedExe, &err)) {
        entry.valid = false;
        entry.validationMessage = err;
        return entry;
    }

    entry.targetExe = normalizedExe;
    entry.browserFamily = CommandBuilder::detectBrowserFamily(entry.targetExe);
    CommandBuilder::extractProfileHints(entry.arguments,
                                        entry.browserFamily,
                                        &entry.profileHint,
                                        &entry.userDataDir);

    const QFileInfo exeInfo(entry.targetExe);
    if (!exeInfo.exists() || !exeInfo.isFile()) {
        entry.valid = false;
        entry.validationMessage = QCoreApplication::translate("Core", "Target executable does not exist: %1").arg(entry.targetExe);
        return entry;
    }

    if (!CommandBuilder::buildCommand(entry.targetExe,
                                      entry.arguments,
                                      entry.browserFamily,
                                      &entry.generatedCommand,
                                      &err)) {
        entry.valid = false;
        entry.validationMessage = err;
        return entry;
    }

    entry.valid = true;
    return entry;
}

bool ShortcutParser::writeShortcut(const QString &lnkPath,
                                   const ShortcutWriteSpec &spec,
                                   QString *outError)
{
    QString normalizedExe;
    if (!CommandBuilder::validateExecutablePath(spec.targetExe, &normalizedExe, outError)) {
        return false;
    }

    const QFileInfo exeInfo(normalizedExe);
    if (!exeInfo.exists() || !exeInfo.isFile()) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Target executable does not exist: %1").arg(normalizedExe);
        }
        return false;
    }

    const QString args = spec.arguments.trimmed();
    if (CommandBuilder::hasUnsafeControlChars(args)) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Launch arguments contain invalid control characters.");
        }
        return false;
    }

    QString workingDir = spec.workingDir.trimmed();
    if (workingDir.isEmpty()) {
        workingDir = QDir::toNativeSeparators(exeInfo.absolutePath());
    } else {
        workingDir = QDir::toNativeSeparators(QDir::cleanPath(workingDir));
    }

    QString iconLocation = spec.iconLocation.trimmed();
    int iconIndex = spec.iconIndex;
    if (iconLocation.isEmpty()) {
        iconLocation = normalizedExe;
        iconIndex = 0;
    } else {
        iconLocation = QDir::toNativeSeparators(QDir::cleanPath(iconLocation));
    }

    const QString cleanLnkPath = QDir::toNativeSeparators(QDir::cleanPath(QFileInfo(lnkPath).absoluteFilePath()));
    const QDir parentDir = QFileInfo(cleanLnkPath).absoluteDir();
    if (!parentDir.exists() && !parentDir.mkpath(QStringLiteral("."))) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Failed to create built-in shortcuts folder: %1").arg(parentDir.absolutePath());
        }
        return false;
    }

    ScopedComInit com;
    if (!com.ok()) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "COM initialization failed; cannot create shortcut.");
        }
        return false;
    }

    IShellLinkW *shellLink = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink,
                                  nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW,
                                  reinterpret_cast<void **>(&shellLink));
    if (FAILED(hr) || shellLink == nullptr) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Failed to create ShellLink COM object.");
        }
        return false;
    }

    const std::wstring wExe = normalizedExe.toStdWString();
    const std::wstring wArgs = args.toStdWString();
    const std::wstring wWork = workingDir.toStdWString();
    const std::wstring wDesc = sanitizeDescription(spec.description).toStdWString();
    const std::wstring wIcon = iconLocation.toStdWString();

    hr = shellLink->SetPath(wExe.c_str());
    if (SUCCEEDED(hr)) {
        hr = shellLink->SetArguments(wArgs.c_str());
    }
    if (SUCCEEDED(hr)) {
        hr = shellLink->SetWorkingDirectory(wWork.c_str());
    }
    if (SUCCEEDED(hr) && !wDesc.empty()) {
        hr = shellLink->SetDescription(wDesc.c_str());
    }
    if (SUCCEEDED(hr)) {
        hr = shellLink->SetIconLocation(wIcon.c_str(), iconIndex);
    }

    if (FAILED(hr)) {
        shellLink->Release();
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Failed to set shortcut properties (HRESULT=0x%1).")
                            .arg(static_cast<quint32>(hr), 8, 16, QLatin1Char('0'));
        }
        return false;
    }

    IPersistFile *persistFile = nullptr;
    hr = shellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void **>(&persistFile));
    if (FAILED(hr) || persistFile == nullptr) {
        shellLink->Release();
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Failed to acquire IPersistFile interface.");
        }
        return false;
    }

    const std::wstring wOutPath = cleanLnkPath.toStdWString();
    hr = persistFile->Save(wOutPath.c_str(), TRUE);
    persistFile->Release();
    shellLink->Release();

    if (FAILED(hr)) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Failed to save shortcut file: %1 (HRESULT=0x%2)")
                            .arg(cleanLnkPath)
                            .arg(static_cast<quint32>(hr), 8, 16, QLatin1Char('0'));
        }
        return false;
    }

    return true;
}
