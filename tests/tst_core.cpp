#include "BrowserDiscovery.h"
#include "BrowserSwitchService.h"
#include "CommandBuilder.h"
#include "LanguageResolver.h"
#include "RegistryBackend.h"
#include "ShortcutParser.h"
#include "StateStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QSet>
#include <QTemporaryDir>
#include <QTranslator>
#include <QtTest>

#include <windows.h>

namespace {

class MockRegistryBackend : public IRegistryBackend {
public:
    struct ProgEntry {
        QString progId;
        QString source = QStringLiteral("UserChoice");
    };

    struct HkcuKeyData {
        bool hasDefault = false;
        QString defaultValue;
        QString defaultKind = QStringLiteral("String");
        int extraValues = 0;
    };

    QMap<QString, ProgEntry> urlChoices;
    QMap<QString, QString> hklmCommands;
    QMap<QString, QString> delegateExecutes;
    QMap<QString, HkcuKeyData> hkcuKeys;
    int notifyCount = 0;

    static QString normKey(const QString &k) { return k.toLower(); }

    void ensureAncestors(const QString &relativeKey)
    {
        const QStringList parts = relativeKey.split(QLatin1Char('\\'), Qt::SkipEmptyParts);
        QString cur;
        for (const QString &p : parts) {
            cur = cur.isEmpty() ? p : (cur + QLatin1Char('\\') + p);
            const QString nk = normKey(cur);
            if (!hkcuKeys.contains(nk)) {
                hkcuKeys.insert(nk, HkcuKeyData{});
            }
        }
    }

    bool readDefaultUrlProgId(const QString &protocol,
                              QString *outProgId,
                              QString *outSource,
                              QString *outError) const override
    {
        if (!urlChoices.contains(protocol)) {
            if (outError) {
                *outError = QStringLiteral("Missing protocol %1").arg(protocol);
            }
            return false;
        }
        const ProgEntry e = urlChoices.value(protocol);
        if (outProgId) {
            *outProgId = e.progId;
        }
        if (outSource) {
            *outSource = e.source;
        }
        return true;
    }

    QString readEffectiveCommand(const QString &progId) const override
    {
        const QString hkcuPath = normKey(QStringLiteral(R"(Software\Classes\%1\shell\open\command)").arg(progId));
        if (hkcuKeys.contains(hkcuPath) && hkcuKeys.value(hkcuPath).hasDefault) {
            return hkcuKeys.value(hkcuPath).defaultValue;
        }
        return hklmCommands.value(progId.toLower());
    }

    QString readHklmCommand(const QString &progId) const override
    {
        return hklmCommands.value(progId.toLower());
    }

    bool readDelegateExecute(const QString &progId, QString *outValue) const override
    {
        const QString val = delegateExecutes.value(progId.toLower());
        if (val.isEmpty()) {
            return false;
        }
        if (outValue) {
            *outValue = val;
        }
        return true;
    }

    RegistryValueInfo readHkcuDefaultValue(const QString &relativeKey) const override
    {
        RegistryValueInfo info;
        const QString nk = normKey(relativeKey);
        if (!hkcuKeys.contains(nk)) {
            return info;
        }
        const HkcuKeyData d = hkcuKeys.value(nk);
        info.keyExists = true;
        info.valueExists = d.hasDefault;
        if (d.hasDefault) {
            info.value = d.defaultValue;
            info.valueKind = d.defaultKind;
        }
        return info;
    }

    bool hkcuKeyExists(const QString &relativeKey) const override
    {
        return hkcuKeys.contains(normKey(relativeKey));
    }

    bool setHkcuDefaultValue(const QString &relativeKey,
                             const QString &value,
                             const QString &kind,
                             QString *outError) override
    {
        Q_UNUSED(outError);
        ensureAncestors(relativeKey);
        HkcuKeyData &d = hkcuKeys[normKey(relativeKey)];
        d.hasDefault = true;
        d.defaultValue = value;
        d.defaultKind = kind.isEmpty() ? QStringLiteral("String") : kind;
        return true;
    }

    bool deleteHkcuDefaultValue(const QString &relativeKey, QString *outError) override
    {
        Q_UNUSED(outError);
        const QString nk = normKey(relativeKey);
        if (hkcuKeys.contains(nk)) {
            hkcuKeys[nk].hasDefault = false;
            hkcuKeys[nk].defaultValue.clear();
        }
        return true;
    }

    bool deleteHkcuKeyIfEmpty(const QString &relativeKey, QString *outError) override
    {
        Q_UNUSED(outError);
        const QString nk = normKey(relativeKey);
        if (!hkcuKeys.contains(nk)) {
            return true;
        }
        const HkcuKeyData d = hkcuKeys.value(nk);
        if (d.hasDefault || d.extraValues > 0) {
            return true;
        }
        const QString prefix = nk + QLatin1Char('\\');
        for (auto it = hkcuKeys.cbegin(); it != hkcuKeys.cend(); ++it) {
            if (it.key().startsWith(prefix)) {
                return true;
            }
        }
        hkcuKeys.remove(nk);
        return true;
    }

