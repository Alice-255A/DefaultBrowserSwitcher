#include "MainWindow.h"
#include "CommandBuilder.h"
#include "GroupEditorDialog.h"
#include "IconHelper.h"
#include "LanguageResolver.h"
#include "LocalizationManager.h"
#include "ShortcutEditorDialog.h"
#include "ShortcutItemDelegate.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QCursor>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFocusEvent>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHash>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <windows.h>
#include <shellapi.h>

namespace {

bool lnkPathExists(const QString &path)
{
    const DWORD attrs = GetFileAttributesW(QDir::toNativeSeparators(path).toStdWString().c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

QString isolateLtr(const QString &text)
{
    return QString(QChar(0x2066)) + text + QString(QChar(0x2069));
}

QString buildCardSubtitle(const ShortcutEntry &entry)
{
    if (!entry.valid) {
        return entry.validationMessage;
    }

    QStringList parts;
    const QString trimmedNote = entry.note.trimmed();
    if (!trimmedNote.isEmpty()) {
        QString oneLine = trimmedNote;
        oneLine.replace(QLatin1Char('\r'), QLatin1Char(' '));
        oneLine.replace(QLatin1Char('\n'), QLatin1Char(' '));
        parts << oneLine;
    }

    const QString exeName = QFileInfo(entry.targetExe).fileName();
    if (!entry.profileHint.isEmpty()) {
        parts << QStringLiteral("%1 · %2").arg(exeName, entry.profileHint);
    } else {
        parts << QStringLiteral("%1 · %2").arg(exeName, browserFamilyDisplayName(entry.browserFamily));
    }

    return parts.join(QStringLiteral(" | "));
}

void openExplorerSelectFile(const QString &filePath)
{
    const QString native = QDir::toNativeSeparators(QDir::cleanPath(filePath));
    const QString arg = QStringLiteral("/select,\"%1\"").arg(native);
    const std::wstring wArg = arg.toStdWString();
    ShellExecuteW(nullptr, L"open", L"explorer.exe", wArg.c_str(), nullptr, SW_SHOWNORMAL);
}

void launchShortcutFile(const QString &lnkPath)
{
    const std::wstring wPath = QDir::toNativeSeparators(lnkPath).toStdWString();
    ShellExecuteW(nullptr, L"open", wPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

QIcon emptyMenuIcon(int px = 14)
{
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    return QIcon(pm);
}

} // namespace

class LanguageSwitcherButton : public QPushButton {
public:
    explicit LanguageSwitcherButton(QWidget *parent = nullptr)
        : QPushButton(parent)
        , m_globeNormal(QStringLiteral(":/icons/globe.svg"))
        , m_globeActive(QStringLiteral(":/icons/globe_active.svg"))
        , m_chevronNormal(QStringLiteral(":/icons/chevron_down.svg"))
        , m_chevronActive(QStringLiteral(":/icons/chevron_down_active.svg"))
    {
        setObjectName(QStringLiteral("langButton"));
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

        auto *lay = new QHBoxLayout(this);
        lay->setContentsMargins(9, 0, 8, 0);
        lay->setSpacing(6);

        m_globeLbl = new QLabel(this);
        m_globeLbl->setFixedSize(14, 14);
        m_globeLbl->setAlignment(Qt::AlignCenter);
        m_globeLbl->setAttribute(Qt::WA_TransparentForMouseEvents);

        m_textLbl = new QLabel(this);
        m_textLbl->setObjectName(QStringLiteral("langButtonText"));
        m_textLbl->setAttribute(Qt::WA_TransparentForMouseEvents);

        m_chevronLbl = new QLabel(this);
        m_chevronLbl->setFixedSize(11, 11);
        m_chevronLbl->setAlignment(Qt::AlignCenter);
        m_chevronLbl->setAttribute(Qt::WA_TransparentForMouseEvents);

        lay->addWidget(m_globeLbl, 0, Qt::AlignVCenter);
        lay->addWidget(m_textLbl, 0, Qt::AlignVCenter);
        lay->addWidget(m_chevronLbl, 0, Qt::AlignVCenter);

        setMenuOpen(false);
    }

    void setDisplayText(const QString &text)
    {
        m_textLbl->setText(text);
        m_textLbl->adjustSize();
        updateGeometry();
        adjustSize();
    }

    void setMenuOpen(bool open)
    {
        setChecked(open);
        m_globeLbl->setPixmap((open ? m_globeActive : m_globeNormal).pixmap(14, 14));
        m_chevronLbl->setPixmap((open ? m_chevronActive : m_chevronNormal).pixmap(11, 11));
        m_textLbl->setProperty("active", open);
        m_textLbl->style()->unpolish(m_textLbl);
        m_textLbl->style()->polish(m_textLbl);
    }

    QSize sizeHint() const override
    {
        if (layout()) {
            const QSize s = layout()->sizeHint();
            return QSize(qMax(104, s.width() + 2), 26);
        }
        return QSize(116, 26);
    }

    QSize minimumSizeHint() const override
    {
        return sizeHint();
    }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Down || event->key() == Qt::Key_Up) {
            click();
            return;
        }
        QPushButton::keyPressEvent(event);
    }

private:
    QIcon m_globeNormal;
    QIcon m_globeActive;
    QIcon m_chevronNormal;
    QIcon m_chevronActive;
    QLabel *m_globeLbl = nullptr;
    QLabel *m_textLbl = nullptr;
    QLabel *m_chevronLbl = nullptr;
};

MainWindow::MainWindow(BrowserSwitchService *service,
                       StateStore *store,
                       LocalizationManager *locManager,
                       const QString &cliLangOverride,
                       bool enableTray,
                       QWidget *parent)
    : QMainWindow(parent)
    , m_service(service)
    , m_store(store)
    , m_locManager(locManager)
    , m_cliLangOverride(cliLangOverride)
    , m_trayEnabled(enableTray)
{
    setWindowIcon(IconHelper::appBadgeIcon());
    resize(1180, 720);
    setMinimumSize(980, 580);
    setAcceptDrops(true);

    QString cfgErr;
    m_store->loadConfig(&m_config, &cfgErr);
    m_currentGroupId = m_config.lastSelectedGroupId;

    setupUi();
    setupTray();
    qApp->installEventFilter(this);

    m_trayCheck->setChecked(m_config.minimizeToTrayOnClose);
    retranslateUi();

    if (!cfgErr.isEmpty()) {
        showStatusToast(cfgErr, true);
    }
}

void MainWindow::setupUi()
{
    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("centralRoot"));
    setCentralWidget(central);

    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(16, 14, 16, 10);
    rootLayout->setSpacing(10);

    // 1. Top Status Card
    auto *statusCard = new QFrame(central);
    statusCard->setObjectName(QStringLiteral("statusCard"));
    auto *statusCardLayout = new QHBoxLayout(statusCard);
    statusCardLayout->setContentsMargins(16, 13, 16, 13);
    statusCardLayout->setSpacing(12);

    auto *statusLeft = new QVBoxLayout();
    statusLeft->setSpacing(4);

    auto *titleRow = new QHBoxLayout();
    titleRow->setSpacing(10);
    m_statusBadge = new QLabel(statusCard);
    m_statusBadge->setObjectName(QStringLiteral("statusBadgeDefault"));
    m_statusTitle = new QLabel(statusCard);
    m_statusTitle->setObjectName(QStringLiteral("statusTitle"));
    titleRow->addWidget(m_statusBadge, 0, Qt::AlignVCenter);
    titleRow->addWidget(m_statusTitle, 1, Qt::AlignVCenter);

    m_statusSub = new QLabel(statusCard);
    m_statusSub->setObjectName(QStringLiteral("statusSub"));
    m_statusSub->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_statusSub->setWordWrap(true);

    statusLeft->addLayout(titleRow);
    statusLeft->addWidget(m_statusSub);

    auto *statusActions = new QHBoxLayout();
    statusActions->setSpacing(8);

    m_launchActiveBtn = new QPushButton(statusCard);
    m_launchActiveBtn->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_launchActiveBtn, &QPushButton::clicked, this, &MainWindow::onLaunchActiveBrowser);
    connect(m_launchActiveBtn, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QMenu menu(this);
        menu.addAction(tr("Open now: %1").arg(isolateLtr(m_config.testUrl)), this, &MainWindow::onLaunchActiveBrowser);
        menu.addAction(tr("Change launch URL..."), this, &MainWindow::onEditTestUrl);
        menu.exec(m_launchActiveBtn->mapToGlobal(pos));
    });

    m_revertBtn = new QPushButton(statusCard);
    m_revertBtn->setObjectName(QStringLiteral("dangerButton"));
    connect(m_revertBtn, &QPushButton::clicked, this, &MainWindow::onRevertDefault);

    m_refreshBtn = new QPushButton(statusCard);
    connect(m_refreshBtn, &QPushButton::clicked, this, [this]() { reloadAll(); });

    statusActions->addWidget(m_launchActiveBtn);
    statusActions->addWidget(m_revertBtn);
    statusActions->addWidget(m_refreshBtn);

    statusCardLayout->addLayout(statusLeft, 1);
    statusCardLayout->addLayout(statusActions, 0);
    rootLayout->addWidget(statusCard);

    // 2. Warning Banner (conditional)
    m_warningBanner = new QFrame(central);
    m_warningBanner->setObjectName(QStringLiteral("warningBanner"));
    m_warningBanner->setVisible(false);
    auto *warnLayout = new QHBoxLayout(m_warningBanner);
    warnLayout->setContentsMargins(14, 9, 14, 9);
    warnLayout->setSpacing(10);

    m_warningLabel = new QLabel(m_warningBanner);
    m_warningLabel->setObjectName(QStringLiteral("warningText"));
    m_warningLabel->setWordWrap(true);

    m_warningActionBtn = new QPushButton(m_warningBanner);
    m_warningActionBtn->setObjectName(QStringLiteral("warningButton"));
    connect(m_warningActionBtn, &QPushButton::clicked, this, [this]() {
        if (m_warningActionMode == 1) {
            onOpenWindowsDefaultApps();
        } else if (m_warningActionMode == 2) {
            onClearUnmanagedOverride();
        }
    });

    warnLayout->addWidget(m_warningLabel, 1);
    warnLayout->addWidget(m_warningActionBtn, 0);
    rootLayout->addWidget(m_warningBanner);

    // 3. Built-in Catalog Action & Search Toolbar
    auto *toolbarCard = new QFrame(central);
    toolbarCard->setObjectName(QStringLiteral("toolbarCard"));
    auto *toolbarLayout = new QHBoxLayout(toolbarCard);
    toolbarLayout->setContentsMargins(14, 9, 14, 9);
    toolbarLayout->setSpacing(8);

    m_newShortcutBtn = new QPushButton(toolbarCard);
    m_newShortcutBtn->setObjectName(QStringLiteral("accentOutlineButton"));
    connect(m_newShortcutBtn, &QPushButton::clicked, this, &MainWindow::onCreateShortcut);

    m_importFilesBtn = new QPushButton(toolbarCard);
    connect(m_importFilesBtn, &QPushButton::clicked, this, &MainWindow::onImportShortcutFiles);

    m_searchEdit = new QLineEdit(toolbarCard);
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(240);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);

    toolbarLayout->addWidget(m_newShortcutBtn);
    toolbarLayout->addWidget(m_importFilesBtn);
    toolbarLayout->addStretch();
    toolbarLayout->addWidget(m_searchEdit, 1);
    rootLayout->addWidget(toolbarCard);

    // 4. 3-Pane Splitter (Groups | Shortcuts | Detail)
    auto *splitter = new QSplitter(Qt::Horizontal, central);
    splitter->setChildrenCollapsible(false);

    // --- Left Pane: Group Sidebar ---
    auto *groupCard = new QFrame(splitter);
    groupCard->setObjectName(QStringLiteral("groupCard"));
    auto *groupLayout = new QVBoxLayout(groupCard);
    groupLayout->setContentsMargins(10, 12, 10, 10);
    groupLayout->setSpacing(8);

    auto *groupHeader = new QHBoxLayout();
    groupHeader->setContentsMargins(4, 0, 2, 0);
    m_groupSectionTitle = new QLabel(groupCard);
    m_groupSectionTitle->setObjectName(QStringLiteral("sectionTitle"));
    m_newGroupBtn = new QPushButton(groupCard);
    m_newGroupBtn->setObjectName(QStringLiteral("compactButton"));
    connect(m_newGroupBtn, &QPushButton::clicked, this, &MainWindow::onCreateGroup);
    groupHeader->addWidget(m_groupSectionTitle);
    groupHeader->addStretch();
    groupHeader->addWidget(m_newGroupBtn);
    groupLayout->addLayout(groupHeader);

    m_groupList = new QListWidget(groupCard);
    m_groupList->setObjectName(QStringLiteral("groupList"));
    m_groupList->setItemDelegate(new GroupItemDelegate(m_groupList));
    m_groupList->setMouseTracking(true);
    m_groupList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_groupList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_groupList, &QListWidget::currentItemChanged, this, &MainWindow::onGroupSelectionChanged);
    connect(m_groupList, &QWidget::customContextMenuRequested, this, &MainWindow::onGroupContextMenu);
    connect(m_groupList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (!item) {
            return;
        }
        const QString gid = item->data(GroupItemDelegate::RoleGroupId).toString();
        if (gid != allGroupsFilterId()) {
            editGroupById(gid);
        }
    });
    groupLayout->addWidget(m_groupList, 1);

    auto *groupFooter = new QHBoxLayout();
    groupFooter->setSpacing(6);
    m_editGroupSideBtn = new QPushButton(groupCard);
    m_editGroupSideBtn->setObjectName(QStringLiteral("compactButton"));
    connect(m_editGroupSideBtn, &QPushButton::clicked, this, &MainWindow::onEditCurrentGroup);
    m_delGroupSideBtn = new QPushButton(groupCard);
    m_delGroupSideBtn->setObjectName(QStringLiteral("compactButton"));
    connect(m_delGroupSideBtn, &QPushButton::clicked, this, &MainWindow::onDeleteCurrentGroup);
    groupFooter->addWidget(m_editGroupSideBtn, 1);
    groupFooter->addWidget(m_delGroupSideBtn);
    groupLayout->addLayout(groupFooter);

    // --- Middle Pane: Shortcut List ---
    auto *listCard = new QFrame(splitter);
    listCard->setObjectName(QStringLiteral("listCard"));
    auto *listLayout = new QVBoxLayout(listCard);
    listLayout->setContentsMargins(10, 12, 10, 10);
    listLayout->setSpacing(8);

    auto *listHeader = new QHBoxLayout();
    listHeader->setContentsMargins(6, 0, 6, 0);
    listHeader->setSpacing(8);
    m_listHeaderTitle = new QLabel(listCard);
    m_listHeaderTitle->setObjectName(QStringLiteral("sectionTitle"));
    m_listCountLabel = new QLabel(listCard);
    m_listCountLabel->setObjectName(QStringLiteral("mutedHint"));
    m_editGroupInlineBtn = new QPushButton(listCard);
    m_editGroupInlineBtn->setObjectName(QStringLiteral("linkButton"));
    m_editGroupInlineBtn->setVisible(false);
    connect(m_editGroupInlineBtn, &QPushButton::clicked, this, &MainWindow::onEditCurrentGroup);

    listHeader->addWidget(m_listHeaderTitle);
    listHeader->addWidget(m_listCountLabel);
    listHeader->addStretch();
    listHeader->addWidget(m_editGroupInlineBtn);
    listLayout->addLayout(listHeader);

    m_groupNoteBanner = new QFrame(listCard);
    m_groupNoteBanner->setObjectName(QStringLiteral("groupNoteBanner"));
    m_groupNoteBanner->setVisible(false);
    auto *gnLayout = new QHBoxLayout(m_groupNoteBanner);
    gnLayout->setContentsMargins(10, 6, 10, 6);
    m_groupNoteLabel = new QLabel(m_groupNoteBanner);
    m_groupNoteLabel->setObjectName(QStringLiteral("mutedHint"));
    m_groupNoteLabel->setWordWrap(true);
    gnLayout->addWidget(m_groupNoteLabel);
    listLayout->addWidget(m_groupNoteBanner);

    m_shortcutList = new QListWidget(listCard);
    m_shortcutList->setObjectName(QStringLiteral("shortcutList"));
    m_shortcutDelegate = new ShortcutItemDelegate(m_shortcutList);
    m_shortcutList->setItemDelegate(m_shortcutDelegate);
    m_shortcutList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_shortcutList->setMouseTracking(true);
    m_shortcutList->setUniformItemSizes(true);
    m_shortcutList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_shortcutList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_shortcutDelegate, &ShortcutItemDelegate::editorOpened, this, [this](QLineEdit *ed) {
        m_activeListEditor = ed;
    });
    connect(m_shortcutDelegate, &ShortcutItemDelegate::renameCommitted,
            this, &MainWindow::onInlineRenameCommitted, Qt::QueuedConnection);
    connect(m_shortcutList, &QListWidget::currentItemChanged, this, &MainWindow::onShortcutSelectionChanged);
    connect(m_shortcutList, &QListWidget::itemDoubleClicked, this, &MainWindow::onShortcutDoubleClicked);
    connect(m_shortcutList, &QWidget::customContextMenuRequested, this, &MainWindow::onShortcutContextMenu);
    listLayout->addWidget(m_shortcutList, 1);

    auto *delKey = new QShortcut(QKeySequence::Delete, m_shortcutList);
    delKey->setContext(Qt::WidgetShortcut);
    connect(delKey, &QShortcut::activated, this, &MainWindow::onDeleteSelected);

    // Empty state panel
    m_emptyWidget = new QWidget(listCard);
    m_emptyWidget->setVisible(false);
    auto *emptyLayout = new QVBoxLayout(m_emptyWidget);
    emptyLayout->setContentsMargins(20, 30, 20, 30);
    emptyLayout->setSpacing(12);
    emptyLayout->addStretch();

    m_emptyStateLabel = new QLabel(m_emptyWidget);
    m_emptyStateLabel->setObjectName(QStringLiteral("mutedHint"));
    m_emptyStateLabel->setAlignment(Qt::AlignCenter);
    m_emptyStateLabel->setWordWrap(true);
    emptyLayout->addWidget(m_emptyStateLabel);

    auto *emptyBtnRow = new QHBoxLayout();
    emptyBtnRow->setSpacing(8);
    emptyBtnRow->addStretch();
    m_emptyCreateBtn = new QPushButton(m_emptyWidget);
    m_emptyCreateBtn->setObjectName(QStringLiteral("accentOutlineButton"));
    connect(m_emptyCreateBtn, &QPushButton::clicked, this, &MainWindow::onCreateShortcut);
    m_emptyImportBtn = new QPushButton(m_emptyWidget);
    connect(m_emptyImportBtn, &QPushButton::clicked, this, &MainWindow::onImportShortcutFiles);
    m_emptyClearSearchBtn = new QPushButton(m_emptyWidget);
    m_emptyClearSearchBtn->setVisible(false);
    connect(m_emptyClearSearchBtn, &QPushButton::clicked, m_searchEdit, &QLineEdit::clear);

    emptyBtnRow->addWidget(m_emptyCreateBtn);
    emptyBtnRow->addWidget(m_emptyImportBtn);
    emptyBtnRow->addWidget(m_emptyClearSearchBtn);
    emptyBtnRow->addStretch();
    emptyLayout->addLayout(emptyBtnRow);
    emptyLayout->addStretch();
    listLayout->addWidget(m_emptyWidget, 1);

    m_dragTipLabel = new QLabel(listCard);
    m_dragTipLabel->setObjectName(QStringLiteral("mutedHint"));
    m_dragTipLabel->setContentsMargins(6, 2, 6, 0);
    m_dragTipLabel->setWordWrap(true);
    listLayout->addWidget(m_dragTipLabel);

    // --- Right Pane: Detail & Command Preview ---
    auto *detailCard = new QFrame(splitter);
    detailCard->setObjectName(QStringLiteral("detailCard"));
    auto *detailLayout = new QVBoxLayout(detailCard);
    detailLayout->setContentsMargins(16, 14, 16, 14);
    detailLayout->setSpacing(10);

    auto *detailHeader = new QHBoxLayout();
    detailHeader->setSpacing(10);
    m_detailIcon = new QLabel(detailCard);
    m_detailIcon->setFixedSize(40, 40);
    m_detailIcon->setAlignment(Qt::AlignCenter);

    auto *detailTitleCol = new QVBoxLayout();
    detailTitleCol->setSpacing(3);

    m_detailNameStack = new QStackedWidget(detailCard);
    m_detailNameStack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_detailName = new QLabel(m_detailNameStack);
    m_detailName->setObjectName(QStringLiteral("detailTitleEditable"));

    m_detailNameEdit = new QLineEdit(m_detailNameStack);
    m_detailNameEdit->setObjectName(QStringLiteral("detailNameEdit"));
    m_detailNameEdit->setMaxLength(80);

    m_detailNameStack->addWidget(m_detailName);
    m_detailNameStack->addWidget(m_detailNameEdit);
    m_detailNameStack->setCurrentIndex(0);
    m_detailNameStack->setFixedHeight(34);

    m_detailMeta = new QLabel(detailCard);
    m_detailMeta->setObjectName(QStringLiteral("mutedHint"));
    m_detailMeta->setContentsMargins(5, 0, 5, 0);
    detailTitleCol->addWidget(m_detailNameStack);
    detailTitleCol->addWidget(m_detailMeta);

    m_detailRenameBtn = new QPushButton(detailCard);
    m_detailRenameBtn->setObjectName(QStringLiteral("compactButton"));
    connect(m_detailRenameBtn, &QPushButton::clicked, this, &MainWindow::onInlineRenameFromDetail);

    detailHeader->addWidget(m_detailIcon, 0, Qt::AlignTop);
    detailHeader->addLayout(detailTitleCol, 1);
    detailHeader->addWidget(m_detailRenameBtn, 0, Qt::AlignTop);
    detailLayout->addLayout(detailHeader);

    // Shortcut remark box (hidden whenever empty)
    m_detailNoteBox = new QFrame(detailCard);
    m_detailNoteBox->setObjectName(QStringLiteral("detailNoteBox"));
    m_detailNoteBox->setVisible(false);
    auto *noteBoxLayout = new QVBoxLayout(m_detailNoteBox);
    noteBoxLayout->setContentsMargins(10, 7, 10, 7);
    m_detailNoteLabel = new QLabel(m_detailNoteBox);
    m_detailNoteLabel->setObjectName(QStringLiteral("fieldValue"));
    m_detailNoteLabel->setWordWrap(true);
    m_detailNoteLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    noteBoxLayout->addWidget(m_detailNoteLabel);
    detailLayout->addWidget(m_detailNoteBox);

    auto *form = new QFormLayout();
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(8);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignTop);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    auto makeValueLabel = [detailCard]() {
        auto *lbl = new QLabel(QStringLiteral("-"), detailCard);
        lbl->setObjectName(QStringLiteral("fieldValue"));
        lbl->setWordWrap(true);
        lbl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        lbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return lbl;
    };
    auto makeKeyLabel = [detailCard]() {
        auto *lbl = new QLabel(detailCard);
        lbl->setObjectName(QStringLiteral("fieldLabel"));
        return lbl;
    };

    m_lblTargetExe = makeKeyLabel();
    m_lblArgs = makeKeyLabel();
    m_lblProfile = makeKeyLabel();
    m_lblLnkPath = makeKeyLabel();

    m_detailTargetExe = makeValueLabel();
    m_detailArgs = makeValueLabel();
    m_detailProfile = makeValueLabel();
    m_detailLnkPath = makeValueLabel();

    form->addRow(m_lblTargetExe, m_detailTargetExe);
    form->addRow(m_lblArgs, m_detailArgs);
    form->addRow(m_lblProfile, m_detailProfile);
    form->addRow(m_lblLnkPath, m_detailLnkPath);
    detailLayout->addLayout(form);

    m_previewTitleLabel = new QLabel(detailCard);
    m_previewTitleLabel->setObjectName(QStringLiteral("sectionTitle"));
    detailLayout->addWidget(m_previewTitleLabel);

    m_commandPreview = new QPlainTextEdit(detailCard);
    m_commandPreview->setObjectName(QStringLiteral("commandPreview"));
    m_commandPreview->setLayoutDirection(Qt::LeftToRight);
    m_commandPreview->setReadOnly(true);
    m_commandPreview->setMaximumHeight(88);
    detailLayout->addWidget(m_commandPreview);

    auto *utilRow = new QHBoxLayout();
    utilRow->setSpacing(8);
    m_editBtn = new QPushButton(detailCard);
    connect(m_editBtn, &QPushButton::clicked, this, &MainWindow::onEditSelected);
    m_copyCmdBtn = new QPushButton(detailCard);
    connect(m_copyCmdBtn, &QPushButton::clicked, this, &MainWindow::onCopyCommand);
    m_launchBtn = new QPushButton(detailCard);
    connect(m_launchBtn, &QPushButton::clicked, this, &MainWindow::onLaunchSelectedShortcut);
    m_deleteBtn = new QPushButton(detailCard);
    m_deleteBtn->setObjectName(QStringLiteral("dangerButton"));
    connect(m_deleteBtn, &QPushButton::clicked, this, &MainWindow::onDeleteSelected);
    utilRow->addWidget(m_editBtn);
    utilRow->addWidget(m_copyCmdBtn);
    utilRow->addWidget(m_launchBtn);
    utilRow->addStretch();
    utilRow->addWidget(m_deleteBtn);
    detailLayout->addLayout(utilRow);

    detailLayout->addStretch();

    m_applyBtn = new QPushButton(detailCard);
    m_applyBtn->setObjectName(QStringLiteral("primaryButton"));
    m_applyBtn->setMinimumHeight(42);
    connect(m_applyBtn, &QPushButton::clicked, this, &MainWindow::onApplySelected);
    detailLayout->addWidget(m_applyBtn);

    splitter->addWidget(groupCard);
    splitter->addWidget(listCard);
    splitter->addWidget(detailCard);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 4);
    splitter->setStretchFactor(2, 4);
    splitter->setSizes({ 235, 435, 470 });
    rootLayout->addWidget(splitter, 1);

    // 5. Status Bar Footer (harmonized Language Switcher + Tray + Windows Settings)
    statusBar()->setSizeGripEnabled(false);

    m_footerSummary = new QLabel(this);
    m_footerSummary->setContentsMargins(12, 0, 10, 0);
    m_footerSummary->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    statusBar()->addWidget(m_footerSummary, 1);

    auto *footerControls = new QWidget(this);
    auto *footerLayout = new QHBoxLayout(footerControls);
    footerLayout->setContentsMargins(6, 5, 14, 5);
    footerLayout->setSpacing(12);

    auto makeFooterDivider = [footerControls]() {
        auto *div = new QFrame(footerControls);
        div->setObjectName(QStringLiteral("footerDivider"));
        div->setFrameShape(QFrame::NoFrame);
        return div;
    };

    m_langBtn = new LanguageSwitcherButton(footerControls);
    connect(m_langBtn, &QPushButton::clicked, this, &MainWindow::onLanguageButtonClicked);

    m_langMenu = new QMenu(this);
    m_langMenu->setObjectName(QStringLiteral("langMenu"));
    m_langMenu->setWindowFlags(m_langMenu->windowFlags()
                               | Qt::FramelessWindowHint
                               | Qt::NoDropShadowWindowHint);
    m_langMenu->setAttribute(Qt::WA_TranslucentBackground, true);
    connect(m_langMenu, &QMenu::aboutToHide, this, [this]() {
        m_langMenuClosedTimer.restart();
        m_langBtn->setMenuOpen(false);
    });

    m_trayCheck = new QCheckBox(footerControls);
    connect(m_trayCheck, &QCheckBox::toggled, this, &MainWindow::onTrayToggleChanged);

    m_winSettingsBtn = new QPushButton(footerControls);
    m_winSettingsBtn->setObjectName(QStringLiteral("linkButton"));
    m_winSettingsBtn->setCursor(Qt::PointingHandCursor);
    connect(m_winSettingsBtn, &QPushButton::clicked, this, &MainWindow::onOpenWindowsDefaultApps);

    footerLayout->addWidget(m_langBtn, 0, Qt::AlignVCenter);
    footerLayout->addWidget(makeFooterDivider(), 0, Qt::AlignVCenter);
    footerLayout->addWidget(m_trayCheck, 0, Qt::AlignVCenter);
    footerLayout->addWidget(makeFooterDivider(), 0, Qt::AlignVCenter);
    footerLayout->addWidget(m_winSettingsBtn, 0, Qt::AlignVCenter);

    statusBar()->addPermanentWidget(footerControls);
}

