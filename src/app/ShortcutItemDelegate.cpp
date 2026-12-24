#include "ShortcutItemDelegate.h"

#include <QFontMetrics>
#include <QIcon>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>

namespace {

struct PillSpec {
    QString text;
    QColor bg;
    QColor fg;
    QRect rect;
};

struct CardTitleLayout {
    QRect cardRect;
    QRect iconRect;
    QRect titleSlotRect;
    QRect titleTextRect;
    QRect subRect;
    QList<PillSpec> pills;
    QFont titleFont;
    QFont badgeFont;
    QFont subFont;
};

CardTitleLayout computeCardTitleLayout(const QRect &itemRect,
                                       const QFont &baseFont,
                                       Qt::LayoutDirection direction,
                                       const QModelIndex &index)
{
    CardTitleLayout layout;
    layout.cardRect = itemRect.adjusted(6, 4, -6, -4);
    const QRect &card = layout.cardRect;

    const int iconSize = 36;
    const QRect logicalIconRect(card.left() + 12,
                                card.top() + (card.height() - iconSize) / 2,
                                iconSize,
                                iconSize);

    layout.titleFont = baseFont;
    layout.titleFont.setPointSizeF(baseFont.pointSizeF() + 0.5);
    layout.titleFont.setBold(true);
    const QFontMetrics titleFm(layout.titleFont);

    layout.badgeFont = baseFont;
    layout.badgeFont.setPointSizeF(qMax(8.0, baseFont.pointSizeF() - 1.0));
    layout.badgeFont.setBold(true);
    const QFontMetrics badgeFm(layout.badgeFont);

    layout.subFont = baseFont;
    layout.subFont.setPointSizeF(qMax(8.5, baseFont.pointSizeF() - 0.5));
    const QFontMetrics subFm(layout.subFont);

    const int titleTop = card.top() + 11;
    const int titleHeight = titleFm.height() + 2;

    int rightLimit = card.right() - 12;
    const bool valid = index.data(ShortcutItemDelegate::RoleValid).toBool();
    const bool active = index.data(ShortcutItemDelegate::RoleActive).toBool();
    const QString groupTag = index.data(ShortcutItemDelegate::RoleGroupTag).toString();

    auto addPill = [&](const QString &text, const QColor &bg, const QColor &fg) {
        if (text.isEmpty()) {
            return;
        }
        const int bw = badgeFm.horizontalAdvance(text) + 14;
        const int bh = 20;
        const int badgeTop = titleTop + (titleHeight - bh) / 2;
        const QRect logicalBadge(rightLimit - bw, badgeTop, bw, bh);
        layout.pills.append({ text, bg, fg, QStyle::visualRect(direction, card, logicalBadge) });
        rightLimit = logicalBadge.left() - 6;
    };

    if (active) {
        addPill(ShortcutItemDelegate::tr("Active"),
                QColor(QStringLiteral("#DCFCE7")),
                QColor(QStringLiteral("#15803D")));
    } else if (!valid) {
        addPill(ShortcutItemDelegate::tr("Invalid"),
                QColor(QStringLiteral("#FEE2E2")),
                QColor(QStringLiteral("#B91C1C")));
    }
    if (!groupTag.isEmpty()) {
        addPill(groupTag,
                QColor(QStringLiteral("#F1F5F9")),
                QColor(QStringLiteral("#475569")));
    }

    const int textLeft = logicalIconRect.right() + 12;
    const int slotWidth = qMax(20, rightLimit - textLeft);
    const QRect logicalTitleSlot(textLeft, titleTop, slotWidth, titleHeight);

    const QString title = index.data(Qt::DisplayRole).toString();
    const int drawnWidth = qMin(slotWidth, qMax(32, titleFm.horizontalAdvance(title) + 8));
    const QRect logicalTitleText(textLeft - 2,
                                 titleTop - 2,
                                 qMin(slotWidth + 4, drawnWidth + 4),
                                 titleHeight + 4);

    const QRect logicalSub(textLeft,
                           logicalTitleSlot.bottom() + 6,
                           qMax(20, card.right() - 12 - textLeft),
                           subFm.height() + 2);

    layout.iconRect = QStyle::visualRect(direction, card, logicalIconRect);
    layout.titleSlotRect = QStyle::visualRect(direction, card, logicalTitleSlot);
    layout.titleTextRect = QStyle::visualRect(direction, card, logicalTitleText);
    layout.subRect = QStyle::visualRect(direction, card, logicalSub);
    return layout;
}

} // namespace

ShortcutItemDelegate::ShortcutItemDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QRect ShortcutItemDelegate::titleHitRect(const QRect &itemRect,
                                         const QFont &baseFont,
                                         Qt::LayoutDirection direction,
                                         const QModelIndex &index)
{
    return computeCardTitleLayout(itemRect, baseFont, direction, index).titleTextRect;
}