    void notifyAssociationChanged() override
    {
        ++notifyCount;
    }
};

ShortcutEntry makeValidEntry(const QString &id,
                             const QString &name,
                             const QString &lnkPath,
                             const QString &exe,
                             const QString &args)
{
    ShortcutEntry e;
    e.id = id;
    e.customName = name;
    e.displayName = name;
    e.lnkPath = lnkPath;
    e.targetExe = exe;
    e.arguments = args;
    e.browserFamily = CommandBuilder::detectBrowserFamily(exe);
    QString err;
    e.valid = CommandBuilder::buildCommand(exe, args, e.browserFamily, &e.generatedCommand, &err);
    return e;
}

QString pickExistingBrowserExe()
{
    const QStringList candidates = {
        QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)"),
        QStringLiteral(R"(C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe)"),
        QStringLiteral(R"(C:\Program Files\Mozilla Firefox\firefox.exe)"),
        QStringLiteral(R"(C:\Windows\System32\notepad.exe)")
    };
    for (const QString &p : candidates) {
        if (QFileInfo::exists(p)) {
            return p;
        }
    }
    return {};
}

bool rawLnkExists(const QString &path)
{
    const DWORD attrs = GetFileAttributesW(QDir::toNativeSeparators(path).toStdWString().c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

} // namespace

class CoreTest : public QObject {
    Q_OBJECT

private slots:
    void testCommandBuilderChromium();
    void testCommandBuilderFirefoxAndGeneric();
    void testCommandEquivalenceAndProfileHints();
    void testStateStoreLegacyPs1Compatibility();
    void testServiceApplyReapplyAndRevert();
    void testServiceRestoreExistingExpandString();
    void testServiceBlockingHandlers();
    void testServiceUnmanagedOverrideAndTamper();
    void testShortcutWriteAndParseRoundTrip();
    void testCatalogGroupsAndRemarks();
    void testCatalogCustomNameAndCrud();
    void testImportExternalShortcutsIntoBuiltinCatalog();
    void testBrowserDiscovery();
    void testLanguageResolverAndQmTranslations();
};

void CoreTest::testCommandBuilderChromium()
{
    QString cmd;
    QString err;

    QVERIFY(CommandBuilder::buildCommand(
        QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)"),
        QStringLiteral(R"(--user-data-dir="C:\BrowserProfiles\Work")"),
        BrowserFamily::Chromium,
        &cmd,
        &err));
    QCOMPARE(cmd,
             QStringLiteral(R"("C:\Program Files\Google\Chrome\Application\chrome.exe" --user-data-dir="C:\BrowserProfiles\Work" --single-argument %1)"));

    QVERIFY(CommandBuilder::buildCommand(
        QStringLiteral(R"(C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe)"),
        QString(),
        BrowserFamily::Chromium,
        &cmd,
        &err));
    QCOMPARE(cmd,
             QStringLiteral(R"("C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe" --single-argument %1)"));

    QVERIFY(CommandBuilder::buildCommand(
        QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)"),
        QStringLiteral(R"(--profile-directory="Profile 1" --single-argument)"),
        BrowserFamily::Chromium,
        &cmd,
        &err));
    QCOMPARE(cmd,
             QStringLiteral(R"("C:\Program Files\Google\Chrome\Application\chrome.exe" --profile-directory="Profile 1" --single-argument %1)"));

    QVERIFY(CommandBuilder::buildCommand(
        QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)"),
        QStringLiteral(R"(--user-data-dir="D:\C1" --single-argument %1)"),
        BrowserFamily::Chromium,
        &cmd,
        &err));
    QCOMPARE(cmd,
             QStringLiteral(R"("C:\Program Files\Google\Chrome\Application\chrome.exe" --user-data-dir="D:\C1" --single-argument %1)"));
}

void CoreTest::testCommandBuilderFirefoxAndGeneric()
{
    QString cmd;
    QString err;

    QCOMPARE(CommandBuilder::detectBrowserFamily(QStringLiteral(R"(C:\Program Files\Mozilla Firefox\firefox.exe)")),
             BrowserFamily::Firefox);

    QVERIFY(CommandBuilder::buildCommand(
        QStringLiteral(R"(C:\Program Files\Mozilla Firefox\firefox.exe)"),
        QStringLiteral(R"(-P "work")"),
        BrowserFamily::Firefox,
        &cmd,
        &err));
    QCOMPARE(cmd, QStringLiteral(R"("C:\Program Files\Mozilla Firefox\firefox.exe" -P "work" -url "%1")"));
    QVERIFY(!cmd.contains(QStringLiteral("-osint")));

    QCOMPARE(CommandBuilder::detectBrowserFamily(QStringLiteral(R"(D:\Apps\MyBrowser\mybrowser.exe)")),
             BrowserFamily::Generic);
    QVERIFY(CommandBuilder::buildCommand(
        QStringLiteral(R"(D:\Apps\MyBrowser\mybrowser.exe)"),
        QStringLiteral("--incognito"),
        BrowserFamily::Generic,
        &cmd,
        &err));
    QCOMPARE(cmd, QStringLiteral(R"("D:\Apps\MyBrowser\mybrowser.exe" --incognito "%1")"));

    QVERIFY(!CommandBuilder::buildCommand(QStringLiteral("relative\\chrome.exe"), QString(), BrowserFamily::Chromium, &cmd, &err));
    QVERIFY(!CommandBuilder::buildCommand(QStringLiteral(R"(C:\Tools\script.bat)"), QString(), BrowserFamily::Generic, &cmd, &err));
    QVERIFY(!CommandBuilder::buildCommand(QStringLiteral(R"(C:\Tools\chrome.exe)"), QStringLiteral("--bad\narg"), BrowserFamily::Chromium, &cmd, &err));
}

