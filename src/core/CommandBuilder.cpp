#include "CommandBuilder.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

namespace {

bool containsUrlPlaceholder(const QString &args)
{
    static const QRegularExpression re(QStringLiteral(R"((?:^|[\s"'=])%1(?:$|[\s"']))"));
    return re.match(args).hasMatch();
}

bool containsSingleArgumentFlag(const QString &args)
{
    static const QRegularExpression re(
        QStringLiteral(R"((?:^|\s)--single-argument(?:$|\s))"),
        QRegularExpression::CaseInsensitiveOption);
    return re.match(args).hasMatch();
}

QString extractFlagValue(const QString &args, const QString &pattern)
{
    const QRegularExpression re(pattern, QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = re.match(args);
    if (!m.hasMatch()) {
        return {};
    }
    if (!m.captured(1).isEmpty()) {
        return m.captured(1).trimmed();
    }
    if (!m.captured(2).isEmpty()) {
        return m.captured(2).trimmed();
    }
    return {};
}

} // namespace

BrowserFamily CommandBuilder::detectBrowserFamily(const QString &exePath)
{
    const QString fileName = QFileInfo(exePath).fileName().toLower();

    static const QSet<QString> chromiumExes = {
        QStringLiteral("chrome.exe"),
        QStringLiteral("msedge.exe"),
        QStringLiteral("brave.exe"),
        QStringLiteral("vivaldi.exe"),
        QStringLiteral("opera.exe"),
        QStringLiteral("chromium.exe"),
        QStringLiteral("centbrowser.exe"),
        QStringLiteral("360chrome.exe"),
        QStringLiteral("360chromex.exe"),
        QStringLiteral("thorium.exe"),
        QStringLiteral("arc.exe"),
        QStringLiteral("qqbrowser.exe"),
        QStringLiteral("ungoogled-chromium.exe")
    };

    static const QSet<QString> firefoxExes = {
        QStringLiteral("firefox.exe"),
        QStringLiteral("librewolf.exe"),
        QStringLiteral("waterfox.exe"),
        QStringLiteral("floorp.exe"),
        QStringLiteral("zen.exe")
    };

    if (chromiumExes.contains(fileName)) {
        return BrowserFamily::Chromium;
    }
    if (firefoxExes.contains(fileName)) {
        return BrowserFamily::Firefox;
    }
    return BrowserFamily::Generic;
}

bool CommandBuilder::hasUnsafeControlChars(const QString &text)
{
    for (const QChar ch : text) {
        if (ch.unicode() < 0x20) {
            return true;
        }
    }
    return false;
}

bool CommandBuilder::validateExecutablePath(const QString &exePath,
                                            QString *outNormalized,
                                            QString *outError)
{
    QString text = exePath.trimmed();
    if (text.size() >= 2 && text.startsWith(QLatin1Char('"')) && text.endsWith(QLatin1Char('"'))) {
        text = text.mid(1, text.size() - 2).trimmed();
    }

    if (text.isEmpty()) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Target executable path is empty.");
        }
        return false;
    }

    if (hasUnsafeControlChars(text)) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Target executable path contains control characters and cannot be safely written to the registry.");
        }
        return false;
    }

    static const QRegularExpression forbiddenChars(QStringLiteral(R"(["%<>|?*])"));
    if (forbiddenChars.match(text).hasMatch()) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Target executable path contains invalid characters: %1").arg(text);
        }
        return false;
    }

    const QFileInfo fi(text);
    if (!fi.isAbsolute()) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Target executable path must be an absolute path: %1").arg(text);
        }
        return false;
    }

    const QString cleaned = QDir::toNativeSeparators(QDir::cleanPath(text));
    if (cleaned.size() <= 3 && cleaned.endsWith(QLatin1Char('\\'))) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Target executable path cannot be a drive root: %1").arg(cleaned);
        }
        return false;
    }

    if (!cleaned.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive)) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Shortcut target is not an executable (.exe): %1").arg(cleaned);
        }
        return false;
    }

    if (outNormalized) {
        *outNormalized = cleaned;
    }
    return true;
}

