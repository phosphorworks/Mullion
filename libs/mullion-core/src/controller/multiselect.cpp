// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>

#include "../helpers/VariantParsing.h"

#include <MullionCore/BatchOperationScope.h>
#include <MullionCore/EditorConstants.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/ZoneManager.h>
#include <MullionCore/undo/commands/BatchUpdateAppearanceCommand.h>

#include <PhosphorZones/ZoneJsonKeys.h>

#include <QPair>
#include <QPointer>

namespace Mullion {

void EditorController::deleteSelectedZones()
{
    if (m_selectedZoneIds.isEmpty() || !m_undoController || !m_zoneManager) {
        return;
    }

    const QStringList zonesToDelete = m_selectedZoneIds;

    {
        BatchOperationScope scope(m_undoController, m_zoneManager,
                                  zonesToDelete.count() == 1 ? tr("Delete Zone")
                                                             : tr("Delete %n Zones", nullptr, zonesToDelete.count()));
        for (const QString& zoneId : zonesToDelete) {
            deleteZone(zoneId);
        }
    }

    clearSelection();
}

QStringList EditorController::duplicateSelectedZones()
{
    if (m_selectedZoneIds.isEmpty() || !m_undoController || !m_zoneManager) {
        return QStringList();
    }

    if (m_selectedZoneIds.count() == 1) {
        const QString newId = duplicateZone(m_selectedZoneIds.first());
        return newId.isEmpty() ? QStringList() : QStringList{newId};
    }

    const QStringList zonesToDuplicate = m_selectedZoneIds;
    QStringList newZoneIds;

    {
        BatchOperationScope scope(m_undoController, m_zoneManager,
                                  tr("Duplicate %n Zones", nullptr, zonesToDuplicate.count()));
        for (const QString& zoneId : zonesToDuplicate) {
            const QString newId = duplicateZone(zoneId);
            if (!newId.isEmpty()) {
                newZoneIds.append(newId);
            }
        }
    }

    if (!newZoneIds.isEmpty()) {
        setSelectedZoneIdsDirect(newZoneIds);
    }

    return newZoneIds;
}

bool EditorController::moveSelectedZones(int direction, qreal step)
{
    if (m_selectedZoneIds.isEmpty() || !m_zoneManager) {
        return false;
    }

    if (m_selectedZoneIds.count() == 1) {
        return moveSelectedZone(direction, step);
    }

    QList<QPair<QString, QVariantMap>> zonesToMove;
    for (const QString& zoneId : m_selectedZoneIds) {
        const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
        if (!zone.isEmpty()) {
            zonesToMove.append({zoneId, zone});
        }
    }

    if (zonesToMove.isEmpty()) {
        return false;
    }

    {
        BatchOperationScope scope(m_undoController, m_zoneManager, tr("Move %n Zones", nullptr, zonesToMove.count()));
        for (const auto& pair : zonesToMove) {
            const QString& zoneId = pair.first;
            const QVariantMap& zone = pair.second;
            if (ZoneManager::isFixedMode(zone)) {
                QRectF fg = m_zoneManager->extractFixedGeometry(zone);
                const qreal pxStep = static_cast<qreal>(EditorConstants::KeyboardStepPixels);
                const QSize ss = targetScreenSize();

                switch (direction) {
                case 0:
                    fg.moveLeft(qMax(0.0, fg.x() - pxStep));
                    break;
                case 1:
                    fg.moveLeft(qMin(static_cast<qreal>(ss.width()) - fg.width(), fg.x() + pxStep));
                    break;
                case 2:
                    fg.moveTop(qMax(0.0, fg.y() - pxStep));
                    break;
                case 3:
                    fg.moveTop(qMin(static_cast<qreal>(ss.height()) - fg.height(), fg.y() + pxStep));
                    break;
                default:
                    continue;
                }
                updateZoneGeometry(zoneId, fg.x(), fg.y(), fg.width(), fg.height(), true);
            } else {
                qreal dx = 0.0;
                qreal dy = 0.0;
                switch (direction) {
                case 0:
                    dx = -step;
                    break;
                case 1:
                    dx = step;
                    break;
                case 2:
                    dy = -step;
                    break;
                case 3:
                    dy = step;
                    break;
                default:
                    continue;
                }
                const qreal x = qBound(0.0, zone[::PhosphorZones::ZoneJsonKeys::X].toDouble() + dx,
                                       1.0 - zone[::PhosphorZones::ZoneJsonKeys::Width].toDouble());
                const qreal y = qBound(0.0, zone[::PhosphorZones::ZoneJsonKeys::Y].toDouble() + dy,
                                       1.0 - zone[::PhosphorZones::ZoneJsonKeys::Height].toDouble());
                updateZoneGeometry(zoneId, x, y, zone[::PhosphorZones::ZoneJsonKeys::Width].toDouble(),
                                   zone[::PhosphorZones::ZoneJsonKeys::Height].toDouble(), true);
            }
        }
    }
    return true;
}

bool EditorController::resizeSelectedZones(int direction, qreal step)
{
    if (m_selectedZoneIds.isEmpty() || !m_zoneManager) {
        return false;
    }

    if (m_selectedZoneIds.count() == 1) {
        return resizeSelectedZone(direction, step);
    }

    QList<QPair<QString, QVariantMap>> zonesToResize;
    for (const QString& zoneId : m_selectedZoneIds) {
        const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
        if (!zone.isEmpty()) {
            zonesToResize.append({zoneId, zone});
        }
    }

    if (zonesToResize.isEmpty()) {
        return false;
    }

    {
        BatchOperationScope scope(m_undoController, m_zoneManager,
                                  tr("Resize %n Zones", nullptr, zonesToResize.count()));
        for (const auto& pair : zonesToResize) {
            const QString& zoneId = pair.first;
            const QVariantMap& zone = pair.second;
            if (ZoneManager::isFixedMode(zone)) {
                QRectF fg = m_zoneManager->extractFixedGeometry(zone);
                const qreal pxStep = static_cast<qreal>(EditorConstants::KeyboardStepPixels);
                const qreal minFixed = static_cast<qreal>(EditorConstants::MinFixedZoneSize);
                const QSize ss = targetScreenSize();

                switch (direction) {
                case 0:
                    fg.setWidth(qMax(minFixed, fg.width() - pxStep));
                    break;
                case 1:
                    fg.setWidth(qMin(static_cast<qreal>(ss.width()) - fg.x(), fg.width() + pxStep));
                    break;
                case 2:
                    fg.setHeight(qMax(minFixed, fg.height() - pxStep));
                    break;
                case 3:
                    fg.setHeight(qMin(static_cast<qreal>(ss.height()) - fg.y(), fg.height() + pxStep));
                    break;
                default:
                    continue;
                }
                fg.setWidth(qMax(minFixed, fg.width()));
                fg.setHeight(qMax(minFixed, fg.height()));
                updateZoneGeometry(zoneId, fg.x(), fg.y(), fg.width(), fg.height(), true);
            } else {
                constexpr qreal minSize = EditorConstants::MinZoneSize;
                qreal x = zone[::PhosphorZones::ZoneJsonKeys::X].toDouble();
                qreal y = zone[::PhosphorZones::ZoneJsonKeys::Y].toDouble();
                qreal width = zone[::PhosphorZones::ZoneJsonKeys::Width].toDouble();
                qreal height = zone[::PhosphorZones::ZoneJsonKeys::Height].toDouble();

                switch (direction) {
                case 0:
                    width = qMax(minSize, width - step);
                    break;
                case 1:
                    width = qMin(1.0 - x, width + step);
                    break;
                case 2:
                    height = qMax(minSize, height - step);
                    break;
                case 3:
                    height = qMin(1.0 - y, height + step);
                    break;
                default:
                    continue;
                }

                if (width < minSize) {
                    width = minSize;
                }
                if (height < minSize) {
                    height = minSize;
                }

                if (x + width > 1.0) {
                    width = 1.0 - x;
                    if (width < minSize) {
                        width = minSize;
                        x = 1.0 - minSize;
                    }
                }
                if (y + height > 1.0) {
                    height = 1.0 - y;
                    if (height < minSize) {
                        height = minSize;
                        y = 1.0 - minSize;
                    }
                }

                updateZoneGeometry(zoneId, x, y, width, height, true);
            }
        }
    }
    return true;
}

namespace {

QRectF multiDragTarget(const ZoneManager& zoneManager, const QVariantMap& zone, const QPointF& initial, qreal dx,
                       qreal dy)
{
    if (ZoneManager::isFixedMode(zone)) {
        const QRectF fixed = zoneManager.extractFixedGeometry(zone);
        const QSizeF reference = zoneManager.effectiveScreenSizeF();
        const qreal x = qMax(0.0, qMin(reference.width() - fixed.width(), initial.x() + dx * reference.width()));
        const qreal y = qMax(0.0, qMin(reference.height() - fixed.height(), initial.y() + dy * reference.height()));
        return QRectF(x, y, fixed.width(), fixed.height());
    }
    const qreal width = zone[::PhosphorZones::ZoneJsonKeys::Width].toDouble();
    const qreal height = zone[::PhosphorZones::ZoneJsonKeys::Height].toDouble();
    return QRectF(qBound(0.0, initial.x() + dx, 1.0 - width), qBound(0.0, initial.y() + dy, 1.0 - height), width,
                  height);
}

QPointF multiDragOrigin(const ZoneManager& zoneManager, const QVariantMap& zone)
{
    if (ZoneManager::isFixedMode(zone)) {
        return zoneManager.extractFixedGeometry(zone).topLeft();
    }
    return zoneManager.extractZoneGeometry(zone).topLeft();
}

void restoreMultiDragStart(ZoneManager& zoneManager, const QString& zoneId, const QPointF& start)
{
    ZoneGeometrySnapshot snapshot = zoneManager.geometrySnapshot(zoneId);
    if (snapshot.zoneId.isEmpty()) {
        return;
    }
    if (snapshot.fixed.isValid()) {
        snapshot.fixed.moveTopLeft(start);
    } else {
        snapshot.relative.moveTopLeft(start);
    }
    zoneManager.restoreGeometrySnapshot(snapshot, /*markModified*/ false);
}

} // namespace

void EditorController::startMultiZoneDrag(const QString& primaryZoneId, qreal startX, qreal startY)
{
    if (!m_zoneManager || primaryZoneId.isEmpty()) {
        return;
    }

    if (m_selectedZoneIds.count() <= 1 || !m_selectedZoneIds.contains(primaryZoneId)) {
        m_multiZoneDragActive = false;
        return;
    }

    m_multiZoneDragActive = true;
    m_dragPrimaryZoneId = primaryZoneId;
    m_dragStartX = startX;
    m_dragStartY = startY;
    m_dragInitialPositions.clear();

    for (const QString& zoneId : m_selectedZoneIds) {
        const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
        if (!zone.isEmpty()) {
            m_dragInitialPositions[zoneId] = zoneId == primaryZoneId
                ? m_zoneManager->extractZoneGeometry(zone).topLeft()
                : multiDragOrigin(*m_zoneManager, zone);
        }
    }
}

void EditorController::updateMultiZoneDrag(const QString& primaryZoneId, qreal newX, qreal newY)
{
    if (!m_multiZoneDragActive || !m_zoneManager || primaryZoneId != m_dragPrimaryZoneId) {
        return;
    }

    const qreal dx = newX - m_dragStartX;
    const qreal dy = newY - m_dragStartY;

    m_zoneManager->beginBatchUpdate();

    for (auto it = m_dragInitialPositions.constBegin(); it != m_dragInitialPositions.constEnd(); ++it) {
        if (it.key() == primaryZoneId) {
            continue;
        }

        const QVariantMap zone = m_zoneManager->getZoneById(it.key());
        if (zone.isEmpty()) {
            continue;
        }

        const QRectF target = multiDragTarget(*m_zoneManager, zone, it.value(), dx, dy);
        m_zoneManager->updateZoneGeometryDirect(it.key(), target.x(), target.y(), target.width(), target.height());
    }

    m_zoneManager->endBatchUpdate();
}

void EditorController::endMultiZoneDrag(bool commit)
{
    if (!m_multiZoneDragActive || !m_zoneManager) {
        m_multiZoneDragActive = false;
        m_dragInitialPositions.clear();
        return;
    }

    bool restoreStarts = true;
    if (commit && !m_dragInitialPositions.isEmpty()) {
        const QVariantMap primaryZone = m_zoneManager->getZoneById(m_dragPrimaryZoneId);
        if (!primaryZone.isEmpty() && m_dragInitialPositions.contains(m_dragPrimaryZoneId)) {
            const qreal finalX = primaryZone[::PhosphorZones::ZoneJsonKeys::X].toDouble();
            const qreal finalY = primaryZone[::PhosphorZones::ZoneJsonKeys::Y].toDouble();
            const qreal dx = finalX - m_dragInitialPositions[m_dragPrimaryZoneId].x();
            const qreal dy = finalY - m_dragInitialPositions[m_dragPrimaryZoneId].y();
            const bool moved = qAbs(dx) > 0.0001 || qAbs(dy) > 0.0001;
            restoreStarts = !moved;

            if (m_undoController && moved) {
                m_undoController->beginMacro(tr("Move %n Zones", nullptr, m_dragInitialPositions.count()));

                for (auto it = m_dragInitialPositions.constBegin(); it != m_dragInitialPositions.constEnd(); ++it) {
                    if (it.key() == m_dragPrimaryZoneId) {
                        continue;
                    }

                    const QVariantMap zone = m_zoneManager->getZoneById(it.key());
                    if (zone.isEmpty()) {
                        continue;
                    }
                    const QRectF target = multiDragTarget(*m_zoneManager, zone, it.value(), dx, dy);

                    restoreMultiDragStart(*m_zoneManager, it.key(), it.value());
                    updateZoneGeometry(it.key(), target.x(), target.y(), target.width(), target.height(),
                                       /*skipSnapping*/ true);
                }

                m_undoController->endMacro();
            }
        }
    }

    if (restoreStarts) {
        m_zoneManager->beginBatchUpdate();
        for (auto it = m_dragInitialPositions.constBegin(); it != m_dragInitialPositions.constEnd(); ++it) {
            if (it.key() == m_dragPrimaryZoneId) {
                continue;
            }
            restoreMultiDragStart(*m_zoneManager, it.key(), it.value());
        }
        m_zoneManager->endBatchUpdate();
    }

    m_multiZoneDragActive = false;
    m_dragPrimaryZoneId.clear();
    m_dragInitialPositions.clear();
}

bool EditorController::isMultiZoneDragActive() const
{
    return m_multiZoneDragActive;
}

void EditorController::updateSelectedZonesAppearance(const QString& propertyName, const QVariant& value)
{
    if (m_selectedZoneIds.isEmpty() || !m_undoController || !m_zoneManager) {
        return;
    }

    if (m_selectedZoneIds.count() == 1) {
        updateZoneAppearance(m_selectedZoneIds.first(), propertyName, value);
        return;
    }

    const bool isOverlayMode =
        propertyName.compare(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode, Qt::CaseInsensitive) == 0;
    QVariant normalizedValue = value;
    if (isOverlayMode) {
        normalizedValue = VariantParsing::parseOverlayDisplayMode(value);
    }

    QMap<QString, QVariant> oldValues;
    bool anyChanged = false;
    for (const QString& zoneId : m_selectedZoneIds) {
        const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
        if (!zone.isEmpty()) {
            const QVariant oldVal = isOverlayMode ? QVariant(VariantParsing::parseOverlayDisplayMode(
                                                        zone.value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode)))
                                                  : zone.value(propertyName);
            oldValues[zoneId] = oldVal;
            if (oldVal != normalizedValue) {
                anyChanged = true;
            }
        }
    }
    if (!anyChanged) {
        return;
    }