void CoreTest::testCommandEquivalenceAndProfileHints()
{
    QVERIFY(CommandBuilder::commandsEquivalent(
        QStringLiteral(R"("C:\Program Files\Google\Chrome\Application\chrome.exe" --user-data-dir="C:\BrowserProfiles\Work" --single-argument %1)"),
        QStringLiteral(R"("c:/Program Files/Google/Chrome/Application/chrome.exe"   --user-data-dir="c:\BrowserProfiles\Work" --single-argument %1)")));

    QVERIFY(!CommandBuilder::commandsEquivalent(
        QStringLiteral(R"("C:\Chrome\chrome.exe" --user-data-dir="C:\Profiles\Work" --single-argument %1)"),
        QStringLiteral(R"("C:\Chrome\chrome.exe" --user-data-dir="C:\Profiles\Personal" --single-argument %1)")));

    QString hint;
    QString userDataDir;
    CommandBuilder::extractProfileHints(
        QStringLiteral(R"(--user-data-dir="C:\BrowserProfiles\Work" --profile-directory="Profile 1")"),
        BrowserFamily::Chromium,
        &hint,
        &userDataDir);
    QCOMPARE(userDataDir, QStringLiteral(R"(C:\BrowserProfiles\Work)"));
    QVERIFY(hint.contains(QStringLiteral("Work")));
    QVERIFY(hint.contains(QStringLiteral("Profile 1")));
}

void CoreTest::testStateStoreLegacyPs1Compatibility()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    StateStore store(tmp.path());

    const QByteArray bom("\xEF\xBB\xBF", 3);
    const QByteArray legacyJson = R"({
    "AppliedAt": "2026-12-19T01:35:09.8835561+08:00",
    "Overrides": [
        {
            "ProgId": "ChromeHTML",
            "RelativeKey": "Software\\Classes\\ChromeHTML\\shell\\open\\command",
            "CommandKeyExisted": false,
            "PreviousValueExists": false,
            "PreviousValue": null,
            "PreviousValueKind": "",
            "CreatedKeys": [
                "Software\\Classes\\ChromeHTML\\shell\\open\\command",
                "Software\\Classes\\ChromeHTML\\shell\\open",
                "Software\\Classes\\ChromeHTML\\shell",
                "Software\\Classes\\ChromeHTML"
            ],
            "GeneratedCommand": "\"C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe\" --user-data-dir=\"C:\\BrowserProfiles\\Work\" --single-argument %1"
        }
    ]
})";

    QFile f(store.stateFilePath());
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(bom + legacyJson);
    f.close();

    OverrideState loaded;
    QString err;
    QVERIFY2(store.loadState(&loaded, &err), qPrintable(err));
    QVERIFY(loaded.present);
    QCOMPARE(loaded.appliedAt, QStringLiteral("2026-12-19T01:35:09.8835561+08:00"));
    QCOMPARE(loaded.overrides.size(), 1);
    QCOMPARE(loaded.overrides[0].progId, QStringLiteral("ChromeHTML"));
    QCOMPARE(loaded.overrides[0].createdKeys.size(), 4);
    QVERIFY(!loaded.overrides[0].commandKeyExisted);
    QVERIFY(!loaded.overrides[0].previousValueExists);
}

void CoreTest::testServiceApplyReapplyAndRevert()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    MockRegistryBackend reg;
    reg.urlChoices.insert(QStringLiteral("http"), { QStringLiteral("ChromeHTML"), QStringLiteral("UserChoice") });
    reg.urlChoices.insert(QStringLiteral("https"), { QStringLiteral("ChromeHTML"), QStringLiteral("UserChoice") });
    reg.hklmCommands.insert(QStringLiteral("chromehtml"),
                            QStringLiteral(R"("C:\Program Files\Google\Chrome\Application\chrome.exe" --single-argument %1)"));

    StateStore store(tmp.path());
    BrowserSwitchService svc(&reg, &store);

    const ShortcutEntry scA = makeValidEntry(
        QStringLiteral("sc_a"),
        QStringLiteral("Work Profile"),
        QStringLiteral(R"(C:\Shortcuts\work.lnk)"),
        QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)"),
        QStringLiteral(R"(--user-data-dir="C:\BrowserProfiles\Work")"));
    const ShortcutEntry scB = makeValidEntry(
        QStringLiteral("sc_b"),
        QStringLiteral("Personal Profile"),
        QStringLiteral(R"(C:\Shortcuts\personal.lnk)"),
        QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)"),
        QStringLiteral(R"(--user-data-dir="C:\BrowserProfiles\Personal")"));

    QVERIFY(svc.applyShortcut(scA).ok);
    QCOMPARE(reg.notifyCount, 1);
    QCOMPARE(reg.readEffectiveCommand(QStringLiteral("ChromeHTML")), scA.generatedCommand);

    EffectiveStatus st1 = svc.queryStatus({ scA, scB });
    QVERIFY(st1.ok);
    QCOMPARE(st1.matchedShortcutId, QStringLiteral("sc_a"));
    QCOMPARE(st1.matchedShortcutName, QStringLiteral("Work Profile"));

    QVERIFY(svc.applyShortcut(scB).ok);
    QCOMPARE(reg.notifyCount, 2);

    EffectiveStatus st2 = svc.queryStatus({ scA, scB });
    QVERIFY(st2.ok);
    QCOMPARE(st2.matchedShortcutId, QStringLiteral("sc_b"));
    QCOMPARE(st2.matchedShortcutName, QStringLiteral("Personal Profile"));
    QVERIFY(!st2.state.overrides[0].commandKeyExisted);
    QVERIFY(!st2.state.overrides[0].previousValueExists);
    QCOMPARE(st2.state.overrides[0].createdKeys.size(), 4);

    QVERIFY(svc.revertToDefault().ok);
    QCOMPARE(reg.notifyCount, 3);
    QVERIFY(!reg.hkcuKeyExists(QStringLiteral(R"(Software\Classes\ChromeHTML)")));
    QVERIFY(!QFile::exists(store.stateFilePath()));
    QCOMPARE(reg.readEffectiveCommand(QStringLiteral("ChromeHTML")),
             reg.hklmCommands.value(QStringLiteral("chromehtml")));
}