void MainWindow::populateLanguageMenu()
{
    struct LangItem {
        QString label;
        QString code;
    };

    const QList<LangItem> items = {
        { tr("Follow System"), LanguageResolver::autoLanguageCode() },
        { QStringLiteral("English"), QStringLiteral("en") },
        { QStringLiteral("简体中文"), QStringLiteral("zh_CN") },
        { QStringLiteral("繁體中文"), QStringLiteral("zh_TW") },
        { QStringLiteral("العربية"), QStringLiteral("ar") },
        { QStringLiteral("Français"), QStringLiteral("fr") },
        { QStringLiteral("Русский"), QStringLiteral("ru") },
        { QStringLiteral("Español"), QStringLiteral("es") },
    };

    const QString activeCode = m_cliLangOverride.isEmpty()
        ? m_config.language
        : LanguageResolver::sanitizeConfigLanguage(m_cliLangOverride);

    static const QIcon checkIcon(QStringLiteral(":/icons/check_blue.svg"));
    static const QIcon blankIcon = emptyMenuIcon(14);

    m_langMenu->clear();
    m_langMenu->setLayoutDirection(qApp->layoutDirection());

    QString activeLabel = items.first().label;
    for (int i = 0; i < items.size(); ++i) {
        if (i == 1) {
            m_langMenu->addSeparator();
        }
        const LangItem &item = items[i];
        const bool isCurrent = (item.code == activeCode);
        QAction *act = m_langMenu->addAction(isCurrent ? checkIcon : blankIcon, item.label);
        if (isCurrent) {
            QFont boldFont = m_langMenu->font();
            boldFont.setWeight(QFont::DemiBold);
            act->setFont(boldFont);
            activeLabel = item.label;
        }
        const QString code = item.code;
        connect(act, &QAction::triggered, this, [this, code]() {
            onLanguageSelected(code);
        });
    }

    m_langBtn->setLayoutDirection(qApp->layoutDirection());
    m_langBtn->setDisplayText(activeLabel);
    m_langBtn->setToolTip(tr("Switch interface language (defaults to system language, falls back to English)"));
}

