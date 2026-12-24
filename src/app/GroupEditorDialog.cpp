#include "GroupEditorDialog.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

GroupEditorDialog::GroupEditorDialog(const QString &dialogTitle,
                                     const QString &initialName,
                                     const QString &initialNote,
                                     QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(dialogTitle);
    setModal(true);
    resize(450, 250);
    setMinimumWidth(390);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);

    auto *form = new QFormLayout();
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(10);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    auto *nameLbl = new QLabel(tr("Group Name *"), this);
    nameLbl->setObjectName(QStringLiteral("fieldLabel"));
    m_nameEdit = new QLineEdit(initialName, this);
    m_nameEdit->setPlaceholderText(tr("e.g., Work Accounts, Testing Profiles, Browsers"));
    m_nameEdit->setMaxLength(60);

    auto *noteLbl = new QLabel(tr("Group Note"), this);
    noteLbl->setObjectName(QStringLiteral("fieldLabel"));
    m_noteEdit = new QPlainTextEdit(initialNote, this);
    m_noteEdit->setPlaceholderText(tr("Optional: describe the purpose of this group..."));
    m_noteEdit->setMaximumHeight(96);

    form->addRow(nameLbl, m_nameEdit);
    form->addRow(noteLbl, m_noteEdit);
    root->addLayout(form, 1);

    auto *btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto *cancelBtn = new QPushButton(tr("Cancel"), this);
    m_okBtn = new QPushButton(tr("Save"), this);
    m_okBtn->setObjectName(QStringLiteral("primaryButton"));
    m_okBtn->setDefault(true);

    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_okBtn, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_nameEdit, &QLineEdit::textChanged, this, &GroupEditorDialog::validateInput);

    btnRow->addWidget(cancelBtn);
    btnRow->addWidget(m_okBtn);
    root->addLayout(btnRow);

    validateInput();
    m_nameEdit->setFocus();
    m_nameEdit->selectAll();
}

QString GroupEditorDialog::groupName() const
{
    return m_nameEdit->text().trimmed();
}

QString GroupEditorDialog::groupNote() const
{
    return m_noteEdit->toPlainText().trimmed();
}

void GroupEditorDialog::validateInput()
{
    m_okBtn->setEnabled(!m_nameEdit->text().trimmed().isEmpty());
}
