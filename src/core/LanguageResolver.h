#pragma once

#include <QString>
#include <QStringList>

class LanguageResolver {
public:
    static QString autoLanguageCode();
    static QString defaultFallbackLanguageCode();
    static QStringList supportedLanguageCodes();

    static QString resolveFromTag(const QString &bcp47OrLocaleName);
    static QString resolveSystemLanguage(const QStringList &uiLanguages,
                                         const QString &fallbackLocaleName = QString());
    static QString resolveEffectiveLanguage(const QString &configLanguage,
                                            const QStringList &uiLanguages,
                                            const QString &fallbackLocaleName = QString(),
                                            const QString &cliOverride = QString());

    static QString sanitizeConfigLanguage(const QString &raw);
    static bool isRtlLanguage(const QString &langCode);
    static QString preferredUiFontFamily(const QString &langCode);
};
