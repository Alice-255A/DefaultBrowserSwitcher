#include "ShortcutEditorDialog.h"
#include "BrowserDiscovery.h"
#include "CommandBuilder.h"
#include "IconHelper.h"

#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

namespace {

QString replaceOrInsertDataDirArg(const QString &rawArgs, const QString &dataDir, BrowserFamily family)
{
    QString args = rawArgs.trimmed();
    const QString nativeDir = dataDir.trimmed().isEmpty()
        ? QString()
        : QDir::toNativeSeparators(QDir::cleanPath(dataDir.trimmed()));

    if (family == BrowserFamily::Firefox) {
        static const QRegularExpression ffRe(
            QStringLiteral(R"re((?:^|\s)-profile\s+(?:"[^"]*"|\S+))re"),
            QRegularExpression::CaseInsensitiveOption);
        args.remove(ffRe);
        args = args.trimmed();
        if (!nativeDir.isEmpty()) {
            const QString flag = QStringLiteral("-profile \"%1\"").arg(nativeDir);
            args = args.isEmpty() ? flag : (flag + QLatin1Char(' ') + args);
        }
        return args.trimmed();
    }

    static const QRegularExpression chromiumRe(
        QStringLiteral(R"re((?:^|\s)--user-data-dir=(?:"[^"]*"|\S+))re"),
        QRegularExpression::CaseInsensitiveOption);
    args.remove(chromiumRe);
    args = args.trimmed();
    if (!nativeDir.isEmpty()) {
        const QString flag = QStringLiteral("--user-data-dir=\"%1\"").arg(nativeDir);
        args = args.isEmpty() ? flag : (flag + QLatin1Char(' ') + args);
    }
    return args.trimmed();
}

} // namespace

