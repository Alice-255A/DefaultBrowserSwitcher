#include "LocalizationManager.h"
#include "LanguageResolver.h"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QLibraryInfo>
#include <QLocale>

QString LocalizationManager::applyPreference(const QString &configLanguage,
                                             const QString &cliOverride)
{
    const QLocale sys = QLocale::system();
    const QString lang = LanguageResolver::resolveEffectiveLanguage(
        configLanguage,
        sys.uiLanguages(),
        sys.bcp47Name().isEmpty() ? sys.name() : sys.bcp47Name(),
        cliOverride);

    if (m_appInstalled) {
        qApp->removeTranslator(&m_appTranslator);
        m_appInstalled = false;
    }
    if (m_qtInstalled) {
        qApp->removeTranslator(&m_qtTranslator);
        m_qtInstalled = false;
    }

    // Load Qt's built-in translations for standard dialogs and context menus
    const QString qtFile = QStringLiteral("qtbase_%1").arg(lang);
    const QString localTransDir = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("translations"));
    const QString sdkTransDir = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    if (m_qtTranslator.load(qtFile, localTransDir) || m_qtTranslator.load(qtFile, sdkTransDir)) {
        qApp->installTranslator(&m_qtTranslator);
        m_qtInstalled = true;
    }

    // Load embedded application translation (English is the built-in source language)
    if (lang != QStringLiteral("en")) {
        const QString resPath = QStringLiteral(":/i18n/app_%1.qm").arg(lang);
        if (m_appTranslator.load(resPath)) {
            qApp->installTranslator(&m_appTranslator);
            m_appInstalled = true;
        }
    }

    m_effectiveLanguage = lang;

    QFont font(LanguageResolver::preferredUiFontFamily(lang), 9);
    qApp->setFont(font);
    qApp->setLayoutDirection(LanguageResolver::isRtlLanguage(lang) ? Qt::RightToLeft : Qt::LeftToRight);
    qApp->setApplicationDisplayName(
        QCoreApplication::translate("MainWindow", "Default Browser Shortcut Switcher"));

    return m_effectiveLanguage;
}