void CoreTest::testServiceRestoreExistingExpandString()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    MockRegistryBackend reg;
    reg.urlChoices.insert(QStringLiteral("http"), { QStringLiteral("MSEdgeHTM"), QStringLiteral(R"(UserChoiceLatest\ProgId)") });
    reg.urlChoices.insert(QStringLiteral("https"), { QStringLiteral("MSEdgeHTM"), QStringLiteral(R"(UserChoiceLatest\ProgId)") });
    const QString origKey = QStringLiteral(R"(Software\Classes\MSEdgeHTM\shell\open\command)");
    const QString origVal = QStringLiteral(R"("%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe" --single-argument %1)");
    reg.setHkcuDefaultValue(origKey, origVal, QStringLiteral("ExpandString"), nullptr);

    StateStore store(tmp.path());
    BrowserSwitchService svc(&reg, &store);

    const ShortcutEntry sc = makeValidEntry(
        QStringLiteral("sc_ff"),
        QStringLiteral("Firefox 办公"),
        QStringLiteral(R"(C:\Desktop\ff.lnk)"),
        QStringLiteral(R"(C:\Program Files\Mozilla Firefox\firefox.exe)"),
        QStringLiteral(R"(-P "work")"));

    QVERIFY(svc.applyShortcut(sc).ok);
    QVERIFY(svc.revertToDefault().ok);
    const RegistryValueInfo restored = reg.readHkcuDefaultValue(origKey);
    QVERIFY(restored.keyExists);
    QVERIFY(restored.valueExists);
    QCOMPARE(restored.value, origVal);
    QCOMPARE(restored.valueKind, QStringLiteral("ExpandString"));
}

void CoreTest::testServiceBlockingHandlers()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    MockRegistryBackend reg;
    reg.urlChoices.insert(QStringLiteral("http"), { QStringLiteral("AppXq0fevzme2pys62n3e0fbqa7peapykr8v"), QStringLiteral("UserChoice") });
    reg.urlChoices.insert(QStringLiteral("https"), { QStringLiteral("AppXq0fevzme2pys62n3e0fbqa7peapykr8v"), QStringLiteral("UserChoice") });

    StateStore store(tmp.path());
    BrowserSwitchService svc(&reg, &store);

    const EffectiveStatus st = svc.queryStatus({});
    QVERIFY(st.ok);
    QVERIFY(st.hasBlockingHandler);

    const ShortcutEntry sc = makeValidEntry(
        QStringLiteral("sc_1"),
        QStringLiteral("work"),
        QStringLiteral(R"(C:\Shortcuts\work.lnk)"),
        QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)"),
        QString());
    QVERIFY(!svc.applyShortcut(sc).ok);
    QCOMPARE(reg.notifyCount, 0);

    reg.urlChoices[QStringLiteral("http")] = { QStringLiteral("CustomHTML"), QStringLiteral("UserChoice") };
    reg.urlChoices[QStringLiteral("https")] = { QStringLiteral("CustomHTML"), QStringLiteral("UserChoice") };
    reg.delegateExecutes.insert(QStringLiteral("customhtml"), QStringLiteral("{12345678-1234-1234-1234-1234567890AB}"));

    QVERIFY(svc.queryStatus({}).hasBlockingHandler);
    QVERIFY(!svc.applyShortcut(sc).ok);
}

