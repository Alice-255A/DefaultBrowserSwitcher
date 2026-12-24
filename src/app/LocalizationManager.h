#pragma once

#include <QString>
#include <QTranslator>

class LocalizationManager {
public:
    LocalizationManager() = default;

    QString applyPreference(const QString &configLanguage,
                            const QString &cliOverride = QString());

    QString effectiveLanguage() const { return m_effectiveLanguage; }

private:
    QTranslator m_qtTranslator;
    QTranslator m_appTranslator;
    bool m_qtInstalled = false;
    bool m_appInstalled = false;
    QString m_effectiveLanguage = QStringLiteral("en");
};