void MainWindow::openLanguageMenuForPreview()
{
    if (!m_langBtn || !m_langMenu) {
        return;
    }
    m_langMenu->setLayoutDirection(qApp->layoutDirection());
    m_langMenu->setMinimumWidth(qMax(172, m_langBtn->width()));
    m_langMenu->ensurePolished();
    const QSize menuSz = m_langMenu->sizeHint();

    QPoint anchor;
    if (layoutDirection() == Qt::RightToLeft) {
        const QPoint topRight = m_langBtn->mapToGlobal(QPoint(m_langBtn->width(), 0));
        anchor = QPoint(topRight.x() - menuSz.width(), topRight.y() - menuSz.height() - 6);
    } else {
        const QPoint topLeft = m_langBtn->mapToGlobal(QPoint(0, 0));
        anchor = QPoint(topLeft.x(), topLeft.y() - menuSz.height() - 6);
    }

    if (QScreen *scr = screen()) {
        const QRect avail = scr->availableGeometry();
        if (anchor.x() + menuSz.width() > avail.right() - 6) {
            anchor.setX(avail.right() - menuSz.width() - 6);
        }
        if (anchor.x() < avail.left() + 6) {
            anchor.setX(avail.left() + 6);
        }
        if (anchor.y() < avail.top() + 6) {
            anchor.setY(m_langBtn->mapToGlobal(QPoint(0, m_langBtn->height())).y() + 6);
        }
    }

    m_langBtn->setMenuOpen(true);
    m_langMenu->popup(anchor);
}

void MainWindow::closeLanguageMenuForPreview()
{
    if (m_langMenu) {
        m_langMenu->close();
    }
}

void MainWindow::onLanguageButtonClicked()
{
    if (m_langMenuClosedTimer.isValid() && m_langMenuClosedTimer.elapsed() < 180) {
        m_langBtn->setMenuOpen(false);
        return;
    }
    openLanguageMenuForPreview();
}

