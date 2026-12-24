#pragma once

#include "BrowserModels.h"
#include "BrowserSwitchService.h"
#include "StateStore.h"

#include <QElapsedTimer>
#include <QMainWindow>
#include <QPointer>
#include <QSystemTrayIcon>

class QCheckBox;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QWidget;
class LanguageSwitcherButton;
class LocalizationManager;
class ShortcutItemDelegate;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(BrowserSwitchService *service,
               StateStore *store,
               LocalizationManager *locManager,
               const QString &cliLangOverride,
               bool enableTray,
               QWidget *parent = nullptr);

    void openLanguageMenuForPreview();
    void closeLanguageMenuForPreview();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    void reloadAll(const QString &selectItemId = QString());

    // Language switch
    void onLanguageButtonClicked();
    void onLanguageSelected(const QString &langCode);

    // Group actions
    void onGroupSelectionChanged();
    void onGroupContextMenu(const QPoint &pos);
    void onCreateGroup();
    void onEditCurrentGroup();
    void onDeleteCurrentGroup();

    // Shortcut catalog actions
    void onCreateShortcut();
    void onImportShortcutFiles();
    void onSearchTextChanged(const QString &text);
    void onShortcutSelectionChanged();
    void onShortcutDoubleClicked(QListWidgetItem *item);
    void onShortcutContextMenu(const QPoint &pos);
    void onInlineRenameFromList();
    void onInlineRenameFromDetail();
    void onInlineRenameCommitted(const QString &itemId, const QString &newName);
    void onEditSelected();
    void onDeleteSelected();
    void onExportSelected();

    // System switch / utility actions
    void onApplySelected();
    void onRevertDefault();
    void onLaunchActiveBrowser();
    void onEditTestUrl();
    void onOpenWindowsDefaultApps();
    void onClearUnmanagedOverride();
    void onCopyCommand();
    void onRevealSelectedLocation();
    void onLaunchSelectedShortcut();
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void onTrayToggleChanged(bool checked);

private:
    void setupUi();
    void setupTray();
    void retranslateUi();
    void populateLanguageMenu();
    void populateGroupList();
    void populateShortcutList(const QString &preserveItemId = QString());
    void updateStatusCard();
    void updateGroupHeader();
    void updateDetailPanel();
    void rebuildTrayMenu();

    void beginDetailInlineRename();
    void commitDetailInlineRename();
    void cancelDetailInlineRename();
    void commitListInlineRename();
    void cancelListInlineRename();
    void applyLocalRenameRefresh(const QString &itemId, const QString &newName);

    void editGroupById(const QString &groupId);
    void deleteGroupById(const QString &groupId);
    void moveGroupById(const QString &groupId, int delta);
    void importFilesIntoGroup(const QStringList &paths, const QString &targetGroupId);
    void importFolderIntoGroup(const QString &dirPath, const QString &targetGroupId);

    void applyShortcutEntry(const ShortcutEntry &entry, bool fromTray);
    const ShortcutEntry *selectedEntry() const;
    const ShortcutEntry *findEntryById(const QString &itemId) const;
    const ShortcutGroup *findGroupById(const QString &groupId) const;
    QString activeTargetGroupIdForCreate() const;
    QList<ShortcutEntry> filteredShortcuts() const;

    void saveConfigQuietly();
    void showStatusToast(const QString &message, bool isError = false);

    BrowserSwitchService *m_service = nullptr;
    StateStore *m_store = nullptr;
    LocalizationManager *m_locManager = nullptr;
    QString m_cliLangOverride;
    bool m_trayEnabled = true;
    bool m_reallyQuitting = false;
    bool m_inlineDetailRenaming = false;
    bool m_skipNextDetailRenameClick = false;
    QString m_inlineDetailItemId;
    ShortcutItemDelegate *m_shortcutDelegate = nullptr;
    QPointer<QLineEdit> m_activeListEditor;

    AppConfig m_config;
    CatalogLoadResult m_catalog;
    EffectiveStatus m_status;
    QString m_currentGroupId;

    // Status card
    QLabel *m_statusBadge = nullptr;
    QLabel *m_statusTitle = nullptr;
    QLabel *m_statusSub = nullptr;
    QPushButton *m_launchActiveBtn = nullptr;
    QPushButton *m_revertBtn = nullptr;
    QPushButton *m_refreshBtn = nullptr;

    // Warning banner
    QFrame *m_warningBanner = nullptr;
    QLabel *m_warningLabel = nullptr;
    QPushButton *m_warningActionBtn = nullptr;
    int m_warningActionMode = 0;

    // Toolbar
    QPushButton *m_newShortcutBtn = nullptr;
    QPushButton *m_importFilesBtn = nullptr;
    QLineEdit *m_searchEdit = nullptr;

    // Left pane: Groups
    QLabel *m_groupSectionTitle = nullptr;
    QListWidget *m_groupList = nullptr;
    QPushButton *m_newGroupBtn = nullptr;
    QPushButton *m_editGroupSideBtn = nullptr;
    QPushButton *m_delGroupSideBtn = nullptr;

    // Middle pane: Shortcut list
    QLabel *m_listHeaderTitle = nullptr;
    QLabel *m_listCountLabel = nullptr;
    QPushButton *m_editGroupInlineBtn = nullptr;
    QFrame *m_groupNoteBanner = nullptr;
    QLabel *m_groupNoteLabel = nullptr;
    QListWidget *m_shortcutList = nullptr;
    QWidget *m_emptyWidget = nullptr;
    QLabel *m_emptyStateLabel = nullptr;
    QPushButton *m_emptyCreateBtn = nullptr;
    QPushButton *m_emptyImportBtn = nullptr;
    QPushButton *m_emptyClearSearchBtn = nullptr;
    QLabel *m_dragTipLabel = nullptr;

    // Right pane: Detail & preview
    QLabel *m_detailIcon = nullptr;
    QStackedWidget *m_detailNameStack = nullptr;
    QLabel *m_detailName = nullptr;
    QLineEdit *m_detailNameEdit = nullptr;
    QLabel *m_detailMeta = nullptr;
    QPushButton *m_detailRenameBtn = nullptr;
    QFrame *m_detailNoteBox = nullptr;
    QLabel *m_detailNoteLabel = nullptr;
    QLabel *m_lblTargetExe = nullptr;
    QLabel *m_lblArgs = nullptr;
    QLabel *m_lblProfile = nullptr;
    QLabel *m_lblLnkPath = nullptr;
    QLabel *m_detailTargetExe = nullptr;
    QLabel *m_detailArgs = nullptr;
    QLabel *m_detailProfile = nullptr;
    QLabel *m_detailLnkPath = nullptr;
    QLabel *m_previewTitleLabel = nullptr;
    QPlainTextEdit *m_commandPreview = nullptr;
    QPushButton *m_editBtn = nullptr;
    QPushButton *m_copyCmdBtn = nullptr;
    QPushButton *m_launchBtn = nullptr;
    QPushButton *m_deleteBtn = nullptr;
    QPushButton *m_applyBtn = nullptr;

    // Footer
    QLabel *m_footerSummary = nullptr;
    LanguageSwitcherButton *m_langBtn = nullptr;
    QMenu *m_langMenu = nullptr;
    QElapsedTimer m_langMenuClosedTimer;
    QCheckBox *m_trayCheck = nullptr;
    QPushButton *m_winSettingsBtn = nullptr;

    // Tray
    QSystemTrayIcon *m_trayIcon = nullptr;
    QMenu *m_trayMenu = nullptr;
};