    QStringList enabling;
    if (propertyName.compare(::PhosphorZones::ZoneJsonKeys::UseCustomColors, Qt::CaseInsensitive) == 0
        && normalizedValue.toBool()) {
        for (auto it = oldValues.constBegin(); it != oldValues.constEnd(); ++it) {
            if (!it.value().toBool()) {
                enabling.append(it.key());
            }
        }
    }
    const QString text = tr("Update Appearance for %n Zones", nullptr, m_selectedZoneIds.count());
    if (!enabling.isEmpty()) {
        m_undoController->beginMacro(text);
    }

    auto* command = new BatchUpdateAppearanceCommand(QPointer<ZoneManager>(m_zoneManager), m_selectedZoneIds,
                                                     propertyName, oldValues, normalizedValue, text);
    m_undoController->push(command);

    if (!enabling.isEmpty()) {
        seedCustomColors(enabling);
        m_undoController->endMacro();
    }
    markUnsaved();
}

void EditorController::updateSelectedZonesColor(const QString& colorType, const QString& color)
{
    if (m_selectedZoneIds.isEmpty() || !m_undoController || !m_zoneManager) {
        return;
    }

    if (m_selectedZoneIds.count() == 1) {
        updateZoneColor(m_selectedZoneIds.first(), colorType, color);
        return;
    }

    QMap<QString, QString> oldColors;
    bool anyChanged = false;
    for (const QString& zoneId : m_selectedZoneIds) {
        const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
        if (!zone.isEmpty()) {
            const QString oldColor = zone.value(colorType).toString();
            oldColors[zoneId] = oldColor;
            if (oldColor != color) {
                anyChanged = true;
            }
        }
    }
    if (!anyChanged) {
        return;
    }

    auto* command = new BatchUpdateColorCommand(QPointer<ZoneManager>(m_zoneManager), m_selectedZoneIds, colorType,
                                                oldColors, color);
    m_undoController->push(command);
    markUnsaved();
}

} // namespace Mullion
