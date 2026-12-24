#include "IconHelper.h"

#include <QFileIconProvider>
#include <QFileInfo>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include <windows.h>
#include <shellapi.h>

namespace {

QIcon iconFromHIcon(HICON hIcon)
{
    if (!hIcon) {
        return {};
    }
    const QImage img = QImage::fromHICON(hIcon);
    DestroyIcon(hIcon);
    if (img.isNull()) {
        return {};
    }
    return QIcon(QPixmap::fromImage(img));
}

QIcon extractShellFileIcon(const QString &path)
{
    if (path.isEmpty()) {
        return {};
    }
    SHFILEINFOW sfi{};
    const std::wstring wPath = path.toStdWString();
    const DWORD_PTR ok = SHGetFileInfoW(wPath.c_str(),
                                        0,
                                        &sfi,
                                        sizeof(sfi),
                                        SHGFI_ICON | SHGFI_LARGEICON);
    if (ok == 0 || !sfi.hIcon) {
        return {};
    }
    return iconFromHIcon(sfi.hIcon);
}

QIcon extractIndexedIcon(const QString &path, int index)
{
    if (path.isEmpty()) {
        return {};
    }
    HICON hLarge = nullptr;
    const std::wstring wPath = path.toStdWString();
    const UINT count = ExtractIconExW(wPath.c_str(), index, &hLarge, nullptr, 1);
    if (count == 0 || !hLarge) {
        return {};
    }
    return iconFromHIcon(hLarge);
}

} // namespace

QIcon IconHelper::iconForShortcut(const ShortcutEntry &entry)
{
    if (!entry.iconLocation.isEmpty() && QFileInfo::exists(entry.iconLocation)) {
        const QIcon ic = extractIndexedIcon(entry.iconLocation, entry.iconIndex);
        if (!ic.isNull()) {
            return ic;
        }
    }

    if (!entry.lnkPath.isEmpty() && QFileInfo::exists(entry.lnkPath)) {
        const QIcon ic = extractShellFileIcon(entry.lnkPath);
        if (!ic.isNull()) {
            return ic;
        }
    }

    if (!entry.targetExe.isEmpty() && QFileInfo::exists(entry.targetExe)) {
        const QIcon ic = extractShellFileIcon(entry.targetExe);
        if (!ic.isNull()) {
            return ic;
        }
    }

    QFileIconProvider provider;
    const QString fallbackPath = !entry.targetExe.isEmpty() ? entry.targetExe : entry.lnkPath;
    if (!fallbackPath.isEmpty() && QFileInfo::exists(fallbackPath)) {
        return provider.icon(QFileInfo(fallbackPath));
    }
    return provider.icon(QFileIconProvider::File);
}

QIcon IconHelper::appBadgeIcon()
{
    static const QIcon resIcon(QStringLiteral(":/icons/app.ico"));
    if (!resIcon.isNull()) {
        return resIcon;
    }

    QPixmap pm(64, 64);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient grad(0, 0, 64, 64);
    grad.setColorAt(0.0, QColor(QStringLiteral("#2563EB")));
    grad.setColorAt(1.0, QColor(QStringLiteral("#0EA5E9")));

    QPainterPath bg;
    bg.addRoundedRect(QRectF(4, 4, 56, 56), 14, 14);
    p.fillPath(bg, grad);

    // Stylized globe / browser rings
    QPen pen(Qt::white, 3.0);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    p.drawEllipse(QRectF(15, 15, 34, 34));
    p.drawLine(QPointF(16, 32), QPointF(48, 32));
    p.drawEllipse(QRectF(24, 15, 16, 34));

    // Green active dot at bottom-right
    p.setPen(QPen(Qt::white, 2.5));
    p.setBrush(QColor(QStringLiteral("#22C55E")));
    p.drawEllipse(QRectF(43, 43, 14, 14));

    p.end();
    return QIcon(pm);
}