ShortcutEditorDialog::ShortcutEditorDialog(const QList<ShortcutGroup> &groups,
                                           const QString &defaultGroup,
                                           const ShortcutEntry *editEntry,
                                           QWidget *parent)
    : QDialog(parent)
{
    const bool isEdit = (editEntry != nullptr);
    setWindowTitle(isEdit ? tr("Edit Browser Shortcut") : tr("New Browser Shortcut"));
    setModal(true);
    resize(680, 620);
    setMinimumSize(600, 540);

    m_installedBrowsers = BrowserDiscovery::discoverInstalledBrowsers();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);

    auto makeLabel = [this](const QString &text) {
        auto *lbl = new QLabel(text, this);
        lbl->setObjectName(QStringLiteral("fieldLabel"));
        return lbl;
    };

    auto *form = new QFormLayout();
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(10);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    // 1. Custom display name
    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setPlaceholderText(tr("e.g., Work Chrome, Personal Profile, Edge Work"));
    m_nameEdit->setMaxLength(80);
    form->addRow(makeLabel(tr("Display Name *")), m_nameEdit);

    // 2. Group selector
    m_groupCombo = new QComboBox(this);
    m_groupCombo->setView(new QListView(m_groupCombo));
    for (const ShortcutGroup &g : groups) {
        m_groupCombo->addItem(g.name, g.id);
    }
    const QString initialGroupId = isEdit ? editEntry->groupId : defaultGroup;
    const int grpIdx = m_groupCombo->findData(initialGroupId);
    if (grpIdx >= 0) {
        m_groupCombo->setCurrentIndex(grpIdx);
    }
    form->addRow(makeLabel(tr("Group")), m_groupCombo);

    // 3. Note
    m_noteEdit = new QPlainTextEdit(this);
    m_noteEdit->setPlaceholderText(tr("Optional: note account details, purpose, or reminders..."));
    m_noteEdit->setMaximumHeight(64);
    form->addRow(makeLabel(tr("Note")), m_noteEdit);

    auto *sep = new QFrame(this);
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet(QStringLiteral("color: #E2E8F0;"));
    form->addRow(sep);

    // 4. Quick pick installed browser
    m_installedCombo = new QComboBox(this);
    m_installedCombo->setView(new QListView(m_installedCombo));
    m_installedCombo->addItem(tr("-- Quick-fill from installed browsers --"), QString());
    for (const InstalledBrowser &b : m_installedBrowsers) {
        ShortcutEntry dummy;
        dummy.targetExe = b.exePath;
        const QIcon ic = IconHelper::iconForShortcut(dummy);
        m_installedCombo->addItem(ic, QStringLiteral("%1 (%2)").arg(b.name, QFileInfo(b.exePath).fileName()), b.exePath);
    }
    connect(m_installedCombo, QOverload<int>::of(&QComboBox::activated),
            this, &ShortcutEditorDialog::onInstalledBrowserChosen);
    form->addRow(makeLabel(tr("Quick Select")), m_installedCombo);

    // 5. Target exe (forced LTR for Windows file paths)
    auto *exeRow = new QHBoxLayout();
    exeRow->setSpacing(8);
    m_exeEdit = new QLineEdit(this);
    m_exeEdit->setLayoutDirection(Qt::LeftToRight);
    m_exeEdit->setPlaceholderText(QStringLiteral(R"(C:\Program Files\Google\Chrome\Application\chrome.exe)"));
    auto *browseExeBtn = new QPushButton(tr("Browse..."), this);
    connect(browseExeBtn, &QPushButton::clicked, this, &ShortcutEditorDialog::onBrowseExe);
    exeRow->addWidget(m_exeEdit, 1);
    exeRow->addWidget(browseExeBtn);
    form->addRow(makeLabel(tr("Target Executable *")), exeRow);

    // 6. Optional multi-open user-data-dir helper (forced LTR)
    auto *dataDirRow = new QHBoxLayout();
    dataDirRow->setSpacing(8);
    m_dataDirEdit = new QLineEdit(this);
    m_dataDirEdit->setLayoutDirection(Qt::LeftToRight);
    m_dataDirEdit->setPlaceholderText(tr("Optional: separate profile data dir, e.g. D:\\ChromeProfile4"));
    auto *browseDataBtn = new QPushButton(tr("Select Folder..."), this);
    connect(browseDataBtn, &QPushButton::clicked, this, &ShortcutEditorDialog::onBrowseDataDir);
    dataDirRow->addWidget(m_dataDirEdit, 1);
    dataDirRow->addWidget(browseDataBtn);
    form->addRow(makeLabel(tr("Profile Data Dir")), dataDirRow);

    // 7. Full launch arguments (forced LTR)
    m_argsEdit = new QLineEdit(this);
    m_argsEdit->setLayoutDirection(Qt::LeftToRight);
    m_argsEdit->setPlaceholderText(tr("Optional: launch flags (auto-synced with Data Dir above)"));
    form->addRow(makeLabel(tr("Launch Arguments")), m_argsEdit);

    // 8. Custom icon
    auto *iconRow = new QHBoxLayout();
    iconRow->setSpacing(8);
    m_iconPreview = new QLabel(this);
    m_iconPreview->setFixedSize(32, 32);
    m_iconPreview->setAlignment(Qt::AlignCenter);
    m_iconPathEdit = new QLineEdit(this);
    m_iconPathEdit->setLayoutDirection(Qt::LeftToRight);
    m_iconPathEdit->setPlaceholderText(tr("Default: use target browser icon"));
    auto *browseIconBtn = new QPushButton(tr("Choose Icon..."), this);
    auto *resetIconBtn = new QPushButton(tr("Reset"), this);
    connect(browseIconBtn, &QPushButton::clicked, this, &ShortcutEditorDialog::onBrowseIcon);
    connect(resetIconBtn, &QPushButton::clicked, this, &ShortcutEditorDialog::onResetIcon);
    iconRow->addWidget(m_iconPreview);
    iconRow->addWidget(m_iconPathEdit, 1);
    iconRow->addWidget(browseIconBtn);
    iconRow->addWidget(resetIconBtn);
    form->addRow(makeLabel(tr("Shortcut Icon")), iconRow);

    root->addLayout(form);

    // Command preview (forced LTR)
    auto *previewTitle = new QLabel(tr("Live Command Preview (written to HKCU registry)"), this);
    previewTitle->setObjectName(QStringLiteral("sectionTitle"));
    root->addWidget(previewTitle);

    m_commandPreview = new QPlainTextEdit(this);
    m_commandPreview->setObjectName(QStringLiteral("commandPreview"));
    m_commandPreview->setLayoutDirection(Qt::LeftToRight);
    m_commandPreview->setReadOnly(true);
    m_commandPreview->setMaximumHeight(74);
    root->addWidget(m_commandPreview);

    m_validationLabel = new QLabel(this);
    m_validationLabel->setWordWrap(true);
    root->addWidget(m_validationLabel);

    root->addStretch();

    auto *btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto *cancelBtn = new QPushButton(tr("Cancel"), this);
    m_okBtn = new QPushButton(isEdit ? tr("Save Changes") : tr("Create Shortcut"), this);
    m_okBtn->setObjectName(QStringLiteral("primaryButton"));
    m_okBtn->setDefault(true);

    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_okBtn, &QPushButton::clicked, this, &QDialog::accept);
    btnRow->addWidget(cancelBtn);
    btnRow->addWidget(m_okBtn);
    root->addLayout(btnRow);

    if (isEdit) {
        m_nameEdit->setText(editEntry->customName.isEmpty() ? editEntry->displayName : editEntry->customName);
        m_noteEdit->setPlainText(editEntry->note);
        m_exeEdit->setText(editEntry->targetExe);
        m_argsEdit->setText(editEntry->arguments);
        m_dataDirEdit->setText(editEntry->userDataDir);
        m_iconIndex = editEntry->iconIndex;
        if (!editEntry->iconLocation.isEmpty()
            && editEntry->iconLocation.compare(editEntry->targetExe, Qt::CaseInsensitive) != 0) {
            m_iconPathEdit->setText(editEntry->iconLocation);
        }
    }

    connect(m_nameEdit, &QLineEdit::textChanged, this, &ShortcutEditorDialog::refreshPreviewAndValidation);
    connect(m_exeEdit, &QLineEdit::textChanged, this, [this]() {
        updateIconPreview();
        refreshPreviewAndValidation();
    });
    connect(m_dataDirEdit, &QLineEdit::textChanged, this, &ShortcutEditorDialog::onDataDirEdited);
    connect(m_argsEdit, &QLineEdit::textChanged, this, &ShortcutEditorDialog::onArgumentsEdited);
    connect(m_iconPathEdit, &QLineEdit::textChanged, this, &ShortcutEditorDialog::updateIconPreview);

    updateIconPreview();
    refreshPreviewAndValidation();
    m_nameEdit->setFocus();
}