void MainWindow::retranslateUi()
{
    setLayoutDirection(qApp->layoutDirection());
    setWindowTitle(tr("Default Browser Shortcut Switcher"));

    m_launchActiveBtn->setText(tr("Launch Active Browser"));
    m_launchActiveBtn->setToolTip(tr("Launch the currently active default browser (right-click to edit URL)"));
    m_revertBtn->setText(tr("Restore Default"));
    m_refreshBtn->setText(tr("Refresh"));

    m_newShortcutBtn->setText(tr("+ New Shortcut"));
    m_importFilesBtn->setText(tr("Import Shortcut"));
    m_searchEdit->setPlaceholderText(tr("Search name, note, executable, or data dir..."));

    m_groupSectionTitle->setText(tr("Groups"));
    m_newGroupBtn->setText(tr("+ New"));
    m_editGroupSideBtn->setText(tr("Edit Group"));
    m_delGroupSideBtn->setText(tr("Delete"));

    m_editGroupInlineBtn->setText(tr("Edit Group && Note"));
    m_emptyCreateBtn->setText(tr("+ New Shortcut"));
    m_emptyImportBtn->setText(tr("Import Shortcut"));
    m_emptyClearSearchBtn->setText(tr("Clear Search"));
    m_dragTipLabel->setText(tr("Tip: Double-click name to rename inline · Double-click elsewhere on card to switch default · Drop shortcuts to import"));

    m_detailName->setToolTip(tr("Double-click name to rename inline"));
    m_detailNameEdit->setPlaceholderText(tr("Enter new display name, press Enter or click outside to save, Esc to cancel"));
    m_detailRenameBtn->setText(m_inlineDetailRenaming ? tr("Done") : tr("Rename"));

    m_lblTargetExe->setText(tr("Executable"));
    m_lblArgs->setText(tr("Arguments"));
    m_lblProfile->setText(tr("Profile"));
    m_lblLnkPath->setText(tr("Library File"));
    m_previewTitleLabel->setText(tr("Registry Command Preview (HKCU)"));

    m_editBtn->setText(tr("Edit"));
    m_copyCmdBtn->setText(tr("Copy Command"));
    m_launchBtn->setText(tr("Launch"));
    m_deleteBtn->setText(tr("Delete"));

    m_trayCheck->setText(tr("Minimize to tray on close"));
    m_winSettingsBtn->setText(tr("Windows Default Apps"));

    populateLanguageMenu();
    reloadAll();
}

void MainWindow::onLanguageSelected(const QString &langCode)
{
    if (!m_locManager) {
        return;
    }
    const QString sanitized = LanguageResolver::sanitizeConfigLanguage(langCode);
    m_cliLangOverride.clear();
    if (m_config.language == sanitized) {
        populateLanguageMenu();
        return;
    }
    m_config.language = sanitized;
    saveConfigQuietly();

    m_locManager->applyPreference(m_config.language);
    retranslateUi();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    const QEvent::Type type = event->type();

    if (watched == m_detailName && type == QEvent::MouseButtonDblClick) {
        if (selectedEntry() != nullptr) {
            beginDetailInlineRename();
            return true;
        }
    }

    if (m_inlineDetailRenaming) {
        if (watched == m_detailNameEdit) {
            if (type == QEvent::KeyPress) {
                auto *ke = static_cast<QKeyEvent *>(event);
                if (ke->key() == Qt::Key_Escape) {
                    cancelDetailInlineRename();
                    return true;
                }
                if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                    commitDetailInlineRename();
                    return true;
                }
            } else if (type == QEvent::FocusOut) {
                auto *fe = static_cast<QFocusEvent *>(event);
                if (fe->reason() != Qt::PopupFocusReason) {
                    commitDetailInlineRename();
                }
            }
        } else if (type == QEvent::ApplicationDeactivate || type == QEvent::NonClientAreaMouseButtonPress) {
            commitDetailInlineRename();
        } else if (type == QEvent::MouseButtonPress) {
            auto *w = qobject_cast<QWidget *>(watched);
            const bool insideEditor = (w == m_detailNameEdit) || (w && m_detailNameEdit->isAncestorOf(w));
            const bool isPopup = (w && w->window() && w->window()->windowFlags().testFlag(Qt::Popup));
            if (!insideEditor && !isPopup) {
                if (w == m_detailRenameBtn) {
                    m_skipNextDetailRenameClick = true;
                    QTimer::singleShot(0, this, [this]() { m_skipNextDetailRenameClick = false; });
                }
                commitDetailInlineRename();
            }
        }
    }

    if (!m_activeListEditor.isNull()) {
        QLineEdit *ed = m_activeListEditor.data();
        if (watched == ed) {
            if (type == QEvent::KeyPress) {
                auto *ke = static_cast<QKeyEvent *>(event);
                if (ke->key() == Qt::Key_Escape) {
                    cancelListInlineRename();
                    return true;
                }
                if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                    commitListInlineRename();
                    return true;
                }
            } else if (type == QEvent::FocusOut) {
                auto *fe = static_cast<QFocusEvent *>(event);
                if (fe->reason() != Qt::PopupFocusReason) {
                    commitListInlineRename();
                }
            }
        } else if (type == QEvent::ApplicationDeactivate || type == QEvent::NonClientAreaMouseButtonPress) {
            commitListInlineRename();
        } else if (type == QEvent::MouseButtonPress) {
            auto *w = qobject_cast<QWidget *>(watched);
            const bool insideEditor = (w == ed) || (w && ed->isAncestorOf(w));
            const bool isPopup = (w && w->window() && w->window()->windowFlags().testFlag(Qt::Popup));
            if (!insideEditor && !isPopup) {
                commitListInlineRename();
            }
        }
    }

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::setupTray()
{
    if (!m_trayEnabled || !QSystemTrayIcon::isSystemTrayAvailable()) {
        return;
    }

    m_trayMenu = new QMenu(this);
    m_trayIcon = new QSystemTrayIcon(IconHelper::appBadgeIcon(), this);
    m_trayIcon->setToolTip(tr("Default Browser Shortcut Switcher"));
    m_trayIcon->setContextMenu(m_trayMenu);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, &MainWindow::onTrayActivated);
    m_trayIcon->show();
}

void MainWindow::reloadAll(const QString &selectItemId)
{
    cancelDetailInlineRename();
    cancelListInlineRename();

    QString preserveId = selectItemId;
    if (preserveId.isEmpty()) {
        if (const ShortcutEntry *prev = selectedEntry()) {
            preserveId = prev->id;
        }
    }

    StateStore::normalizeConfig(&m_config);
    if (m_currentGroupId != allGroupsFilterId() && !findGroupById(m_currentGroupId)) {
        m_currentGroupId = allGroupsFilterId();
    }

    m_catalog = m_service->loadCatalogShortcuts(m_config);
    m_status = m_service->queryStatus(m_catalog.shortcuts);

    populateGroupList();
    updateGroupHeader();
    populateShortcutList(preserveId);
    updateStatusCard();
    updateDetailPanel();
    rebuildTrayMenu();

    int validCount = 0;
    for (const ShortcutEntry &e : m_catalog.shortcuts) {
        if (e.valid) {
            ++validCount;
        }
    }

    QString summary = tr("Library: %1 group(s), %2 valid shortcut(s)")
                          .arg(m_config.groups.size())
                          .arg(validCount);
    if (m_catalog.invalidCount > 0) {
        summary += tr(" (%1 invalid)").arg(m_catalog.invalidCount);
    }
    summary += tr(" · HKCU only, no admin required");
    m_footerSummary->setText(summary);
}

void MainWindow::populateGroupList()
{
    m_groupList->blockSignals(true);
    m_groupList->clear();

    QHash<QString, int> counts;
    for (const ShortcutEntry &e : m_catalog.shortcuts) {
        counts[e.groupId] += 1;
    }

    int rowToSelect = 0;

    auto *allItem = new QListWidgetItem(tr("All Shortcuts"), m_groupList);
    allItem->setData(GroupItemDelegate::RoleGroupId, allGroupsFilterId());
    allItem->setData(GroupItemDelegate::RoleGroupNote, QString());
    allItem->setData(GroupItemDelegate::RoleGroupCount, m_catalog.shortcuts.size());
    allItem->setToolTip(tr("Show shortcuts from all groups"));

    for (int i = 0; i < m_config.groups.size(); ++i) {
        const ShortcutGroup &g = m_config.groups[i];
        auto *item = new QListWidgetItem(g.name, m_groupList);
        item->setData(GroupItemDelegate::RoleGroupId, g.id);
        item->setData(GroupItemDelegate::RoleGroupNote, g.note);
        item->setData(GroupItemDelegate::RoleGroupCount, counts.value(g.id, 0));
        item->setToolTip(g.note.isEmpty()
                             ? g.name
                             : tr("%1\nNote: %2").arg(g.name, g.note));
        if (g.id == m_currentGroupId) {
            rowToSelect = i + 1;
        }
    }

    m_groupList->setCurrentRow(rowToSelect);
    m_groupList->blockSignals(false);

    const bool isRealGroup = (m_currentGroupId != allGroupsFilterId() && findGroupById(m_currentGroupId) != nullptr);
    m_editGroupSideBtn->setEnabled(isRealGroup);
    m_delGroupSideBtn->setEnabled(isRealGroup && m_currentGroupId != defaultGroupId());
}

void MainWindow::updateGroupHeader()
{
    if (m_currentGroupId == allGroupsFilterId()) {
        m_listHeaderTitle->setText(tr("All Shortcuts"));
        m_editGroupInlineBtn->setVisible(false);
        m_groupNoteBanner->setVisible(false);
        return;
    }

    const ShortcutGroup *g = findGroupById(m_currentGroupId);
    if (!g) {
        m_listHeaderTitle->setText(tr("All Shortcuts"));
        m_editGroupInlineBtn->setVisible(false);
        m_groupNoteBanner->setVisible(false);
        return;
    }

    m_listHeaderTitle->setText(g->name);
    m_editGroupInlineBtn->setVisible(true);
    if (!g->note.trimmed().isEmpty()) {
        m_groupNoteLabel->setText(tr("Group Note: %1").arg(g->note));
        m_groupNoteBanner->setVisible(true);
    } else {
        m_groupNoteBanner->setVisible(false);
    }
}

QList<ShortcutEntry> MainWindow::filteredShortcuts() const
{
    QList<ShortcutEntry> result;
    const QString query = m_searchEdit ? m_searchEdit->text().trimmed() : QString();

    for (const ShortcutEntry &e : m_catalog.shortcuts) {
        if (m_currentGroupId != allGroupsFilterId() && e.groupId != m_currentGroupId) {
            continue;
        }
        if (!query.isEmpty()) {
            const bool match = e.displayName.contains(query, Qt::CaseInsensitive)
                || e.note.contains(query, Qt::CaseInsensitive)
                || e.groupName.contains(query, Qt::CaseInsensitive)
                || e.targetExe.contains(query, Qt::CaseInsensitive)
                || e.arguments.contains(query, Qt::CaseInsensitive)
                || e.userDataDir.contains(query, Qt::CaseInsensitive);
            if (!match) {
                continue;
            }
        }
        result.append(e);
    }
    return result;
}