bool CommandBuilder::buildCommand(const QString &targetExe,
                                  const QString &rawArguments,
                                  BrowserFamily family,
                                  QString *outCommand,
                                  QString *outError)
{
    QString normalizedExe;
    if (!validateExecutablePath(targetExe, &normalizedExe, outError)) {
        return false;
    }

    const QString args = rawArguments.trimmed();
    if (hasUnsafeControlChars(args)) {
        if (outError) {
            *outError = QCoreApplication::translate("Core", "Shortcut arguments contain control characters and cannot be safely written to the registry.");
        }
        return false;
    }

    const QString quotedExe = QStringLiteral("\"%1\"").arg(normalizedExe);
    QString result;

    if (!args.isEmpty() && containsUrlPlaceholder(args)) {
        result = QStringLiteral("%1 %2").arg(quotedExe, args);
    } else {
        switch (family) {
        case BrowserFamily::Chromium:
            if (args.isEmpty()) {
                result = quotedExe + QStringLiteral(" --single-argument %1");
            } else if (containsSingleArgumentFlag(args)) {
                result = quotedExe + QLatin1Char(' ') + args + QStringLiteral(" %1");
            } else {
                result = quotedExe + QLatin1Char(' ') + args + QStringLiteral(" --single-argument %1");
            }
            break;

        case BrowserFamily::Firefox:
            if (args.isEmpty()) {
                result = quotedExe + QStringLiteral(" -url \"%1\"");
            } else {
                result = quotedExe + QLatin1Char(' ') + args + QStringLiteral(" -url \"%1\"");
            }
            break;

        case BrowserFamily::Generic:
        default:
            if (args.isEmpty()) {
                result = quotedExe + QStringLiteral(" \"%1\"");
            } else {
                result = quotedExe + QLatin1Char(' ') + args + QStringLiteral(" \"%1\"");
            }
            break;
        }
    }

    if (outCommand) {
        *outCommand = result;
    }
    return true;
}

QString CommandBuilder::normalizeCommandForMatch(const QString &command)
{
    QString text = command.trimmed();
    if (text.isEmpty()) {
        return {};
    }

    text.replace(QLatin1Char('/'), QLatin1Char('\\'));

    QString out;
    out.reserve(text.size());
    bool inQuotes = false;
    bool prevSpace = false;

    for (const QChar ch : text) {
        if (ch == QLatin1Char('"')) {
            inQuotes = !inQuotes;
            out.append(ch);
            prevSpace = false;
            continue;
        }
        if (!inQuotes && ch.isSpace()) {
            if (!prevSpace) {
                out.append(QLatin1Char(' '));
                prevSpace = true;
            }
            continue;
        }
        out.append(ch.toLower());
        prevSpace = false;
    }

    return out.trimmed();
}

bool CommandBuilder::commandsEquivalent(const QString &lhs, const QString &rhs)
{
    const QString a = lhs.trimmed();
    const QString b = rhs.trimmed();
    if (a.isEmpty() || b.isEmpty()) {
        return false;
    }
    if (a == b) {
        return true;
    }
    return normalizeCommandForMatch(a) == normalizeCommandForMatch(b);
}

void CommandBuilder::extractProfileHints(const QString &arguments,
                                         BrowserFamily family,
                                         QString *outHint,
                                         QString *outUserDataDir)
{
    if (outHint) {
        outHint->clear();
    }
    if (outUserDataDir) {
        outUserDataDir->clear();
    }

    const QString args = arguments.trimmed();
    if (args.isEmpty()) {
        return;
    }

    QStringList parts;

    const QString userDataDir = extractFlagValue(
        args, QStringLiteral(R"re(--user-data-dir=(?:"([^"]+)"|(\S+)))re"));
    if (!userDataDir.isEmpty()) {
        const QString nativeDir = QDir::toNativeSeparators(QDir::cleanPath(userDataDir));
        if (outUserDataDir) {
            *outUserDataDir = nativeDir;
        }
        parts << QCoreApplication::translate("Core", "Data Dir: %1").arg(nativeDir);
    }

    const QString profileDir = extractFlagValue(
        args, QStringLiteral(R"re(--profile-directory=(?:"([^"]+)"|(\S+)))re"));
    if (!profileDir.isEmpty()) {
        parts << QCoreApplication::translate("Core", "Profile: %1").arg(profileDir);
    }

    if (family == BrowserFamily::Firefox || parts.isEmpty()) {
        const QString ffProfilePath = extractFlagValue(
            args, QStringLiteral(R"re((?:^|\s)-profile\s+(?:"([^"]+)"|(\S+)))re"));
        if (!ffProfilePath.isEmpty()) {
            const QString nativeDir = QDir::toNativeSeparators(QDir::cleanPath(ffProfilePath));
            if (outUserDataDir && outUserDataDir->isEmpty()) {
                *outUserDataDir = nativeDir;
            }
            parts << QCoreApplication::translate("Core", "Profile Dir: %1").arg(nativeDir);
        }

        const QString ffProfileName = extractFlagValue(
            args, QStringLiteral(R"re((?:^|\s)-P\s+(?:"([^"]+)"|(\S+)))re"));
        if (!ffProfileName.isEmpty()) {
            parts << QCoreApplication::translate("Core", "Profile: %1").arg(ffProfileName);
        }
    }

    if (outHint) {
        if (!parts.isEmpty()) {
            *outHint = parts.join(QStringLiteral(" · "));
        } else {
            *outHint = QCoreApplication::translate("Core", "Args: %1").arg(args);
        }
    }
}
