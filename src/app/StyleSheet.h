#pragma once

#include <QString>

inline QString appStyleSheet()
{
    return QStringLiteral(R"(
QMainWindow, QDialog, QWidget#centralRoot {
    background-color: #F4F6F9;
    color: #0F172A;
}

QFrame#statusCard, QFrame#toolbarCard, QFrame#groupCard, QFrame#listCard, QFrame#detailCard {
    background-color: #FFFFFF;
    border: 1px solid #E2E8F0;
    border-radius: 10px;
}

QFrame#warningBanner {
    background-color: #FFFBEB;
    border: 1px solid #F59E0B;
    border-radius: 8px;
}

QFrame#groupNoteBanner {
    background-color: #F8FAFC;
    border: 1px solid #E2E8F0;
    border-radius: 7px;
}

QFrame#detailNoteBox {
    background-color: #F8FAFC;
    border: 1px solid #E2E8F0;
    border-radius: 7px;
}

QLabel#warningText {
    color: #92400E;
    font-size: 12px;
}

QLabel#statusTitle {
    font-size: 16px;
    font-weight: 700;
    color: #0F172A;
}

QLabel#statusSub {
    font-size: 12px;
    color: #475569;
}

QLabel#sectionTitle {
    font-size: 13px;
    font-weight: 700;
    color: #1E293B;
}

QLabel#mutedHint {
    font-size: 12px;
    color: #64748B;
}

QLabel#fieldLabel {
    font-size: 12px;
    font-weight: 600;
    color: #475569;
}

QLabel#fieldValue {
    font-size: 12px;
    color: #0F172A;
}

QLabel#statusBadgeActive {
    background-color: #DCFCE7;
    color: #15803D;
    border-radius: 11px;
    padding: 3px 11px;
    min-height: 16px;
    font-size: 12px;
    font-weight: 700;
}

QLabel#statusBadgeDefault {
    background-color: #F1F5F9;
    color: #475569;
    border-radius: 11px;
    padding: 3px 11px;
    min-height: 16px;
    font-size: 12px;
    font-weight: 700;
}

QLabel#statusBadgeWarn {
    background-color: #FEF3C7;
    color: #B45309;
    border-radius: 11px;
    padding: 3px 11px;
    min-height: 16px;
    font-size: 12px;
    font-weight: 700;
}

QLineEdit, QComboBox {
    background-color: #F8FAFC;
    border: 1px solid #CBD5E1;
    border-radius: 6px;
    padding: 6px 10px;
    color: #0F172A;
    selection-background-color: #2563EB;
}

QComboBox {
    min-height: 20px;
}

QComboBox:hover {
    background-color: #FFFFFF;
    border-color: #94A3B8;
}

QLineEdit:focus, QComboBox:focus, QComboBox:on, QPlainTextEdit:focus {
    border-color: #2563EB;
    background-color: #FFFFFF;
}

QComboBox::drop-down {
    subcontrol-origin: padding;
    width: 26px;
    border: none;
    background: transparent;
}

QComboBox::down-arrow {
    image: url(:/icons/chevron_down.svg);
    width: 12px;
    height: 12px;
}

QComboBox::down-arrow:on {
    image: url(:/icons/chevron_down_active.svg);
}

QComboBox QAbstractItemView {
    background-color: #FFFFFF;
    border: 1px solid #CBD5E1;
    border-radius: 4px;
    padding: 4px;
    outline: none;
    color: #0F172A;
    selection-background-color: #EFF6FF;
    selection-color: #1D4ED8;
}

QComboBox QAbstractItemView::item {
    min-height: 28px;
    padding: 4px 10px;
    border-radius: 5px;
}

QComboBox QAbstractItemView::item:hover {
    background-color: #F1F5F9;
    color: #0F172A;
}

QComboBox QAbstractItemView::item:selected {
    background-color: #EFF6FF;
    color: #1D4ED8;
}

QLabel#detailTitleEditable {
    font-size: 16px;
    font-weight: 700;
    color: #0F172A;
    padding: 2px 5px;
    border: 1.5px solid transparent;
    border-radius: 6px;
}

QLabel#detailTitleEditable:hover {
    background-color: #F1F5F9;
}

QLineEdit#inlineRenameEdit {
    background-color: #FFFFFF;
    border: 1.5px solid #2563EB;
    border-radius: 5px;
    padding: 1px 5px;
    color: #0F172A;
}

QLineEdit#detailNameEdit {
    background-color: #FFFFFF;
    border: 1.5px solid #2563EB;
    border-radius: 6px;
    padding: 2px 5px;
    font-size: 16px;
    font-weight: 700;
    color: #0F172A;
}

QPlainTextEdit {
    background-color: #F8FAFC;
    border: 1px solid #CBD5E1;
    border-radius: 6px;
    padding: 6px 8px;
    color: #0F172A;
}

QPlainTextEdit#commandPreview {
    background-color: #F8FAFC;
    border: 1px solid #CBD5E1;
    border-radius: 6px;
    padding: 8px;
    color: #0F172A;
    font-family: "Cascadia Mono", "Consolas", "Courier New", monospace;
    font-size: 12px;
}

QListWidget#shortcutList, QListWidget#groupList {
    background-color: transparent;
    border: none;
    outline: none;
}

QListWidget#shortcutList::item, QListWidget#groupList::item {
    border: none;
    background: transparent;
}