void MainWindow::populateShortcutList(const QString &preserveItemId)
{
    const QList<ShortcutEntry> items = filteredShortcuts();
    const bool showGroupBadge = (m_currentGroupId == allGroupsFilterId() && m_config.groups.size() > 1);

    m_shortcutList->blockSignals(true);
    m_shortcutList->clear();

    int rowToSelect = -1;
    int activeRow = -1;

    for (int i = 0; i < items.size(); ++i) {
        const ShortcutEntry &entry = items[i];
        const bool isActive = !m_status.matchedShortcutId.isEmpty() && entry.id == m_status.matchedShortcutId;

        auto *item = new QListWidgetItem(m_shortcutList);
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        item->setText(entry.displayName);
        item->setIcon(IconHelper::iconForShortcut(entry));
        item->setData(ShortcutItemDelegate::RoleItemId, entry.id);
        item->setData(ShortcutItemDelegate::RoleSubtitle, buildCardSubtitle(entry));
        item->setData(ShortcutItemDelegate::RoleGroupTag, showGroupBadge ? entry.groupName : QString());
        item->setData(ShortcutItemDelegate::RoleValid, entry.valid);
        item->setData(ShortcutItemDelegate::RoleActive, isActive);

        QString tip = tr("Name: %1\nGroup: %2").arg(entry.displayName, entry.groupName);
        if (!entry.note.isEmpty()) {
            tip += tr("\nNote: %1").arg(entry.note);
        }
        tip += entry.valid
            ? tr("\nCommand: %1").arg(isolateLtr(entry.generatedCommand))
            : tr("\nError: %1").arg(entry.validationMessage);
        item->setToolTip(tip);

        if (isActive) {
            activeRow = i;
        }
        if (!preserveItemId.isEmpty() && entry.id == preserveItemId) {
            rowToSelect = i;
        }
    }

    if (rowToSelect < 0) {
        rowToSelect = (activeRow >= 0) ? activeRow : (m_shortcutList->count() > 0 ? 0 : -1);
    }
    if (rowToSelect >= 0) {
        m_shortcutList->setCurrentRow(rowToSelect);
    }

    m_shortcutList->blockSignals(false);

    const bool empty = items.isEmpty();
    const bool hasSearch = !m_searchEdit->text().trimmed().isEmpty();
    m_shortcutList->setVisible(!empty);
    m_emptyWidget->setVisible(empty);

    if (empty) {
        if (hasSearch) {
            m_emptyStateLabel->setText(
                tr("No browser shortcuts match \"%1\".").arg(m_searchEdit->text().trimmed()));
            m_emptyCreateBtn->setVisible(false);
            m_emptyImportBtn->setVisible(false);
            m_emptyClearSearchBtn->setVisible(true);
        } else {
            m_emptyStateLabel->setText(
                tr("No shortcuts in this group yet.\nClick below to create or import browser shortcuts, or drop shortcuts onto this window."));
            m_emptyCreateBtn->setVisible(true);
            m_emptyImportBtn->setVisible(true);
            m_emptyClearSearchBtn->setVisible(false);
        }
    }

    m_listCountLabel->setText(tr("%1 item(s)").arg(items.size()));
}

void MainWindow::updateStatusCard()
{
    m_warningBanner->setVisible(false);
    m_warningActionMode = 0;

    if (!m_status.ok) {
        m_statusBadge->setText(tr("Read Error"));
        m_statusBadge->setObjectName(QStringLiteral("statusBadgeWarn"));
        m_statusTitle->setText(tr("Unable to detect current default browser"));
        m_statusSub->setText(m_status.errorMessage);
        m_revertBtn->setEnabled(false);
        style()->unpolish(m_statusBadge);
        style()->polish(m_statusBadge);
        return;
    }

    QStringList progSummary;
    for (const ProgIdInfo &p : m_status.protocols) {
        progSummary << isolateLtr(QStringLiteral("%1 -> %2 (%3)").arg(p.protocol.toUpper(), p.progId, p.source));
    }

    if (!m_status.matchedShortcutName.isEmpty()) {
        m_statusBadge->setText(tr("Redirected"));
        m_statusBadge->setObjectName(QStringLiteral("statusBadgeActive"));
        m_statusTitle->setText(tr("Active Default: %1").arg(m_status.matchedShortcutName));
    } else if (m_status.state.present) {
        m_statusBadge->setText(tr("Redirected"));
        m_statusBadge->setObjectName(QStringLiteral("statusBadgeActive"));
        const QString label = m_status.state.shortcutName.isEmpty()
            ? tr("Active (not in built-in library)")
            : tr("%1 (not in built-in library)").arg(m_status.state.shortcutName);
        m_statusTitle->setText(tr("Active Default: %1").arg(label));
    } else if (m_status.hasUnmanagedHkcuOverride) {
        m_statusBadge->setText(tr("External Override"));
        m_statusBadge->setObjectName(QStringLiteral("statusBadgeWarn"));
        m_statusTitle->setText(tr("Detected unmanaged user-level command override"));
    } else {
        m_statusBadge->setText(tr("System Default"));
        m_statusBadge->setObjectName(QStringLiteral("statusBadgeDefault"));
        m_statusTitle->setText(tr("Using system default browser configuration"));
    }

    style()->unpolish(m_statusBadge);
    style()->polish(m_statusBadge);

    const QString effectiveDisplay = m_status.primaryEffectiveCommand.isEmpty()
        ? tr("(no command found)")
        : isolateLtr(m_status.primaryEffectiveCommand);
    m_statusSub->setText(tr("%1\nEffective command: %2")
                             .arg(progSummary.join(QStringLiteral("  |  ")), effectiveDisplay));

    m_revertBtn->setEnabled(m_status.state.present);

    if (m_status.hasBlockingHandler) {
        m_warningLabel->setText(m_status.blockingReason);
        m_warningActionBtn->setText(tr("Open Default Apps"));
        m_warningActionBtn->setVisible(true);
        m_warningActionMode = 1;
        m_warningBanner->setVisible(true);
    } else if (m_status.stateTampered) {
        m_warningLabel->setText(
            tr("Warning: The recorded HKCU command override was modified or removed externally. Re-applying will overwrite it; Restore Default will restore the saved backup."));
        m_warningActionBtn->setVisible(false);
        m_warningBanner->setVisible(true);
    } else if (m_status.hasUnmanagedHkcuOverride) {
        m_warningLabel->setText(
            tr("Note: No backup state file was found, but an HKCU override exists while HKLM retains the system default. You can apply a shortcut or clear the override."));
        m_warningActionBtn->setText(tr("Clear && Fallback"));
        m_warningActionBtn->setVisible(true);
        m_warningActionMode = 2;
        m_warningBanner->setVisible(true);
    }
}

void MainWindow::updateDetailPanel()
{
    cancelDetailInlineRename();

    const ShortcutEntry *entry = selectedEntry();
    if (!entry) {
        m_detailIcon->clear();
        m_detailName->setText(tr("No Shortcut Selected"));
        m_detailName->setCursor(Qt::ArrowCursor);
        m_detailMeta->setText(tr("Select, create, or import a shortcut from the list"));
        m_detailRenameBtn->setEnabled(false);
        m_detailNoteBox->setVisible(false);
        m_detailTargetExe->setText(QStringLiteral("-"));
        m_detailArgs->setText(QStringLiteral("-"));
        m_detailProfile->setText(QStringLiteral("-"));
        m_detailLnkPath->setText(QStringLiteral("-"));
        m_commandPreview->clear();
        m_editBtn->setEnabled(false);
        m_copyCmdBtn->setEnabled(false);
        m_launchBtn->setEnabled(false);
        m_deleteBtn->setEnabled(false);
        m_applyBtn->setEnabled(false);
        m_applyBtn->setText(tr("Set as Default Browser"));
        return;
    }

    const QIcon icon = IconHelper::iconForShortcut(*entry);
    m_detailIcon->setPixmap(icon.pixmap(36, 36));
    m_detailName->setText(entry->displayName);
    m_detailName->setCursor(Qt::IBeamCursor);
    m_detailMeta->setText(entry->valid
                              ? tr("Group: %1 · %2").arg(entry->groupName, browserFamilyDisplayName(entry->browserFamily))
                              : tr("Group: %1 · Invalid Shortcut").arg(entry->groupName));
    m_detailRenameBtn->setEnabled(true);

    if (!entry->note.trimmed().isEmpty()) {
        m_detailNoteLabel->setText(tr("Note: %1").arg(entry->note));
        m_detailNoteBox->setVisible(true);
    } else {
        m_detailNoteBox->setVisible(false);
    }

    m_detailTargetExe->setText(entry->targetExe.isEmpty() ? tr("(unresolved)") : isolateLtr(entry->targetExe));
    m_detailArgs->setText(entry->arguments.isEmpty() ? tr("(none)") : isolateLtr(entry->arguments));
    m_detailLnkPath->setText(isolateLtr(QStringLiteral("shortcuts\\%1").arg(entry->lnkFileName)));
    m_detailLnkPath->setToolTip(entry->lnkPath);

    if (!entry->valid) {
        m_detailProfile->setText(entry->validationMessage);
        m_commandPreview->setPlainText(tr("(Cannot build command: %1)").arg(entry->validationMessage));
    } else {
        QString profileText = entry->profileHint.isEmpty() ? tr("Standard Default Profile") : entry->profileHint;
        if (!entry->userDataDir.isEmpty() && !QFileInfo::exists(entry->userDataDir)) {
            profileText += tr(" (folder not yet created; browser will create it on launch)");
        }
        m_detailProfile->setText(profileText);
        m_commandPreview->setPlainText(entry->generatedCommand);
    }

    const bool isActive = !m_status.matchedShortcutId.isEmpty() && entry->id == m_status.matchedShortcutId;

    m_editBtn->setEnabled(true);
    m_copyCmdBtn->setEnabled(entry->valid);
    m_launchBtn->setEnabled(entry->valid && lnkPathExists(entry->lnkPath));
    m_deleteBtn->setEnabled(true);
    m_applyBtn->setEnabled(entry->valid && m_status.ok && !m_status.hasBlockingHandler);
    m_applyBtn->setText(isActive
                            ? tr("Currently Active (Re-apply)")
                            : tr("Set as Default Browser"));
}

