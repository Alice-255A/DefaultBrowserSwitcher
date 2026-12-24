#include "LanguageResolver.h"

#include <QLocale>

QString LanguageResolver::autoLanguageCode()
{
    return QStringLiteral("auto");
}

QString LanguageResolver::defaultFallbackLanguageCode()
{
    return QStringLiteral("en");
}

QStringList LanguageResolver::supportedLanguageCodes()
{
    return {
        QStringLiteral("en"),
        QStringLiteral("zh_CN"),
        QStringLiteral("zh_TW"),
        QStringLiteral("ar"),
        QStringLiteral("fr"),
        QStringLiteral("ru"),
        QStringLiteral("es")
    };
}

QString LanguageResolver::resolveFromTag(const QString &bcp47OrLocaleName)
{
    QString tag = bcp47OrLocaleName.trimmed();
    if (tag.isEmpty()) {
        return defaultFallbackLanguageCode();
    }

    // Strip encoding/modifier suffixes such as ".UTF-8" or "@euro"
    const int dotPos = tag.indexOf(QLatin1Char('.'));
    if (dotPos >= 0) {
        tag = tag.left(dotPos);
    }
    const int atPos = tag.indexOf(QLatin1Char('@'));
    if (atPos >= 0) {
        tag = tag.left(atPos);
    }

    tag.replace(QLatin1Char('_'), QLatin1Char('-'));
    const QStringList parts = tag.toLower().split(QLatin1Char('-'), Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        return defaultFallbackLanguageCode();
    }

    const QString primary = parts[0];

    if (primary == QStringLiteral("en")) {
        return QStringLiteral("en");
    }
    if (primary == QStringLiteral("ar")) {
        return QStringLiteral("ar");
    }
    if (primary == QStringLiteral("fr")) {
        return QStringLiteral("fr");
    }
    if (primary == QStringLiteral("ru")) {
        return QStringLiteral("ru");
    }
    if (primary == QStringLiteral("es")) {
        return QStringLiteral("es");
    }
    if (primary == QStringLiteral("zh")) {
        bool isTraditional = false;
        bool isSimplified = false;
        for (int i = 1; i < parts.size(); ++i) {
            const QString &sub = parts[i];
            if (sub == QStringLiteral("hant")
                || sub == QStringLiteral("tw")
                || sub == QStringLiteral("hk")
                || sub == QStringLiteral("mo")) {
                isTraditional = true;
            } else if (sub == QStringLiteral("hans")
                       || sub == QStringLiteral("cn")
                       || sub == QStringLiteral("sg")) {
                isSimplified = true;
            }
        }
        if (isTraditional) {
            return QStringLiteral("zh_TW");
        }
        if (isSimplified) {
            return QStringLiteral("zh_CN");
        }
        const QLocale loc(tag);
        if (loc.script() == QLocale::TraditionalHanScript) {
            return QStringLiteral("zh_TW");
        }
        return QStringLiteral("zh_CN");
    }

    return defaultFallbackLanguageCode();
}

QString LanguageResolver::resolveSystemLanguage(const QStringList &uiLanguages,
                                                const QString &fallbackLocaleName)
{
    for (const QString &lang : uiLanguages) {
        if (!lang.trimmed().isEmpty()) {
            return resolveFromTag(lang);
        }
    }

    if (!fallbackLocaleName.trimmed().isEmpty()) {
        return resolveFromTag(fallbackLocaleName);
    }

    return defaultFallbackLanguageCode();
}

QString LanguageResolver::resolveEffectiveLanguage(const QString &configLanguage,
                                                   const QStringList &uiLanguages,
                                                   const QString &fallbackLocaleName,
                                                   const QString &cliOverride)
{
    const QString cli = cliOverride.trimmed();
    if (!cli.isEmpty()) {
        if (cli.compare(autoLanguageCode(), Qt::CaseInsensitive) == 0) {
            return resolveSystemLanguage(uiLanguages, fallbackLocaleName);
        }
        return resolveFromTag(cli);
    }

    const QString cfg = configLanguage.trimmed();
    if (!cfg.isEmpty() && cfg.compare(autoLanguageCode(), Qt::CaseInsensitive) != 0) {
        return resolveFromTag(cfg);
    }

    return resolveSystemLanguage(uiLanguages, fallbackLocaleName);
}

QString LanguageResolver::sanitizeConfigLanguage(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty() || trimmed.compare(autoLanguageCode(), Qt::CaseInsensitive) == 0) {
        return autoLanguageCode();
    }
    return resolveFromTag(trimmed);
}

bool LanguageResolver::isRtlLanguage(const QString &langCode)
{
    return langCode == QStringLiteral("ar");
}

QString LanguageResolver::preferredUiFontFamily(const QString &langCode)
{
    if (langCode == QStringLiteral("zh_CN")) {
        return QStringLiteral("Microsoft YaHei UI");
    }
    if (langCode == QStringLiteral("zh_TW")) {
        return QStringLiteral("Microsoft JhengHei UI");
    }
    return QStringLiteral("Segoe UI");
}
