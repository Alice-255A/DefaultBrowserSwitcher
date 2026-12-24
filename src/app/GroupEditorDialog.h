#pragma once

#include <QDialog>
#include <QString>

class QLineEdit;
class QPlainTextEdit;
class QPushButton;

class GroupEditorDialog : public QDialog {
    Q_OBJECT
public:
    GroupEditorDialog(const QString &dialogTitle,
                      const QString &initialName,
                      const QString &initialNote,
                      QWidget *parent = nullptr);

    QString groupName() const;
    QString groupNote() const;

private slots:
    void validateInput();

private:
    QLineEdit *m_nameEdit = nullptr;
    QPlainTextEdit *m_noteEdit = nullptr;
    QPushButton *m_okBtn = nullptr;
};