void MainWindow::rebuildTrayMenu()
{
    if (!m_trayIcon || !m_trayMenu) {
        return;
    }

    m_trayMenu->clear();

    const QString headerText = m_status.matchedShortcutName.isEmpty()
        ? tr("Active: System Default / Unmatched")
        : tr("Active: %1").arg(m_status.matchedShortcutName);
    QAction *headerAct = m_trayMenu->addAction(headerText);
    headerAct->setEnabled(false);
    m_trayMenu->addSeparator();

    bool addedAny = false;
    const bool useSubmenus = (m_config.groups.size() > 1);

    auto addShortcutAction = [this](QMenu *targetMenu, const ShortcutEntry &entry) {
        QAction *act = targetMenu->addAction(IconHelper::iconForShortcut(entry), entry.displayName);
        act->setCheckable(true);
        act->setChecked(!m_status.matchedShortcutId.isEmpty() && entry.id == m_status.matchedShortcutId);
        const QString itemId = entry.id;
        connect(act, &QAction::triggered, this, [this, itemId]() {
            if (const ShortcutEntry *found = findEntryById(itemId)) {
                applyShortcutEntry(*found, true);
            }
        });
    };

    if (useSubmenus) {
        for (const ShortcutGroup &g : m_config.groups) {
            QList<ShortcutEntry> groupEntries;
            for (const ShortcutEntry &e : m_catalog.shortcuts) {
                if (e.valid && e.groupId == g.id) {
                    groupEntries.append(e);
                }
            }
            if (groupEntries.isEmpty()) {
                continue;
            }
            addedAny = true;
            QMenu *sub = m_trayMenu->addMenu(QStringLiteral("%1 (%2)").arg(g.name).arg(groupEntries.size()));
            for (const ShortcutEntry &e : groupEntries) {
                addShortcutAction(sub, e);
            }
        }
    } else {
        for (const ShortcutEntry &e : m_catalog.shortcuts) {
            if (!e.valid) {
                continue;
            }
            addedAny = true;
            addShortcutAction(m_trayMenu, e);
        }
    }

    if (!addedAny) {
        QAction *noneAct = m_trayMenu->addAction(tr("(No valid shortcuts in library)"));
        noneAct->setEnabled(false);
    }

    m_trayMenu->addSeparator();
    m_trayMenu->addAction(tr("Launch Active Browser"), this, &MainWindow::onLaunchActiveBrowser);

    QAction *revertAct = m_trayMenu->addAction(tr("Restore Default"), this, &MainWindow::onRevertDefault);
    revertAct->setEnabled(m_status.state.present);

    m_trayMenu->addSeparator();
    m_trayMenu->addAction(tr("Show Main Window"), this, [this]() {
        showNormal();
        raise();
        activateWindow();
    });
    m_trayMenu->addAction(tr("Quit"), this, [this]() {
        m_reallyQuitting = true;
        qApp->quit();
    });

    m_trayIcon->setToolTip(m_status.matchedShortcutName.isEmpty()
                               ? tr("Default Browser Shortcut Switcher")
                               : tr("Default Browser: %1").arg(m_status.matchedShortcutName));
}

void MainWindow::beginDetailInlineRename()
{
    commitListInlineRename();
    const ShortcutEntry *entry = selectedEntry();
    if (!entry) {
        return;
    }

    m_inlineDetailItemId = entry->id;
    m_inlineDetailRenaming = true;
    m_detailRenameBtn->setText(tr("Done"));
    m_detailNameEdit->setText(entry->displayName);
    m_detailNameStack->setCurrentIndex(1);
    m_detailNameEdit->setFocus(Qt::OtherFocusReason);
    m_detailNameEdit->selectAll();
}

void MainWindow::commitDetailInlineRename()
{
    if (!m_inlineDetailRenaming) {
        return;
    }
    m_inlineDetailRenaming = false;

    const QString itemId = m_inlineDetailItemId;
    m_inlineDetailItemId.clear();
    const QString newName = m_detailNameEdit->text().trimmed();
    m_detailNameStack->setCurrentIndex(0);
    m_detailRenameBtn->setText(tr("Rename"));

    if (itemId.isEmpty() || newName.isEmpty()) {
        return;
    }

    const ShortcutEntry *entry = findEntryById(itemId);
    if (!entry || entry->displayName == newName) {
        return;
    }

    onInlineRenameCommitted(itemId, newName);
}

void MainWindow::cancelDetailInlineRename()
{
    if (!m_inlineDetailRenaming) {
        return;
    }
    m_inlineDetailRenaming = false;
    m_inlineDetailItemId.clear();
    m_detailNameStack->setCurrentIndex(0);
    m_detailRenameBtn->setText(tr("Rename"));
}

void MainWindow::commitListInlineRename()
{
    if (m_activeListEditor.isNull()) {
        return;
    }
    QLineEdit *ed = m_activeListEditor.data();
    m_activeListEditor.clear();
    if (m_shortcutDelegate) {
        m_shortcutDelegate->finishEditor(ed, true);
    }
}

void MainWindow::cancelListInlineRename()
{
    if (m_activeListEditor.isNull()) {
        return;
    }
    QLineEdit *ed = m_activeListEditor.data();
    m_activeListEditor.clear();
    if (m_shortcutDelegate) {
        m_shortcutDelegate->finishEditor(ed, false);
    }
}

void MainWindow::applyLocalRenameRefresh(const QString &itemId, const QString &newName)
{
    for (ShortcutEntry &e : m_catalog.shortcuts) {
        if (e.id == itemId) {
            e.customName = newName;
            e.displayName = newName;
            break;
        }
    }

    for (int i = 0; i < m_shortcutList->count(); ++i) {
        QListWidgetItem *item = m_shortcutList->item(i);
        if (item->data(ShortcutItemDelegate::RoleItemId).toString() == itemId) {
            item->setText(newName);
            if (const ShortcutEntry *entry = findEntryById(itemId)) {
                QString tip = tr("Name: %1\nGroup: %2").arg(entry->displayName, entry->groupName);
                if (!entry->note.isEmpty()) {
                    tip += tr("\nNote: %1").arg(entry->note);
                }
                tip += entry->valid
                    ? tr("\nCommand: %1").arg(isolateLtr(entry->generatedCommand))
                    : tr("\nError: %1").arg(entry->validationMessage);
                item->setToolTip(tip);
            }
            break;
        }
    }

    if (const ShortcutEntry *cur = selectedEntry(); cur && cur->id == itemId) {
        m_detailName->setText(newName);
    }

    if (m_status.matchedShortcutId == itemId) {
        m_status.matchedShortcutName = newName;
        m_statusTitle->setText(tr("Active Default: %1").arg(newName));
    }

    rebuildTrayMenu();
}

void MainWindow::onGroupSelectionChanged()
{
    QListWidgetItem *item = m_groupList->currentItem();
    if (!item) {
        return;
    }
    const QString gid = item->data(GroupItemDelegate::RoleGroupId).toString();
    if (gid.isEmpty()) {
        return;
    }
    m_currentGroupId = gid;
    m_config.lastSelectedGroupId = gid;
    saveConfigQuietly();

    const bool isRealGroup = (m_currentGroupId != allGroupsFilterId() && findGroupById(m_currentGroupId) != nullptr);
    m_editGroupSideBtn->setEnabled(isRealGroup);
    m_delGroupSideBtn->setEnabled(isRealGroup && m_currentGroupId != defaultGroupId());

    updateGroupHeader();
    populateShortcutList();
    updateDetailPanel();
}

void MainWindow::onGroupContextMenu(const QPoint &pos)
{
    QListWidgetItem *item = m_groupList->itemAt(pos);
    QMenu menu(this);

    menu.addAction(tr("+ New Group..."), this, &MainWindow::onCreateGroup);

    if (item) {
        m_groupList->setCurrentItem(item);
        const QString gid = item->data(GroupItemDelegate::RoleGroupId).toString();
        if (gid != allGroupsFilterId()) {
            menu.addSeparator();
            menu.addAction(tr("Edit Group && Note..."), this, [this, gid]() { editGroupById(gid); });

            int idx = -1;
            for (int i = 0; i < m_config.groups.size(); ++i) {
                if (m_config.groups[i].id == gid) {
                    idx = i;
                    break;
                }
            }
            QAction *upAct = menu.addAction(tr("Move Up"), this, [this, gid]() { moveGroupById(gid, -1); });
            upAct->setEnabled(idx > 0);
            QAction *downAct = menu.addAction(tr("Move Down"), this, [this, gid]() { moveGroupById(gid, 1); });
            downAct->setEnabled(idx >= 0 && idx < m_config.groups.size() - 1);

            menu.addSeparator();
            menu.addAction(tr("Import Shortcut to This Group..."), this, [this, gid]() {
                const QString startDir = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
                const QStringList files = QFileDialog::getOpenFileNames(
                    this, tr("Import Browser Shortcuts"), startDir, tr("Windows Shortcuts (*.lnk)"));
                if (!files.isEmpty()) {
                    importFilesIntoGroup(files, gid);
                }
            });

            menu.addSeparator();
            QAction *delAct = menu.addAction(tr("Delete Group..."), this, [this, gid]() { deleteGroupById(gid); });
            delAct->setEnabled(gid != defaultGroupId());
        }
    }

    menu.exec(m_groupList->viewport()->mapToGlobal(pos));
}

void MainWindow::onCreateGroup()
{
    GroupEditorDialog dlg(tr("New Group"), QString(), QString(), this);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }

    QString newId;
    const OperationResult res = m_service->createGroup(&m_config, dlg.groupName(), dlg.groupNote(), &newId);
    if (!res.ok) {
        QMessageBox::warning(this, tr("Create Group Failed"), res.message);
        return;
    }

    m_currentGroupId = newId;
    m_config.lastSelectedGroupId = newId;
    saveConfigQuietly();
    reloadAll();
    showStatusToast(res.message);
}

void MainWindow::onEditCurrentGroup()
{
    if (m_currentGroupId != allGroupsFilterId()) {
        editGroupById(m_currentGroupId);
    }
}

void MainWindow::onDeleteCurrentGroup()
{
    if (m_currentGroupId != allGroupsFilterId() && m_currentGroupId != defaultGroupId()) {
        deleteGroupById(m_currentGroupId);
    }
}

void MainWindow::editGroupById(const QString &groupId)
{
    const ShortcutGroup *g = findGroupById(groupId);
    if (!g) {
        return;
    }

    GroupEditorDialog dlg(tr("Edit Group & Note"), g->name, g->note, this);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }

    const OperationResult res = m_service->updateGroup(&m_config, groupId, dlg.groupName(), dlg.groupNote());
    if (!res.ok) {
        QMessageBox::warning(this, tr("Update Group Failed"), res.message);
        return;
    }

    reloadAll();
    showStatusToast(res.message);
}

void MainWindow::moveGroupById(const QString &groupId, int delta)
{
    const OperationResult res = m_service->moveGroup(&m_config, groupId, delta);
    if (!res.ok) {
        showStatusToast(res.message, true);
        return;
    }
    reloadAll();
    showStatusToast(res.message);
}