QString ShortcutEditorDialog::customName() const
{
    return m_nameEdit->text().trimmed();
}

QString ShortcutEditorDialog::selectedGroupId() const
{
    const QString gid = m_groupCombo->currentData().toString();
    return gid.isEmpty() ? defaultGroupId() : gid;
}

QString ShortcutEditorDialog::note() const
{
    return m_noteEdit->toPlainText().trimmed();
}

ShortcutWriteSpec ShortcutEditorDialog::writeSpec() const
{
    ShortcutWriteSpec spec;
    spec.targetExe = m_exeEdit->text().trimmed();
    spec.arguments = m_argsEdit->text().trimmed();
    spec.description = note();
    const QString customIcon = m_iconPathEdit->text().trimmed();
    if (!customIcon.isEmpty()) {
        spec.iconLocation = customIcon;
        spec.iconIndex = m_iconIndex;
    } else {
        spec.iconLocation = spec.targetExe;
        spec.iconIndex = 0;
    }
    return spec;
}

void ShortcutEditorDialog::onInstalledBrowserChosen(int index)
{
    if (index <= 0) {
        return;
    }
    const QString exe = m_installedCombo->itemData(index).toString();
    if (exe.isEmpty()) {
        return;
    }
    m_exeEdit->setText(exe);

    if (m_nameEdit->text().trimmed().isEmpty() && (index - 1) < m_installedBrowsers.size()) {
        m_nameEdit->setText(m_installedBrowsers[index - 1].name);
    }

    if (!m_dataDirEdit->text().trimmed().isEmpty()) {
        onDataDirEdited(m_dataDirEdit->text());
    }
    updateIconPreview();
    refreshPreviewAndValidation();
}

void ShortcutEditorDialog::onBrowseExe()
{
    const QString cur = m_exeEdit->text().trimmed();
    const QString startDir = QFileInfo::exists(cur) ? QFileInfo(cur).absolutePath() : QStringLiteral("C:/Program Files");
    const QString file = QFileDialog::getOpenFileName(this,
                                                      tr("Select Browser Executable"),
                                                      startDir,
                                                      tr("Executables (*.exe)"));
    if (file.isEmpty()) {
        return;
    }
    m_exeEdit->setText(QDir::toNativeSeparators(QDir::cleanPath(file)));
    if (m_nameEdit->text().trimmed().isEmpty()) {
        m_nameEdit->setText(QFileInfo(file).completeBaseName());
    }
}