void CoreTest::testServiceUnmanagedOverrideAndTamper()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    MockRegistryBackend reg;
    reg.urlChoices.insert(QStringLiteral("http"), { QStringLiteral("ChromeHTML"), QStringLiteral("UserChoice") });
    reg.urlChoices.insert(QStringLiteral("https"), { QStringLiteral("ChromeHTML"), QStringLiteral("UserChoice") });
    reg.hklmCommands.insert(QStringLiteral("chromehtml"),
                            QStringLiteral(R"("C:\Program Files\Google\Chrome\Application\chrome.exe" --single-argument %1)"));
    reg.setHkcuDefaultValue(
        QStringLiteral(R"(Software\Classes\ChromeHTML\shell\open\command)"),
        QStringLiteral(R"("C:\Program Files\Google\Chrome\Application\chrome.exe" --user-data-dir="D:\Manual" --single-argument %1)"),
        QStringLiteral("String"),
        nullptr);

    StateStore store(tmp.path());
    BrowserSwitchService svc(&reg, &store);

    QVERIFY(svc.queryStatus({}).hasUnmanagedHkcuOverride);
    QVERIFY(svc.clearUnmanagedHkcuOverride().ok);
    QVERIFY(!reg.hkcuKeyExists(QStringLiteral(R"(Software\Classes\ChromeHTML)")));

    const ShortcutEntry sc = makeValidEntry(
        QStringLiteral("sc_1"),
        QStringLiteral("work"),
        QStringLiteral(R"(C:\Shortcuts\work.lnk)"),
        QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)"),
        QStringLiteral(R"(--user-data-dir="C:\BrowserProfiles\Work")"));
    QVERIFY(svc.applyShortcut(sc).ok);
    reg.setHkcuDefaultValue(
        QStringLiteral(R"(Software\Classes\ChromeHTML\shell\open\command)"),
        QStringLiteral(R"("C:\Other\other.exe" "%1")"),
        QStringLiteral("String"),
        nullptr);
    QVERIFY(svc.queryStatus({ sc }).stateTampered);
}

void CoreTest::testShortcutWriteAndParseRoundTrip()
{
    const QString exe = pickExistingBrowserExe();
    QVERIFY2(!exe.isEmpty(), "No test executable found on machine.");

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    const QString lnkPath = QDir(tmp.path()).filePath(QStringLiteral("custom_created.lnk"));
    ShortcutWriteSpec spec;
    spec.targetExe = exe;
    spec.arguments = QStringLiteral(R"(--user-data-dir="D:\Test Browser Profile 4" --profile-directory="Work")");
    spec.description = QStringLiteral("内置创建的测试快捷方式");
    spec.iconLocation = exe;
    spec.iconIndex = 0;

    QString err;
    QVERIFY2(ShortcutParser::writeShortcut(lnkPath, spec, &err), qPrintable(err));
    QVERIFY(rawLnkExists(lnkPath));

    const ShortcutEntry parsed = ShortcutParser::parseShortcut(lnkPath);
    QVERIFY2(parsed.valid, qPrintable(parsed.validationMessage));
    QCOMPARE(parsed.targetExe.toLower(), QDir::toNativeSeparators(exe).toLower());
    QCOMPARE(parsed.arguments, spec.arguments);
    QCOMPARE(parsed.description, spec.description);
    QCOMPARE(parsed.userDataDir, QStringLiteral(R"(D:\Test Browser Profile 4)"));
    QVERIFY(parsed.profileHint.contains(QStringLiteral("Work")));
}

void CoreTest::testCatalogGroupsAndRemarks()
{
    const QString exe = pickExistingBrowserExe();
    QVERIFY(!exe.isEmpty());

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    MockRegistryBackend reg;
    StateStore store(tmp.path());
    BrowserSwitchService svc(&reg, &store);

    AppConfig cfg;
    QVERIFY(store.loadConfig(&cfg));
    QCOMPARE(cfg.groups.size(), 1);
    QCOMPARE(cfg.groups[0].id, defaultGroupId());

    // Create groups with remarks
    QString workId;
    QString testId;
    QVERIFY(svc.createGroup(&cfg, QStringLiteral("工作账号"), QStringLiteral("公司后台与办公邮箱"), &workId).ok);
    QVERIFY(svc.createGroup(&cfg, QStringLiteral("测试多开"), QStringLiteral("临时验证用"), &testId).ok);
    // Reject duplicate group name
    QVERIFY(!svc.createGroup(&cfg, QStringLiteral("工作账号"), QString()).ok);

    // Edit group name & remark
    QVERIFY(svc.updateGroup(&cfg, workId, QStringLiteral("主力办公"), QStringLiteral("核心业务系统")).ok);

    // Move group order
    QCOMPARE(cfg.groups[1].id, workId);
    QVERIFY(svc.moveGroup(&cfg, testId, -1).ok);
    QCOMPARE(cfg.groups[1].id, testId);
    QCOMPARE(cfg.groups[2].id, workId);

    // Add items to both groups
    ShortcutWriteSpec spec;
    spec.targetExe = exe;
    spec.arguments = QStringLiteral(R"(--user-data-dir="D:\Tmp1")");
    QString item1;
    QString item2;
    QVERIFY(svc.createShortcutItem(&cfg, workId, QStringLiteral("办公1"), QStringLiteral("备注1"), spec, &item1).ok);
    QVERIFY(svc.createShortcutItem(&cfg, testId, QStringLiteral("测试1"), QStringLiteral("备注2"), spec, &item2).ok);

    const QString testLnkPath = QDir(store.shortcutsDirPath()).filePath(cfg.shortcuts[1].lnkFileName);
    QVERIFY(rawLnkExists(testLnkPath));

    // Default group cannot be deleted
    QVERIFY(!svc.deleteGroup(&cfg, defaultGroupId(), false).ok);

    // Delete workId moving items to default
    QVERIFY(svc.deleteGroup(&cfg, workId, false).ok);
    QCOMPARE(cfg.shortcuts[0].groupId, defaultGroupId());

    // Delete testId WITH cascade deleting items + .lnk file
    QVERIFY(svc.deleteGroup(&cfg, testId, true).ok);
    QCOMPARE(cfg.shortcuts.size(), 1);
    QVERIFY(!rawLnkExists(testLnkPath));

    // Reload from disk to verify v2 persistence
    AppConfig reloaded;
    QVERIFY(store.loadConfig(&reloaded));
    QCOMPARE(reloaded.groups.size(), 1);
    QCOMPARE(reloaded.shortcuts.size(), 1);
    QCOMPARE(reloaded.shortcuts[0].customName, QStringLiteral("办公1"));
    QCOMPARE(reloaded.shortcuts[0].note, QStringLiteral("备注1"));
}