void MainWindow::deleteGroupById(const QString &groupId)
{
    const ShortcutGroup *g = findGroupById(groupId);
    if (!g) {
        return;
    }
    if (groupId == defaultGroupId()) {
        QMessageBox::information(this, tr("Notice"), tr("The default group cannot be deleted (you can edit its name and note)."));
        return;
    }

    int itemCount = 0;
    for (const CatalogItem &item : m_config.shortcuts) {
        if (item.groupId == groupId) {
            ++itemCount;
        }
    }

    bool deleteItems = false;
    if (itemCount > 0) {
        QMessageBox box(this);
        box.setIcon(QMessageBox::Question);
        box.setWindowTitle(tr("Delete Group \"%1\"").arg(g->name));
        box.setText(tr("This group contains %1 shortcut(s). How would you like to proceed?").arg(itemCount));
        QPushButton *moveBtn = box.addButton(tr("Delete Group Only (Move to Default)"), QMessageBox::AcceptRole);
        QPushButton *wipeBtn = box.addButton(tr("Delete Group and All Shortcuts"), QMessageBox::DestructiveRole);
        box.addButton(tr("Cancel"), QMessageBox::RejectRole);
        box.setDefaultButton(moveBtn);
        box.exec();

        if (box.clickedButton() == moveBtn) {
            deleteItems = false;
        } else if (box.clickedButton() == wipeBtn) {
            deleteItems = true;
        } else {
            return;
        }
    } else {
        const auto btn = QMessageBox::question(
            this,
            tr("Confirm Delete Group"),
            tr("Delete empty group \"%1\"?").arg(g->name),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (btn != QMessageBox::Yes) {
            return;
        }
    }

    const OperationResult res = m_service->deleteGroup(&m_config, groupId, deleteItems);
    if (!res.ok) {
        QMessageBox::warning(this, tr("Delete Group Failed"), res.message);
        return;
    }

    if (m_currentGroupId == groupId) {
        m_currentGroupId = allGroupsFilterId();
    }
    reloadAll();
    showStatusToast(res.message);
}

void MainWindow::onCreateShortcut()
{
    const QString targetGroup = activeTargetGroupIdForCreate();
    ShortcutEditorDialog dlg(m_config.groups, targetGroup, nullptr, this);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }

    QString newId;
    const OperationResult res = m_service->createShortcutItem(
        &m_config,
        dlg.selectedGroupId(),
        dlg.customName(),
        dlg.note(),
        dlg.writeSpec(),
        &newId);
    if (!res.ok) {
        QMessageBox::warning(this, tr("Create Shortcut Failed"), res.message);
        return;
    }

    if (m_currentGroupId != allGroupsFilterId() && m_currentGroupId != dlg.selectedGroupId()) {
        m_currentGroupId = dlg.selectedGroupId();
        m_config.lastSelectedGroupId = m_currentGroupId;
        saveConfigQuietly();
    }

    reloadAll(newId);
    showStatusToast(res.message);
}

void MainWindow::onImportShortcutFiles()
{
    const QString startDir = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    const QStringList files = QFileDialog::getOpenFileNames(
        this,
        tr("Import Browser Shortcuts to Built-in Library"),
        startDir,
        tr("Windows Shortcuts (*.lnk)"));
    if (files.isEmpty()) {
        return;
    }
    importFilesIntoGroup(files, activeTargetGroupIdForCreate());
}

void MainWindow::importFilesIntoGroup(const QStringList &paths, const QString &targetGroupId)
{
    const ImportResult res = m_service->importShortcutFiles(&m_config, paths, targetGroupId, false);
    const ShortcutGroup *g = findGroupById(targetGroupId);
    const QString groupName = g ? g->name : QCoreApplication::translate("Core", "Default Group");

    const QString firstId = res.importedIds.isEmpty() ? QString() : res.importedIds.first();
    reloadAll(firstId);

    QStringList summaryParts;
    summaryParts << tr("Imported %1 shortcut(s) into \"%2\"").arg(res.importedIds.size()).arg(groupName);
    if (res.skippedDuplicateCount > 0) {
        summaryParts << tr("%1 duplicate(s) skipped").arg(res.skippedDuplicateCount);
    }
    if (res.ignoredNonLnkCount > 0) {
        summaryParts << tr("%1 non-.lnk file(s) ignored").arg(res.ignoredNonLnkCount);
    }
    if (res.failedCount > 0) {
        summaryParts << tr("%1 failed").arg(res.failedCount);
    }
    const QString msg = summaryParts.join(tr(", "));
    showStatusToast(msg, res.importedIds.isEmpty() && res.failedCount > 0);
    if (!res.errorMessages.isEmpty()) {
        QMessageBox::warning(this, tr("Some Shortcuts Failed to Import"),
                             msg + QStringLiteral("\n\n") + res.errorMessages.join(QLatin1Char('\n')));
    }
}

void MainWindow::importFolderIntoGroup(const QString &dirPath, const QString &targetGroupId)
{
    const ImportResult res = m_service->importShortcutsFromDirectory(&m_config, dirPath, targetGroupId);
    const ShortcutGroup *g = findGroupById(targetGroupId);
    const QString groupName = g ? g->name : QCoreApplication::translate("Core", "Default Group");

    const QString firstId = res.importedIds.isEmpty() ? QString() : res.importedIds.first();
    reloadAll(firstId);

    QStringList summaryParts;
    summaryParts << tr("Imported %1 shortcut(s) into \"%2\"").arg(res.importedIds.size()).arg(groupName);
    if (res.skippedDuplicateCount > 0) {
        summaryParts << tr("%1 duplicate(s) skipped").arg(res.skippedDuplicateCount);
    }
    if (res.ignoredNonLnkCount > 0) {
        summaryParts << tr("%1 non-.lnk file(s) ignored").arg(res.ignoredNonLnkCount);
    }
    if (res.failedCount > 0) {
        summaryParts << tr("%1 failed").arg(res.failedCount);
    }
    const QString msg = summaryParts.join(tr(", "));
    showStatusToast(msg, res.importedIds.isEmpty() && res.failedCount > 0);
    if (!res.errorMessages.isEmpty()) {
        QMessageBox::warning(this, tr("Import Notice"),
                             msg + QStringLiteral("\n\n") + res.errorMessages.join(QLatin1Char('\n')));
    }
}

void MainWindow::onSearchTextChanged(const QString &text)
{
    Q_UNUSED(text);
    populateShortcutList();
    updateDetailPanel();
}

void MainWindow::onShortcutSelectionChanged()
{
    updateDetailPanel();
}

void MainWindow::onShortcutDoubleClicked(QListWidgetItem *item)
{
    if (!item) {
        return;
    }

    const QPoint vpPos = m_shortcutList->viewport()->mapFromGlobal(QCursor::pos());
    const QRect itemRect = m_shortcutList->visualItemRect(item);
    const QModelIndex idx = m_shortcutList->indexFromItem(item);
    const QRect titleRect = ShortcutItemDelegate::titleHitRect(
        itemRect, m_shortcutList->font(), m_shortcutList->layoutDirection(), idx);

    if (titleRect.contains(vpPos)) {
        commitDetailInlineRename();
        m_shortcutList->setCurrentItem(item);
        m_shortcutList->editItem(item);
        return;
    }

    const ShortcutEntry *entry = findEntryById(item->data(ShortcutItemDelegate::RoleItemId).toString());
    if (!entry || !entry->valid) {
        return;
    }
    applyShortcutEntry(*entry, false);
}

void MainWindow::onShortcutContextMenu(const QPoint &pos)
{
    QListWidgetItem *item = m_shortcutList->itemAt(pos);
    if (!item) {
        return;
    }
    m_shortcutList->setCurrentItem(item);
    const ShortcutEntry *entry = findEntryById(item->data(ShortcutItemDelegate::RoleItemId).toString());
    if (!entry) {
        return;
    }

    QMenu menu(this);
    QAction *applyAct = menu.addAction(tr("Set as Default Browser"), this, &MainWindow::onApplySelected);
    applyAct->setEnabled(entry->valid && m_status.ok && !m_status.hasBlockingHandler);

    menu.addAction(tr("Rename"), this, &MainWindow::onInlineRenameFromList);
    menu.addAction(tr("Edit Shortcut && Note..."), this, &MainWindow::onEditSelected);

    if (m_config.groups.size() > 1) {
        QMenu *moveMenu = menu.addMenu(tr("Move to Group"));
        const QString itemId = entry->id;
        for (const ShortcutGroup &g : m_config.groups) {
            QAction *gAct = moveMenu->addAction(g.name);
            gAct->setCheckable(true);
            gAct->setChecked(g.id == entry->groupId);
            const QString targetGid = g.id;
            connect(gAct, &QAction::triggered, this, [this, itemId, targetGid]() {
                const OperationResult res = m_service->moveShortcutToGroup(&m_config, itemId, targetGid);
                if (!res.ok) {
                    QMessageBox::warning(this, tr("Move Failed"), res.message);
                    return;
                }
                reloadAll(itemId);
                showStatusToast(res.message);
            });
        }
    }

    menu.addSeparator();
    QAction *launchAct = menu.addAction(tr("Launch This Shortcut"), this, &MainWindow::onLaunchSelectedShortcut);
    launchAct->setEnabled(entry->valid && lnkPathExists(entry->lnkPath));

    QAction *copyAct = menu.addAction(tr("Copy Registry Command"), this, &MainWindow::onCopyCommand);
    copyAct->setEnabled(entry->valid);

    QAction *exportAct = menu.addAction(tr("Export .lnk Copy to..."), this, &MainWindow::onExportSelected);
    exportAct->setEnabled(lnkPathExists(entry->lnkPath));

    QAction *revealAct = menu.addAction(tr("Show Built-in File in Explorer"), this, &MainWindow::onRevealSelectedLocation);
    revealAct->setEnabled(lnkPathExists(entry->lnkPath));

    menu.addSeparator();
    menu.addAction(tr("Delete Shortcut"), this, &MainWindow::onDeleteSelected);

    menu.exec(m_shortcutList->viewport()->mapToGlobal(pos));
}

void MainWindow::onInlineRenameFromList()
{
    commitDetailInlineRename();
    QListWidgetItem *item = m_shortcutList->currentItem();
    if (!item) {
        return;
    }
    m_shortcutList->editItem(item);
}

void MainWindow::onInlineRenameFromDetail()
{
    if (m_skipNextDetailRenameClick) {
        return;
    }
    if (m_inlineDetailRenaming) {
        commitDetailInlineRename();
        return;
    }
    beginDetailInlineRename();
}

void MainWindow::onInlineRenameCommitted(const QString &itemId, const QString &newName)
{
    const OperationResult res = m_service->renameShortcutItem(&m_config, itemId, newName);
    if (!res.ok) {
        showStatusToast(res.message, true);
        return;
    }

    applyLocalRenameRefresh(itemId, newName);
    showStatusToast(res.message);
}

void MainWindow::onEditSelected()
{
    const ShortcutEntry *entry = selectedEntry();
    if (!entry) {
        return;
    }

    const QString itemId = entry->id;
    const QString oldCommand = entry->generatedCommand;
    const bool wasActive = (!m_status.matchedShortcutId.isEmpty() && m_status.matchedShortcutId == itemId);

    ShortcutEditorDialog dlg(m_config.groups, entry->groupId, entry, this);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }

    const OperationResult res = m_service->updateShortcutItem(
        &m_config,
        itemId,
        dlg.selectedGroupId(),
        dlg.customName(),
        dlg.note(),
        dlg.writeSpec());
    if (!res.ok) {
        QMessageBox::warning(this, tr("Save Changes Failed"), res.message);
        return;
    }

    reloadAll(itemId);
    showStatusToast(res.message);

    if (wasActive) {
        if (const ShortcutEntry *updated = findEntryById(itemId)) {
            if (updated->valid && !CommandBuilder::commandsEquivalent(oldCommand, updated->generatedCommand)) {
                const auto btn = QMessageBox::question(
                    this,
                    tr("Re-apply Active Browser"),
                    tr("\"%1\" is currently the active default browser and its command changed.\nRe-apply the updated command now?")
                        .arg(updated->displayName),
                    QMessageBox::Yes | QMessageBox::No,
                    QMessageBox::Yes);
                if (btn == QMessageBox::Yes) {
                    applyShortcutEntry(*updated, false);
                }
            }
        }
    }
}