QRect ShortcutItemDelegate::titleEditorRect(const QRect &itemRect,
                                            const QFont &baseFont,
                                            Qt::LayoutDirection direction,
                                            const QModelIndex &index)
{
    const CardTitleLayout layout = computeCardTitleLayout(itemRect, baseFont, direction, index);
    return QRect(layout.titleSlotRect.left() - 5,
                 layout.titleSlotRect.top() - 3,
                 qMax(88, layout.titleSlotRect.width() + 10),
                 qMax(26, layout.titleSlotRect.height() + 6));
}

void ShortcutItemDelegate::finishEditor(QLineEdit *editor, bool commit)
{
    if (!editor || editor->property("_renameClosed").toBool()) {
        return;
    }
    editor->setProperty("_renameClosed", true);
    if (commit) {
        emit commitData(editor);
    } else {
        editor->setProperty("_renameCancelled", true);
    }
    emit closeEditor(editor, QAbstractItemDelegate::NoHint);
}

void ShortcutItemDelegate::paint(QPainter *painter,
                                 const QStyleOptionViewItem &option,
                                 const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const CardTitleLayout layout = computeCardTitleLayout(option.rect, option.font, option.direction, index);
    const QRect &cardRect = layout.cardRect;
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
    const bool valid = index.data(RoleValid).toBool();
    const bool active = index.data(RoleActive).toBool();

    QColor bgColor = Qt::white;
    QColor borderColor = QColor(QStringLiteral("#E2E8F0"));
    qreal borderWidth = 1.0;

    if (selected) {
        bgColor = QColor(QStringLiteral("#EFF6FF"));
        borderColor = QColor(QStringLiteral("#2563EB"));
        borderWidth = 1.5;
    } else if (active) {
        bgColor = QColor(QStringLiteral("#F0FDF4"));
        borderColor = QColor(QStringLiteral("#86EFAC"));
        borderWidth = 1.25;
    } else if (hovered) {
        bgColor = QColor(QStringLiteral("#F8FAFC"));
        borderColor = QColor(QStringLiteral("#CBD5E1"));
    }

    QPainterPath path;
    path.addRoundedRect(QRectF(cardRect), 9.0, 9.0);
    painter->fillPath(path, bgColor);
    painter->setPen(QPen(borderColor, borderWidth));
    painter->drawPath(path);

    const QIcon icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
    if (!icon.isNull()) {
        icon.paint(painter, layout.iconRect, Qt::AlignCenter, valid ? QIcon::Normal : QIcon::Disabled);
    }

    for (const PillSpec &pill : layout.pills) {
        QPainterPath badgePath;
        badgePath.addRoundedRect(QRectF(pill.rect), 10.0, 10.0);
        painter->fillPath(badgePath, pill.bg);
        painter->setFont(layout.badgeFont);
        painter->setPen(pill.fg);
        painter->drawText(pill.rect, Qt::AlignCenter, pill.text);
    }

    const Qt::Alignment textAlign = QStyle::visualAlignment(option.direction, Qt::AlignLeft | Qt::AlignVCenter);

    const QFontMetrics titleFm(layout.titleFont);
    const QString title = index.data(Qt::DisplayRole).toString();
    painter->setFont(layout.titleFont);
    painter->setPen(valid ? QColor(QStringLiteral("#0F172A")) : QColor(QStringLiteral("#64748B")));
    painter->drawText(layout.titleSlotRect, textAlign,
                      titleFm.elidedText(title, Qt::ElideRight, layout.titleSlotRect.width()));

    const QFontMetrics subFm(layout.subFont);
    const QString subtitle = index.data(RoleSubtitle).toString();
    painter->setFont(layout.subFont);
    painter->setPen(valid ? QColor(QStringLiteral("#64748B")) : QColor(QStringLiteral("#B91C1C")));
    painter->drawText(layout.subRect, textAlign,
                      subFm.elidedText(subtitle, Qt::ElideMiddle, layout.subRect.width()));

    painter->restore();
}

QSize ShortcutItemDelegate::sizeHint(const QStyleOptionViewItem &option,
                                     const QModelIndex &index) const
{
    Q_UNUSED(option);
    Q_UNUSED(index);
    return QSize(280, 74);
}

QWidget *ShortcutItemDelegate::createEditor(QWidget *parent,
                                            const QStyleOptionViewItem &option,
                                            const QModelIndex &index) const
{
    Q_UNUSED(index);
    auto *edit = new QLineEdit(parent);
    edit->setObjectName(QStringLiteral("inlineRenameEdit"));
    edit->setLayoutDirection(option.direction);
    edit->setMaxLength(80);
    QFont f = option.font;
    f.setPointSizeF(option.font.pointSizeF() + 0.5);
    f.setBold(true);
    edit->setFont(f);
    emit editorOpened(edit);
    return edit;
}

void ShortcutItemDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    if (auto *edit = qobject_cast<QLineEdit *>(editor)) {
        edit->setText(index.data(Qt::DisplayRole).toString());
        edit->selectAll();
    }
}