void ShortcutEditorDialog::onBrowseDataDir()
{
    const QString cur = m_dataDirEdit->text().trimmed();
    const QString startDir = QFileInfo::exists(cur) ? cur : QDir::homePath();
    const QString dir = QFileDialog::getExistingDirectory(this,
                                                          tr("Select or Create Browser Profile Data Folder"),
                                                          startDir,
                                                          QFileDialog::ShowDirsOnly);
    if (dir.isEmpty()) {
        return;
    }
    m_dataDirEdit->setText(QDir::toNativeSeparators(QDir::cleanPath(dir)));
}

void ShortcutEditorDialog::onBrowseIcon()
{
    const QString cur = m_iconPathEdit->text().trimmed();
    const QString startDir = QFileInfo::exists(cur) ? QFileInfo(cur).absolutePath() : QDir::homePath();
    const QString file = QFileDialog::getOpenFileName(this,
                                                      tr("Select Shortcut Icon"),
                                                      startDir,
                                                      tr("Icons & Binaries (*.ico *.exe *.dll)"));
    if (file.isEmpty()) {
        return;
    }
    m_iconIndex = 0;
    m_iconPathEdit->setText(QDir::toNativeSeparators(QDir::cleanPath(file)));
}

void ShortcutEditorDialog::onResetIcon()
{
    m_iconIndex = 0;
    m_iconPathEdit->clear();
    updateIconPreview();
}

void ShortcutEditorDialog::onDataDirEdited(const QString &text)
{
    if (m_syncingArgs) {
        return;
    }
    m_syncingArgs = true;
    const BrowserFamily fam = CommandBuilder::detectBrowserFamily(m_exeEdit->text().trimmed());
    const QString updated = replaceOrInsertDataDirArg(m_argsEdit->text(), text, fam);
    m_argsEdit->setText(updated);
    m_syncingArgs = false;
    refreshPreviewAndValidation();
}

void ShortcutEditorDialog::onArgumentsEdited(const QString &text)
{
    if (!m_syncingArgs) {
        m_syncingArgs = true;
        const BrowserFamily fam = CommandBuilder::detectBrowserFamily(m_exeEdit->text().trimmed());
        QString hint;
        QString extractedDir;
        CommandBuilder::extractProfileHints(text, fam, &hint, &extractedDir);
        if (m_dataDirEdit->text().trimmed() != extractedDir) {
            m_dataDirEdit->setText(extractedDir);
        }
        m_syncingArgs = false;
    }
    refreshPreviewAndValidation();
}

void ShortcutEditorDialog::updateIconPreview()
{
    ShortcutEntry dummy;
    dummy.targetExe = m_exeEdit->text().trimmed();
    dummy.iconLocation = m_iconPathEdit->text().trimmed();
    dummy.iconIndex = m_iconIndex;
    const QIcon ic = IconHelper::iconForShortcut(dummy);
    m_iconPreview->setPixmap(ic.pixmap(28, 28));
}

void ShortcutEditorDialog::refreshPreviewAndValidation()
{
    const QString name = m_nameEdit->text().trimmed();
    const QString exe = m_exeEdit->text().trimmed();
    const QString args = m_argsEdit->text().trimmed();

    QString normalizedExe;
    QString err;
    bool ok = true;

    if (name.isEmpty()) {
        ok = false;
        err = tr("Please enter a display name.");
    } else if (!CommandBuilder::validateExecutablePath(exe, &normalizedExe, &err)) {
        ok = false;
    } else {
        const QFileInfo fi(normalizedExe);
        if (!fi.exists() || !fi.isFile()) {
            ok = false;
            err = tr("Target executable does not exist: %1").arg(normalizedExe);
        }
    }

    QString cmd;
    if (ok) {
        const BrowserFamily fam = CommandBuilder::detectBrowserFamily(normalizedExe);
        if (!CommandBuilder::buildCommand(normalizedExe, args, fam, &cmd, &err)) {
            ok = false;
        }
    }

    if (ok) {
        m_commandPreview->setPlainText(cmd);
        const BrowserFamily fam = CommandBuilder::detectBrowserFamily(normalizedExe);
        m_validationLabel->setStyleSheet(QStringLiteral("color: #15803D; font-size: 12px;"));
        m_validationLabel->setText(
            tr("Valid configuration (detected: %1). Saving will create a real .lnk file in the built-in library.")
                .arg(browserFamilyDisplayName(fam)));
    } else {
        m_commandPreview->clear();
        m_validationLabel->setStyleSheet(QStringLiteral("color: #B91C1C; font-size: 12px;"));
        m_validationLabel->setText(err);
    }

    m_okBtn->setEnabled(ok);
}