void CoreTest::testCatalogCustomNameAndCrud()
{
    const QString exe = pickExistingBrowserExe();
    QVERIFY(!exe.isEmpty());

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    MockRegistryBackend reg;
    StateStore store(tmp.path());
    BrowserSwitchService svc(&reg, &store);

    AppConfig cfg;
    QVERIFY(store.loadConfig(&cfg));
    QString grpId;
    QVERIFY(svc.createGroup(&cfg, QStringLiteral("AI 账号"), QStringLiteral("Claude/Gemini 专用"), &grpId).ok);

    ShortcutWriteSpec spec;
    spec.targetExe = exe;
    spec.arguments = QStringLiteral(R"(--user-data-dir="D:\BrowserA")");
    QString itemId;
    QVERIFY(svc.createShortcutItem(&cfg, defaultGroupId(), QStringLiteral("原始名字"), QStringLiteral("初始备注"), spec, &itemId).ok);

    const QString origFileName = cfg.shortcuts[0].lnkFileName;

    // Custom rename does NOT break underlying .lnk file
    QVERIFY(svc.renameShortcutItem(&cfg, itemId, QStringLiteral("Custom Name - Work")).ok);
    QCOMPARE(cfg.shortcuts[0].lnkFileName, origFileName);
    QCOMPARE(cfg.shortcuts[0].customName, QStringLiteral("Custom Name - Work"));

    // Move across groups
    QVERIFY(svc.moveShortcutToGroup(&cfg, itemId, grpId).ok);
    QCOMPARE(cfg.shortcuts[0].groupId, grpId);

    // Edit arguments + note + name
    spec.arguments = QStringLiteral(R"(--user-data-dir="C:\BrowserProfiles\Updated")");
    QVERIFY(svc.updateShortcutItem(&cfg, itemId, grpId, QStringLiteral("Updated Name"), QStringLiteral("Updated Note"), spec).ok);

    const CatalogLoadResult loaded = svc.loadCatalogShortcuts(cfg);
    QCOMPARE(loaded.shortcuts.size(), 1);
    QVERIFY(loaded.shortcuts[0].valid);
    QCOMPARE(loaded.shortcuts[0].displayName, QStringLiteral("Updated Name"));
    QCOMPARE(loaded.shortcuts[0].note, QStringLiteral("Updated Note"));
    QCOMPARE(loaded.shortcuts[0].groupName, QStringLiteral("AI 账号"));
    QCOMPARE(loaded.shortcuts[0].userDataDir, QStringLiteral(R"(C:\BrowserProfiles\Updated)"));

    // Export .lnk copy and verify it is a genuine small .lnk (NOT dereferenced exe!)
    const QString exportedPath = QDir(tmp.path()).filePath(QStringLiteral("exported_copy.lnk"));
    QVERIFY(svc.exportShortcutFile(loaded.shortcuts[0], exportedPath).ok);
    QVERIFY(rawLnkExists(exportedPath));
    const ShortcutEntry reparsed = ShortcutParser::parseShortcut(exportedPath);
    QVERIFY2(reparsed.valid, qPrintable(reparsed.validationMessage));
    QCOMPARE(reparsed.userDataDir, QStringLiteral(R"(C:\BrowserProfiles\Updated)"));

    // Delete removes config item AND built-in .lnk file
    const QString builtinLnk = loaded.shortcuts[0].lnkPath;
    QVERIFY(svc.deleteShortcutItem(&cfg, itemId).ok);
    QCOMPARE(cfg.shortcuts.size(), 0);
    QVERIFY(!rawLnkExists(builtinLnk));
}

