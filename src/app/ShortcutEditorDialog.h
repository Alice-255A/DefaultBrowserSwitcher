#pragma once

#include "BrowserModels.h"

#include <QDialog>
#include <QList>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

class ShortcutEditorDialog : public QDialog {
    Q_OBJECT
public:
    ShortcutEditorDialog(const QList<ShortcutGroup> &groups,
                         const QString &defaultGroup,
                         const ShortcutEntry *editEntry = nullptr,
                         QWidget *parent = nullptr);

    QString customName() const;
    QString selectedGroupId() const;
    QString note() const;
    ShortcutWriteSpec writeSpec() const;

private slots:
    void onInstalledBrowserChosen(int index);
    void onBrowseExe();
    void onBrowseDataDir();
    void onBrowseIcon();
    void onResetIcon();
    void onDataDirEdited(const QString &text);
    void onArgumentsEdited(const QString &text);
    void refreshPreviewAndValidation();

private:
    void updateIconPreview();

    QList<InstalledBrowser> m_installedBrowsers;
    bool m_syncingArgs = false;
    int m_iconIndex = 0;

    QLineEdit *m_nameEdit = nullptr;
    QComboBox *m_groupCombo = nullptr;
    QPlainTextEdit *m_noteEdit = nullptr;

    QComboBox *m_installedCombo = nullptr;
    QLineEdit *m_exeEdit = nullptr;
    QLineEdit *m_dataDirEdit = nullptr;
    QLineEdit *m_argsEdit = nullptr;

    QLabel *m_iconPreview = nullptr;
    QLineEdit *m_iconPathEdit = nullptr;

    QPlainTextEdit *m_commandPreview = nullptr;
    QLabel *m_validationLabel = nullptr;
    QPushButton *m_okBtn = nullptr;
};