void MainWindow::onDeleteSelected()
{
    const ShortcutEntry *entry = selectedEntry();
    if (!entry) {
        return;
    }

    const bool isActive = (!m_status.matchedShortcutId.isEmpty() && m_status.matchedShortcutId == entry->id);
    QString prompt = tr("Delete shortcut \"%1\" from the built-in library?\n(Only removes the built-in copy; external files on Desktop are unaffected.)")
                         .arg(entry->displayName);
    if (isActive) {
        prompt += tr("\n\nNote: This shortcut is currently active. Deleting it will not revert the registry; use \"Restore Default\" to revert.");
    }

    const auto btn = QMessageBox::question(
        this,
        tr("Confirm Delete Shortcut"),
        prompt,
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (btn != QMessageBox::Yes) {
        return;
    }

    const OperationResult res = m_service->deleteShortcutItem(&m_config, entry->id);
    if (!res.ok) {
        QMessageBox::warning(this, tr("Delete Failed"), res.message);
        return;
    }

    reloadAll();
    showStatusToast(res.message);
}

void MainWindow::onExportSelected()
{
    const ShortcutEntry *entry = selectedEntry();
    if (!entry) {
        return;
    }

    const QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    const QString suggested = QDir(desktop).filePath(entry->displayName + QStringLiteral(".lnk"));
    const QString dest = QFileDialog::getSaveFileName(
        this,
        tr("Export Shortcut Copy"),
        suggested,
        tr("Windows Shortcuts (*.lnk)"));
    if (dest.isEmpty()) {
        return;
    }

    const OperationResult res = m_service->exportShortcutFile(*entry, dest);
    if (!res.ok) {
        QMessageBox::warning(this, tr("Export Failed"), res.message);
        return;
    }
    showStatusToast(res.message);
}

void MainWindow::applyShortcutEntry(const ShortcutEntry &entry, bool fromTray)
{
    const OperationResult res = m_service->applyShortcut(entry);
    if (!res.ok) {
        showStatusToast(res.message, true);
        if (!fromTray) {
            QMessageBox::warning(this, tr("Switch Failed"), res.message);
        } else if (m_trayIcon) {
            m_trayIcon->showMessage(tr("Switch Failed"), res.message, QSystemTrayIcon::Warning, 3000);
        }
        return;
    }

    m_config.lastAppliedShortcutId = entry.id;
    saveConfigQuietly();
    reloadAll(entry.id);
    showStatusToast(res.message, false);

    if (fromTray && m_trayIcon) {
        m_trayIcon->showMessage(tr("Default Browser Switched"), res.message, QSystemTrayIcon::Information, 2200);
    }
}

const ShortcutEntry *MainWindow::selectedEntry() const
{
    QListWidgetItem *item = m_shortcutList->currentItem();
    if (!item) {
        return nullptr;
    }
    return findEntryById(item->data(ShortcutItemDelegate::RoleItemId).toString());
}

const ShortcutEntry *MainWindow::findEntryById(const QString &itemId) const
{
    for (const ShortcutEntry &entry : m_catalog.shortcuts) {
        if (entry.id == itemId) {
            return &entry;
        }
    }
    return nullptr;
}

const ShortcutGroup *MainWindow::findGroupById(const QString &groupId) const
{
    for (const ShortcutGroup &g : m_config.groups) {
        if (g.id == groupId) {
            return &g;
        }
    }
    return nullptr;
}

QString MainWindow::activeTargetGroupIdForCreate() const
{
    if (m_currentGroupId != allGroupsFilterId() && findGroupById(m_currentGroupId) != nullptr) {
        return m_currentGroupId;
    }
    return defaultGroupId();
}

void MainWindow::saveConfigQuietly()
{
    QString err;
    if (!m_store->saveConfig(m_config, &err)) {
        showStatusToast(err, true);
    }
}

void MainWindow::showStatusToast(const QString &message, bool isError)
{
    statusBar()->showMessage(isError ? tr("Error: %1").arg(message) : message, 5000);
}

void MainWindow::onApplySelected()
{
    const ShortcutEntry *entry = selectedEntry();
    if (!entry) {
        return;
    }
    applyShortcutEntry(*entry, false);
}

void MainWindow::onRevertDefault()
{
    const QMessageBox::StandardButton btn = QMessageBox::question(
        this,
        tr("Confirm Restore Default"),
        tr("Remove the HKCU association command override written by this tool and restore the previous system default?"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes);
    if (btn != QMessageBox::Yes) {
        return;
    }

    const OperationResult res = m_service->revertToDefault();
    if (!res.ok) {
        showStatusToast(res.message, true);
        QMessageBox::warning(this, tr("Restore Failed"), res.message);
        return;
    }

    reloadAll();
    showStatusToast(res.message);
}

void MainWindow::onLaunchActiveBrowser()
{
    const QUrl url(m_config.testUrl);
    if (!url.isValid() || (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https"))) {
        QMessageBox::warning(this, tr("Invalid Launch URL"),
                             tr("Launch URL must start with http:// or https://: %1").arg(m_config.testUrl));
        return;
    }

    if (!QDesktopServices::openUrl(url)) {
        showStatusToast(tr("Failed to launch the currently active default browser."), true);
    } else {
        showStatusToast(tr("Launched active browser with: %1").arg(isolateLtr(m_config.testUrl)));
    }
}

void MainWindow::onEditTestUrl()
{
    bool ok = false;
    const QString text = QInputDialog::getText(this,
                                               tr("Set Launch URL"),
                                               tr("Enter the http/https URL opened by \"Launch Active Browser\":"),
                                               QLineEdit::Normal,
                                               m_config.testUrl,
                                               &ok);
    if (!ok || text.trimmed().isEmpty()) {
        return;
    }
    m_config.testUrl = text.trimmed();
    saveConfigQuietly();
    showStatusToast(tr("Launch URL updated to: %1").arg(isolateLtr(m_config.testUrl)));
}

void MainWindow::onOpenWindowsDefaultApps()
{
    ShellExecuteW(nullptr, L"open", L"ms-settings:defaultapps", nullptr, nullptr, SW_SHOWNORMAL);
}

void MainWindow::onClearUnmanagedOverride()
{
    const QMessageBox::StandardButton btn = QMessageBox::question(
        this,
        tr("Confirm Clear HKCU Override"),
        tr("No backup state file was found, but HKLM retains the system default browser command.\nRemove the HKCU override and fall back to system default?"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes);
    if (btn != QMessageBox::Yes) {
        return;
    }

    const OperationResult res = m_service->clearUnmanagedHkcuOverride();
    if (!res.ok) {
        showStatusToast(res.message, true);
        QMessageBox::warning(this, tr("Clear Override Failed"), res.message);
        return;
    }

    reloadAll();
    showStatusToast(res.message);
}

void MainWindow::onCopyCommand()
{
    const ShortcutEntry *entry = selectedEntry();
    if (!entry || !entry->valid) {
        return;
    }
    if (QClipboard *cb = QApplication::clipboard()) {
        cb->setText(entry->generatedCommand);
        showStatusToast(tr("Copied registry command to clipboard."));
    }
}

void MainWindow::onRevealSelectedLocation()
{
    const ShortcutEntry *entry = selectedEntry();
    if (!entry || !lnkPathExists(entry->lnkPath)) {
        return;
    }
    openExplorerSelectFile(entry->lnkPath);
}

void MainWindow::onLaunchSelectedShortcut()
{
    const ShortcutEntry *entry = selectedEntry();
    if (!entry || !entry->valid || !lnkPathExists(entry->lnkPath)) {
        return;
    }
    launchShortcutFile(entry->lnkPath);
    showStatusToast(tr("Launched shortcut: %1").arg(entry->displayName));
}

void MainWindow::onTrayActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::DoubleClick || reason == QSystemTrayIcon::Trigger) {
        showNormal();
        raise();
        activateWindow();
    }
}

void MainWindow::onTrayToggleChanged(bool checked)
{
    if (m_config.minimizeToTrayOnClose == checked) {
        return;
    }
    m_config.minimizeToTrayOnClose = checked;
    saveConfigQuietly();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (!event->mimeData()->hasUrls()) {
        return;
    }
    for (const QUrl &url : event->mimeData()->urls()) {
        if (!url.isLocalFile()) {
            continue;
        }
        const QFileInfo fi(url.toLocalFile());
        if ((fi.isDir() && !fi.isSymLink())
            || fi.suffix().compare(QStringLiteral("lnk"), Qt::CaseInsensitive) == 0) {
            event->acceptProposedAction();
            return;
        }
    }
}

void MainWindow::dropEvent(QDropEvent *event)
{
    if (!event->mimeData()->hasUrls()) {
        return;
    }

    QString targetGroupId = activeTargetGroupIdForCreate();
    const QPoint groupPt = m_groupList->viewport()->mapFrom(this, event->position().toPoint());
    if (m_groupList->viewport()->rect().contains(groupPt)) {
        if (QListWidgetItem *hit = m_groupList->itemAt(groupPt)) {
            const QString gid = hit->data(GroupItemDelegate::RoleGroupId).toString();
            if (gid != allGroupsFilterId() && findGroupById(gid) != nullptr) {
                targetGroupId = gid;
            }
        }
    }

    QStringList droppedDirs;
    QStringList droppedLnks;

    for (const QUrl &url : event->mimeData()->urls()) {
        if (!url.isLocalFile()) {
            continue;
        }
        const QString local = url.toLocalFile();
        const QFileInfo fi(local);
        if (fi.isDir() && !fi.isSymLink()) {
            droppedDirs.append(fi.absoluteFilePath());
        } else if (lnkPathExists(fi.absoluteFilePath())
                   && fi.suffix().compare(QStringLiteral("lnk"), Qt::CaseInsensitive) == 0) {
            droppedLnks.append(fi.absoluteFilePath());
        }
    }

    for (const QString &dir : droppedDirs) {
        importFolderIntoGroup(dir, targetGroupId);
    }
    if (!droppedLnks.isEmpty()) {
        importFilesIntoGroup(droppedLnks, targetGroupId);
    }

    event->acceptProposedAction();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!m_reallyQuitting && m_config.minimizeToTrayOnClose && m_trayIcon && m_trayIcon->isVisible()) {
        hide();
        m_trayIcon->showMessage(tr("Minimized to System Tray"),
                                tr("Right-click the tray icon to quickly switch default browser by group."),
                                QSystemTrayIcon::Information,
                                2000);
        event->ignore();
        return;
    }
    QMainWindow::closeEvent(event);
}