void CoreTest::testImportExternalShortcutsIntoBuiltinCatalog()
{
    const QString exe = pickExistingBrowserExe();
    QVERIFY2(!exe.isEmpty(), "No test executable found on machine.");

    QTemporaryDir externalDir;
    QVERIFY(externalDir.isValid());

    // Create 3 synthetic .lnk shortcuts and 2 non-.lnk files in a self-contained temp directory
    const QStringList profileNames = {
        QStringLiteral("work"),
        QStringLiteral("personal"),
        QStringLiteral("dev")
    };
    for (const QString &name : profileNames) {
        ShortcutWriteSpec spec;
        spec.targetExe = exe;
        spec.arguments = QStringLiteral(R"(--user-data-dir="C:\BrowserProfiles\%1")").arg(name);
        spec.iconLocation = exe;
        spec.iconIndex = 0;
        QString writeErr;
        const QString lnkPath = QDir(externalDir.path()).filePath(name + QStringLiteral(".lnk"));
        QVERIFY2(ShortcutParser::writeShortcut(lnkPath, spec, &writeErr), qPrintable(writeErr));
    }
    for (const QString &extra : { QStringLiteral("readme.txt"), QStringLiteral("notes.md") }) {
        QFile f(QDir(externalDir.path()).filePath(extra));
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("sample");
        f.close();
    }

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    MockRegistryBackend reg;
    reg.urlChoices.insert(QStringLiteral("http"), { QStringLiteral("ChromeHTML"), QStringLiteral("UserChoice") });
    reg.urlChoices.insert(QStringLiteral("https"), { QStringLiteral("ChromeHTML"), QStringLiteral("UserChoice") });

    StateStore store(tmp.path());
    BrowserSwitchService svc(&reg, &store);

    AppConfig cfg;
    QVERIFY(store.loadConfig(&cfg));

    QString multiGroupId;
    QVERIFY(svc.createGroup(&cfg, QStringLiteral("Browser Profiles"), QStringLiteral("Imported profiles"), &multiGroupId).ok);

    // First import
    const ImportResult imp1 = svc.importShortcutsFromDirectory(&cfg, externalDir.path(), multiGroupId);
    QCOMPARE(imp1.importedIds.size(), 3);
    QCOMPARE(imp1.ignoredNonLnkCount, 2);
    QCOMPARE(imp1.failedCount, 0);

    // Second import into same group should skip duplicates
    const ImportResult imp2 = svc.importShortcutsFromDirectory(&cfg, externalDir.path(), multiGroupId);
    QCOMPARE(imp2.importedIds.size(), 0);
    QCOMPARE(imp2.skippedDuplicateCount, 3);

    // Rename "personal" to a custom display name and apply
    CatalogLoadResult loaded = svc.loadCatalogShortcuts(cfg);
    QString targetId;
    for (const ShortcutEntry &e : loaded.shortcuts) {
        QVERIFY2(e.valid, qPrintable(e.validationMessage));
        QCOMPARE(e.groupId, multiGroupId);
        if (e.displayName == QStringLiteral("personal")) {
            targetId = e.id;
        }
    }
    QVERIFY(!targetId.isEmpty());

    QVERIFY(svc.renameShortcutItem(&cfg, targetId, QStringLiteral("Primary Work Browser")).ok);
    loaded = svc.loadCatalogShortcuts(cfg);

    ShortcutEntry renamedEntry;
    for (const ShortcutEntry &e : loaded.shortcuts) {
        if (e.id == targetId) {
            renamedEntry = e;
            break;
        }
    }
    QCOMPARE(renamedEntry.displayName, QStringLiteral("Primary Work Browser"));
    QVERIFY(svc.applyShortcut(renamedEntry).ok);

    const EffectiveStatus st = svc.queryStatus(loaded.shortcuts);
    QVERIFY(st.ok);
    QCOMPARE(st.matchedShortcutId, targetId);
    QCOMPARE(st.matchedShortcutName, QStringLiteral("Primary Work Browser"));
}

void CoreTest::testBrowserDiscovery()
{
    const QList<InstalledBrowser> browsers = BrowserDiscovery::discoverInstalledBrowsers();
    QVERIFY(!browsers.isEmpty());
    for (const InstalledBrowser &b : browsers) {
        QVERIFY(!b.name.isEmpty());
        QVERIFY(QFileInfo::exists(b.exePath));
        QVERIFY(b.exePath.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive));
    }
}

