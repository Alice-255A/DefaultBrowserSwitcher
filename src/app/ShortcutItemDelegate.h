#pragma once

#include <QStyledItemDelegate>

class QLineEdit;

class ShortcutItemDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    enum ItemRoles {
        RoleItemId = Qt::UserRole + 1,
        RoleSubtitle,
        RoleGroupTag,
        RoleValid,
        RoleActive
    };

    explicit ShortcutItemDelegate(QObject *parent = nullptr);

    static QRect titleHitRect(const QRect &itemRect,
                              const QFont &baseFont,
                              Qt::LayoutDirection direction,
                              const QModelIndex &index);
    static QRect titleEditorRect(const QRect &itemRect,
                                 const QFont &baseFont,
                                 Qt::LayoutDirection direction,
                                 const QModelIndex &index);

    void finishEditor(QLineEdit *editor, bool commit);

    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;

    QWidget *createEditor(QWidget *parent,
                          const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor,
                      QAbstractItemModel *model,
                      const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor,
                              const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;

signals:
    void editorOpened(QLineEdit *editor) const;
    void renameCommitted(const QString &itemId, const QString &newName) const;
};

class GroupItemDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    enum GroupRoles {
        RoleGroupId = Qt::UserRole + 1,
        RoleGroupNote,
        RoleGroupCount
    };

    explicit GroupItemDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;
};