void ShortcutItemDelegate::setModelData(QWidget *editor,
                                        QAbstractItemModel *model,
                                        const QModelIndex &index) const
{
    Q_UNUSED(model);
    auto *edit = qobject_cast<QLineEdit *>(editor);
    if (!edit || edit->property("_renameCancelled").toBool() || edit->property("_renameCommitted").toBool()) {
        return;
    }
    edit->setProperty("_renameCommitted", true);

    const QString newName = edit->text().trimmed();
    const QString oldName = index.data(Qt::DisplayRole).toString().trimmed();
    const QString itemId = index.data(RoleItemId).toString();
    if (!itemId.isEmpty() && !newName.isEmpty() && newName != oldName) {
        emit renameCommitted(itemId, newName);
    }
}

void ShortcutItemDelegate::updateEditorGeometry(QWidget *editor,
                                                const QStyleOptionViewItem &option,
                                                const QModelIndex &index) const
{
    editor->setGeometry(titleEditorRect(option.rect, option.font, option.direction, index));
}

GroupItemDelegate::GroupItemDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void GroupItemDelegate::paint(QPainter *painter,
                              const QStyleOptionViewItem &option,
                              const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRect rect = option.rect.adjusted(4, 2, -4, -2);
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
    const QString name = index.data(Qt::DisplayRole).toString();
    const QString note = index.data(RoleGroupNote).toString().trimmed();
    const int count = index.data(RoleGroupCount).toInt();

    QColor bg = Qt::transparent;
    QColor border = Qt::transparent;
    if (selected) {
        bg = QColor(QStringLiteral("#EFF6FF"));
        border = QColor(QStringLiteral("#BFDBFE"));
    } else if (hovered) {
        bg = QColor(QStringLiteral("#F8FAFC"));
    }

    if (bg != Qt::transparent) {
        QPainterPath path;
        path.addRoundedRect(QRectF(rect), 8.0, 8.0);
        painter->fillPath(path, bg);
        if (border != Qt::transparent) {
            painter->setPen(QPen(border, 1.0));
            painter->drawPath(path);
        }
    }

    QFont countFont = option.font;
    countFont.setPointSizeF(qMax(8.0, option.font.pointSizeF() - 1.0));
    countFont.setBold(true);
    const QFontMetrics countFm(countFont);
    const QString countText = QString::number(count);
    const int cw = qMax(22, countFm.horizontalAdvance(countText) + 12);
    const int ch = 20;

    QFont nameFont = option.font;
    nameFont.setBold(selected);
    const QFontMetrics nameFm(nameFont);

    const bool hasNote = !note.isEmpty();
    const int nameTop = hasNote ? (rect.top() + 7) : (rect.top() + (rect.height() - nameFm.height()) / 2);

    const QRect logicalCountRect(rect.right() - 8 - cw,
                                 nameTop + (nameFm.height() - ch) / 2,
                                 cw,
                                 ch);
    const QRect logicalNameRect(rect.left() + 10,
                                nameTop,
                                qMax(20, logicalCountRect.left() - 6 - (rect.left() + 10)),
                                nameFm.height() + 2);

    const QRect countRect = QStyle::visualRect(option.direction, rect, logicalCountRect);
    const QRect nameRect = QStyle::visualRect(option.direction, rect, logicalNameRect);
    const Qt::Alignment textAlign = QStyle::visualAlignment(option.direction, Qt::AlignLeft | Qt::AlignVCenter);

    QPainterPath countPath;
    countPath.addRoundedRect(QRectF(countRect), 10.0, 10.0);
    painter->fillPath(countPath, selected ? QColor(QStringLiteral("#DBEAFE")) : QColor(QStringLiteral("#F1F5F9")));
    painter->setFont(countFont);
    painter->setPen(selected ? QColor(QStringLiteral("#1D4ED8")) : QColor(QStringLiteral("#64748B")));
    painter->drawText(countRect, Qt::AlignCenter, countText);

    painter->setFont(nameFont);
    painter->setPen(selected ? QColor(QStringLiteral("#1D4ED8")) : QColor(QStringLiteral("#1E293B")));
    painter->drawText(nameRect, textAlign,
                      nameFm.elidedText(name, Qt::ElideRight, nameRect.width()));

    if (hasNote) {
        QFont noteFont = option.font;
        noteFont.setPointSizeF(qMax(8.0, option.font.pointSizeF() - 1.0));
        const QFontMetrics noteFm(noteFont);
        const QRect logicalNoteRect(rect.left() + 10,
                                    logicalNameRect.bottom() + 2,
                                    qMax(20, rect.right() - 10 - (rect.left() + 10)),
                                    noteFm.height() + 1);
        const QRect noteRect = QStyle::visualRect(option.direction, rect, logicalNoteRect);
        painter->setFont(noteFont);
        painter->setPen(QColor(QStringLiteral("#64748B")));
        painter->drawText(noteRect, textAlign,
                          noteFm.elidedText(note, Qt::ElideRight, noteRect.width()));
    }

    painter->restore();
}

QSize GroupItemDelegate::sizeHint(const QStyleOptionViewItem &option,
                                  const QModelIndex &index) const
{
    Q_UNUSED(option);
    const bool hasNote = !index.data(RoleGroupNote).toString().trimmed().isEmpty();
    return QSize(180, hasNote ? 52 : 38);
}