QPushButton {
    background-color: #FFFFFF;
    border: 1px solid #CBD5E1;
    border-radius: 6px;
    padding: 6px 13px;
    color: #1E293B;
    font-weight: 500;
}

QPushButton:hover {
    background-color: #F1F5F9;
    border-color: #94A3B8;
}

QPushButton:pressed {
    background-color: #E2E8F0;
}

QPushButton:disabled {
    background-color: #F8FAFC;
    color: #94A3B8;
    border-color: #E2E8F0;
}

QPushButton#primaryButton {
    background-color: #2563EB;
    border: 1px solid #2563EB;
    color: #FFFFFF;
    font-weight: 700;
    padding: 8px 16px;
    font-size: 13px;
}

QPushButton#primaryButton:hover {
    background-color: #1D4ED8;
    border-color: #1D4ED8;
}

QPushButton#primaryButton:pressed {
    background-color: #1E40AF;
}

QPushButton#primaryButton:disabled {
    background-color: #93C5FD;
    border-color: #93C5FD;
    color: #EFF6FF;
}

QPushButton#accentOutlineButton {
    background-color: #EFF6FF;
    border: 1px solid #93C5FD;
    color: #1D4ED8;
    font-weight: 600;
}

QPushButton#accentOutlineButton:hover {
    background-color: #DBEAFE;
    border-color: #60A5FA;
}

QPushButton#compactButton {
    padding: 4px 10px;
    font-size: 12px;
}

QPushButton#dangerButton {
    background-color: #FFFFFF;
    border: 1px solid #FCA5A5;
    color: #B91C1C;
    font-weight: 600;
}

QPushButton#dangerButton:hover {
    background-color: #FEF2F2;
    border-color: #EF4444;
}

QPushButton#dangerButton:disabled {
    background-color: #F8FAFC;
    border-color: #E2E8F0;
    color: #94A3B8;
}

QPushButton#warningButton {
    background-color: #F59E0B;
    border: 1px solid #D97706;
    color: #FFFFFF;
    font-weight: 600;
    padding: 4px 12px;
}

QPushButton#warningButton:hover {
    background-color: #D97706;
}

QPushButton#linkButton {
    background: transparent;
    border: none;
    color: #2563EB;
    padding: 2px 6px;
    font-weight: 500;
}

QPushButton#linkButton:hover {
    color: #1D4ED8;
    text-decoration: underline;
}

QStatusBar {
    background-color: #FFFFFF;
    border-top: 1px solid #E2E8F0;
    color: #475569;
    font-size: 12px;
    min-height: 38px;
}

QStatusBar::item {
    border: none;
}

QFrame#footerDivider {
    background-color: #E2E8F0;
    min-width: 1px;
    max-width: 1px;
    min-height: 14px;
    max-height: 14px;
}

QPushButton#langButton {
    background-color: #F8FAFC;
    border: 1px solid #E2E8F0;
    border-radius: 6px;
    padding: 0px;
    min-height: 26px;
    max-height: 26px;
    outline: none;
}

QPushButton#langButton:hover {
    background-color: #F1F5F9;
    border-color: #CBD5E1;
}

QPushButton#langButton:pressed,
QPushButton#langButton:checked {
    background-color: #EFF6FF;
    border-color: #93C5FD;
}

QLabel#langButtonText {
    color: #334155;
    font-size: 12px;
    font-weight: 500;
    background: transparent;
}

QLabel#langButtonText[active="true"] {
    color: #1D4ED8;
    font-weight: 600;
}

QMenu {
    background-color: #FFFFFF;
    border: 1px solid #CBD5E1;
    padding: 5px;
    color: #0F172A;
}

QMenu::item {
    padding: 6px 14px;
    border-radius: 5px;
    margin: 1px 0px;
    font-size: 12px;
}

QMenu::item:selected {
    background-color: #EFF6FF;
    color: #1D4ED8;
}

QMenu::item:disabled {
    color: #94A3B8;
    background: transparent;
}

QMenu::separator {
    height: 1px;
    background: #E2E8F0;
    margin: 4px 8px;
}

QMenu#langMenu {
    background-color: #FFFFFF;
    border: 1px solid #CBD5E1;
    border-radius: 10px;
    padding: 6px;
    color: #0F172A;
}

QMenu#langMenu::item {
    padding: 6px 14px;
    border-radius: 6px;
    margin: 1px 0px;
    font-size: 12px;
}

QMenu#langMenu::item:selected {
    background-color: #EFF6FF;
    color: #1D4ED8;
}

QMenu#langMenu::icon {
    padding-left: 4px;
    padding-right: 4px;
}

QMenu#langMenu::separator {
    height: 1px;
    background: #E2E8F0;
    margin: 5px 6px;
}

QCheckBox {
    color: #475569;
    spacing: 7px;
    font-size: 12px;
}

QCheckBox::indicator {
    width: 15px;
    height: 15px;
    border-radius: 4px;
    border: 1.5px solid #CBD5E1;
    background-color: #FFFFFF;
}

QCheckBox::indicator:hover {
    border-color: #94A3B8;
    background-color: #F8FAFC;
}

QCheckBox::indicator:checked {
    background-color: #2563EB;
    border-color: #2563EB;
    image: url(:/icons/check_white.svg);
}

QCheckBox::indicator:checked:hover {
    background-color: #1D4ED8;
    border-color: #1D4ED8;
}

QSplitter::handle {
    background-color: transparent;
    width: 8px;
}
)");
}