void CoreTest::testLanguageResolverAndQmTranslations()
{
    // 1. All 7 supported language variants
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("ar")), QStringLiteral("ar"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("ar-SA")), QStringLiteral("ar"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("ar_EG")), QStringLiteral("ar"));

    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("zh")), QStringLiteral("zh_CN"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("zh-CN")), QStringLiteral("zh_CN"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("zh-Hans-CN")), QStringLiteral("zh_CN"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("zh-SG")), QStringLiteral("zh_CN"));

    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("zh-TW")), QStringLiteral("zh_TW"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("zh-Hant")), QStringLiteral("zh_TW"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("zh-Hant-HK")), QStringLiteral("zh_TW"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("zh_MO")), QStringLiteral("zh_TW"));

    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("en-US")), QStringLiteral("en"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("en-GB")), QStringLiteral("en"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("fr-FR")), QStringLiteral("fr"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("fr-CA")), QStringLiteral("fr"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("ru-RU")), QStringLiteral("ru"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("es-ES")), QStringLiteral("es"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("es-419")), QStringLiteral("es"));

    // 2. Unsupported, empty, or malformed locales strictly fall back to English
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("ja-JP")), QStringLiteral("en"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("de-DE")), QStringLiteral("en"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("ko-KR")), QStringLiteral("en"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("pt-BR")), QStringLiteral("en"));
    QCOMPARE(LanguageResolver::resolveFromTag(QString()), QStringLiteral("en"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("C")), QStringLiteral("en"));
    QCOMPARE(LanguageResolver::resolveFromTag(QStringLiteral("unknown_xyz")), QStringLiteral("en"));

    // 3. Primary system language precedence & fallback
    QCOMPARE(LanguageResolver::resolveSystemLanguage({ QStringLiteral("ja-JP"), QStringLiteral("zh-CN") }, QStringLiteral("zh_CN")),
             QStringLiteral("en"));
    QCOMPARE(LanguageResolver::resolveSystemLanguage({}, QStringLiteral("ar_SA")), QStringLiteral("ar"));
    QCOMPARE(LanguageResolver::resolveSystemLanguage({}, QString()), QStringLiteral("en"));

    // 4. Effective language priority: CLI > Config > System
    QCOMPARE(LanguageResolver::resolveEffectiveLanguage(QStringLiteral("auto"), { QStringLiteral("fr-CA") }, QString(), QString()),
             QStringLiteral("fr"));
    QCOMPARE(LanguageResolver::resolveEffectiveLanguage(QStringLiteral("ru"), { QStringLiteral("zh-Hans-CN") }, QString(), QString()),
             QStringLiteral("ru"));
    QCOMPARE(LanguageResolver::resolveEffectiveLanguage(QStringLiteral("ru"), { QStringLiteral("zh-Hans-CN") }, QString(), QStringLiteral("ar")),
             QStringLiteral("ar"));
    QCOMPARE(LanguageResolver::resolveEffectiveLanguage(QStringLiteral("ru"), { QStringLiteral("zh-Hans-CN") }, QString(), QStringLiteral("ja-JP")),
             QStringLiteral("en"));

    // 5. RTL check
    QVERIFY(LanguageResolver::isRtlLanguage(QStringLiteral("ar")));
    QVERIFY(!LanguageResolver::isRtlLanguage(QStringLiteral("en")));
    QVERIFY(!LanguageResolver::isRtlLanguage(QStringLiteral("zh_CN")));
    QVERIFY(!LanguageResolver::isRtlLanguage(QStringLiteral("zh_TW")));
    QVERIFY(!LanguageResolver::isRtlLanguage(QStringLiteral("fr")));
    QVERIFY(!LanguageResolver::isRtlLanguage(QStringLiteral("ru")));
    QVERIFY(!LanguageResolver::isRtlLanguage(QStringLiteral("es")));

    // 6. Language persistence in StateStore
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    StateStore store(tmp.path());
    QCOMPARE(store.peekLanguagePreference(), QStringLiteral("auto"));

    AppConfig cfg;
    QVERIFY(store.loadConfig(&cfg));
    QCOMPARE(cfg.language, QStringLiteral("auto"));
    QCOMPARE(cfg.groups[0].name, QStringLiteral("Default Group"));

    cfg.language = QStringLiteral("ar");
    QVERIFY(store.saveConfig(cfg));
    QCOMPARE(store.peekLanguagePreference(), QStringLiteral("ar"));

    AppConfig reloaded;
    QVERIFY(store.loadConfig(&reloaded));
    QCOMPARE(reloaded.language, QStringLiteral("ar"));
    QCOMPARE(reloaded.groups[0].name, QStringLiteral("Default Group"));

    // 7. Verify all 6 compiled .qm files load and translate core + UI strings
    QString transDir;
    const QStringList searchRoots = {
        QCoreApplication::applicationDirPath(),
        QDir::currentPath()
    };
    for (const QString &start : searchRoots) {
        QDir cur(start);
        for (int depth = 0; depth < 6; ++depth) {
            const QString candidate = cur.filePath(QStringLiteral("translations"));
            if (QFileInfo::exists(QDir(candidate).filePath(QStringLiteral("app_zh_CN.qm")))) {
                transDir = candidate;
                break;
            }
            if (!cur.cdUp()) {
                break;
            }
        }
        if (!transDir.isEmpty()) {
            break;
        }
    }
    QVERIFY2(!transDir.isEmpty(), "Could not locate repository translations directory.");
    const QStringList langs = {
        QStringLiteral("zh_CN"), QStringLiteral("zh_TW"), QStringLiteral("ar"),
        QStringLiteral("fr"), QStringLiteral("ru"), QStringLiteral("es")
    };
    for (const QString &lang : langs) {
        QTranslator tr;
        const QString qmPath = QDir(transDir).filePath(QStringLiteral("app_%1.qm").arg(lang));
        QVERIFY2(QFileInfo::exists(qmPath), qPrintable(qmPath));
        QVERIFY2(tr.load(qmPath), qPrintable(qmPath));
        QVERIFY(!tr.translate("Core", "Default Group").isEmpty());
        QVERIFY(!tr.translate("MainWindow", "Launch Active Browser").isEmpty());
        QVERIFY(!tr.translate("MainWindow", "Import Shortcut").isEmpty());
        QVERIFY(!tr.translate("ShortcutItemDelegate", "Active").isEmpty());
    }
}

QTEST_MAIN(CoreTest)
#include "tst_core.moc"
