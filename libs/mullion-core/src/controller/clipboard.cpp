// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>

#include "../Logging.h"

#include <MullionCore/BatchOperationScope.h>
#include <MullionCore/EditorConstants.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/ZoneManager.h>
#include <MullionCore/ZoneSerialization.h>
#include <MullionCore/undo/commands/PasteZonesCommand.h>

#include <PhosphorZones/ZoneJsonKeys.h>

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QUuid>

namespace Mullion {

namespace {

QString readClipboardZonesPayload(const QClipboard* clipboard)
{
    if (!clipboard) {
        return QString();
    }
    if (const QMimeData* mime = clipboard->mimeData()) {
        const QString primaryMime(EditorConstants::ClipboardMimeType);
        if (mime->hasFormat(primaryMime)) {
            return QString::fromUtf8(mime->data(primaryMime));
        }
        const QString legacyMime(EditorConstants::LegacyClipboardMimeType);
        if (mime->hasFormat(legacyMime)) {
            return QString::fromUtf8(mime->data(legacyMime));
        }
        const QString jsonMime = QStringLiteral("application/json");
        if (mime->hasFormat(jsonMime)) {
            return QString::fromUtf8(mime->data(jsonMime));
        }
        if (mime->hasText()) {
            return mime->text();
        }
    }
    return clipboard->text();
}

} // namespace

bool EditorController::canPaste() const
{
    const QClipboard* clipboard = QGuiApplication::clipboard();
    return ZoneSerialization::isValidClipboardFormat(readClipboardZonesPayload(clipboard));
}

void EditorController::onClipboardChanged()
{
    const bool newCanPaste = canPaste();
    if (m_canPaste != newCanPaste) {
        m_canPaste = newCanPaste;
        Q_EMIT canPasteChanged();
    }
}

void EditorController::copyZones(const QStringList& zoneIds)
{
    if (!m_zoneManager) {
        qCWarning(lcMullion) << "ZoneManager not initialized";
        Q_EMIT clipboardOperationFailed(tr("Zone manager not initialized"));
        return;
    }

    if (zoneIds.isEmpty()) {
        qCWarning(lcMullion) << "Empty zone ID list for copy";
        return;
    }

    QVariantList zonesToCopy;
    const QVariantList allZones = m_zoneManager->zones();

    for (const QVariant& zoneVar : allZones) {
        const QVariantMap zone = zoneVar.toMap();
        const QString zoneId = zone[::PhosphorZones::ZoneJsonKeys::Id].toString();
        if (zoneIds.contains(zoneId)) {
            zonesToCopy.append(zone);
        }
    }

    if (zonesToCopy.isEmpty()) {
        qCWarning(lcMullion) << "No valid zones found to copy";
        return;
    }

    const QString jsonData = ZoneSerialization::serializeZonesToClipboard(zonesToCopy, m_fixedGeometryInDevicePixels);

    QClipboard* clipboard = QGuiApplication::clipboard();
    if (!clipboard) {
        return;
    }

    auto* mimeData = new QMimeData();
    mimeData->setData(QString(EditorConstants::ClipboardMimeType), jsonData.toUtf8());
    mimeData->setData(QStringLiteral("application/json"), jsonData.toUtf8());
    mimeData->setText(jsonData);

    clipboard->setMimeData(mimeData, QClipboard::Clipboard);
    onClipboardChanged();
}

void EditorController::cutZones(const QStringList& zoneIds)
{
    if (zoneIds.isEmpty() || !m_undoController) {
        return;
    }

    copyZones(zoneIds);

    {
        BatchOperationScope scope(m_undoController, m_zoneManager,
                                  zoneIds.count() == 1 ? tr("Cut Zone") : tr("Cut %n Zones", nullptr, zoneIds.count()));
        for (const QString& zoneId : zoneIds) {
            deleteZone(zoneId);
        }
    }
}

QStringList EditorController::pasteZones(bool withOffset)
{
    if (!m_undoController || !m_zoneManager) {
        qCWarning(lcMullion) << "pasteZones: undo controller or zone manager is null";
        Q_EMIT clipboardOperationFailed(tr("Zone manager not initialized"));
        return QStringList();
    }

    const QClipboard* clipboard = QGuiApplication::clipboard();
    const QString clipboardPayload = readClipboardZonesPayload(clipboard);
    if (clipboardPayload.isEmpty()) {
        return QStringList();
    }

    bool copiedInDevicePixels = false;
    QVariantList zonesToPaste =
        ZoneSerialization::deserializeZonesFromClipboard(clipboardPayload, &copiedInDevicePixels);
    if (zonesToPaste.isEmpty()) {
        return QStringList();
    }

    qreal fixedUnitFactor = 1.0;
    if (copiedInDevicePixels != m_fixedGeometryInDevicePixels) {
        ensureTargetScreenScale();
        if (m_targetScreenScale > 0.0) {
            fixedUnitFactor = m_fixedGeometryInDevicePixels ? m_targetScreenScale : 1.0 / m_targetScreenScale;
        }
    }

    const qreal offsetX = withOffset ? EditorConstants::DuplicateOffset : 0.0;
    const qreal offsetY = withOffset ? EditorConstants::DuplicateOffset : 0.0;

    QVariantList preparedZones;
    int newZoneNumber = m_zoneManager->zoneCount() + 1;

    for (QVariant& zoneVar : zonesToPaste) {
        QVariantMap zone = zoneVar.toMap();

        const QString newId = QUuid::createUuid().toString();
        zone[::PhosphorZones::ZoneJsonKeys::Id] = newId;

        if (ZoneManager::isFixedMode(zone)) {
            const QRectF copied = m_zoneManager->extractFixedGeometry(zone);
            QRectF fg(copied.topLeft() * fixedUnitFactor, copied.size() * fixedUnitFactor);
            const qreal offset = withOffset ? EditorConstants::DuplicateOffsetPixels : 0.0;
            fg.moveLeft(qMax(0.0, fg.x() + offset));
            fg.moveTop(qMax(0.0, fg.y() + offset));
            fg.setWidth(qMax(static_cast<qreal>(EditorConstants::MinFixedZoneSize), fg.width()));
            fg.setHeight(qMax(static_cast<qreal>(EditorConstants::MinFixedZoneSize), fg.height()));

            zone[::PhosphorZones::ZoneJsonKeys::FixedX] = fg.x();
            zone[::PhosphorZones::ZoneJsonKeys::FixedY] = fg.y();
            zone[::PhosphorZones::ZoneJsonKeys::FixedWidth] = fg.width();
            zone[::PhosphorZones::ZoneJsonKeys::FixedHeight] = fg.height();

            const QSizeF ss = m_zoneManager->effectiveScreenSizeF();
            zone[::PhosphorZones::ZoneJsonKeys::X] = fg.x() / ss.width();
            zone[::PhosphorZones::ZoneJsonKeys::Y] = fg.y() / ss.height();
            zone[::PhosphorZones::ZoneJsonKeys::Width] = fg.width() / ss.width();
            zone[::PhosphorZones::ZoneJsonKeys::Height] = fg.height() / ss.height();
        } else {
            qreal x = zone[::PhosphorZones::ZoneJsonKeys::X].toDouble() + offsetX;
            qreal y = zone[::PhosphorZones::ZoneJsonKeys::Y].toDouble() + offsetY;
            const qreal width = zone[::PhosphorZones::ZoneJsonKeys::Width].toDouble();
            const qreal height = zone[::PhosphorZones::ZoneJsonKeys::Height].toDouble();

            x = qBound(0.0, x, qMax(0.0, 1.0 - width));
            y = qBound(0.0, y, qMax(0.0, 1.0 - height));

            zone[::PhosphorZones::ZoneJsonKeys::X] = x;
            zone[::PhosphorZones::ZoneJsonKeys::Y] = y;
        }

        zone[::PhosphorZones::ZoneJsonKeys::ZoneNumber] = newZoneNumber++;

        preparedZones.append(zone);
    }

    QStringList addedZoneIds;
    QVariantList addedZones;
    m_zoneManager->beginBatchUpdate();
    for (const QVariant& zoneVar : preparedZones) {
        const QString addedId = m_zoneManager->addZoneFromMap(zoneVar.toMap());
        if (!addedId.isEmpty()) {
            const QVariantMap storedZone = m_zoneManager->getZoneById(addedId);
            if (!storedZone.isEmpty()) {
                addedZoneIds.append(addedId);
                addedZones.append(storedZone);
            }
        }
    }
    m_zoneManager->endBatchUpdate();

    if (addedZones.isEmpty()) {
        return QStringList();
    }

    auto* command = new PasteZonesCommand(QPointer<ZoneManager>(m_zoneManager), addedZones,
                                          addedZones.count() == 1 ? tr("Paste Zone")
                                                                  : tr("Paste %n Zones", nullptr, addedZones.count()));
    m_undoController->push(command);

    setSelectedZoneIdsDirect(addedZoneIds);
    markUnsaved();

    return addedZoneIds;
}

} // namespace Mullion
