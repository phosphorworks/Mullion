// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>

#include "../Logging.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/TemplateService.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/ZoneManager.h>
#include <MullionCore/undo/commands/ApplyTemplateCommand.h>
#include <MullionCore/undo/commands/ChangeZOrderCommand.h>
#include <MullionCore/undo/commands/ClearAllZonesCommand.h>
#include <MullionCore/undo/commands/DeleteZoneWithFillCommand.h>
#include <MullionCore/undo/commands/DividerResizeCommand.h>
#include <MullionCore/undo/commands/DuplicateZoneCommand.h>
#include <MullionCore/undo/commands/FillZoneCommand.h>
#include <MullionCore/undo/commands/SplitZoneCommand.h>

#include <PhosphorZones/ZoneJsonKeys.h>

#include <QPointer>
#include <QtMath>

#include <utility>

namespace Mullion {

QVariantMap EditorController::findAdjacentZones(const QString& zoneId)
{
    if (!m_zoneManager) {
        qCWarning(lcMullion) << "ZoneManager not initialized";
        return QVariantMap();
    }

    return m_zoneManager->findAdjacentZones(zoneId);
}

bool EditorController::expandToFillSpace(const QString& zoneId, qreal mouseX, qreal mouseY)
{
    if (!servicesReady("expand zone")) {
        return false;
    }

    const ZoneGeometrySnapshot oldGeometry = m_zoneManager->geometrySnapshot(zoneId);
    if (oldGeometry.zoneId.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found for fill:" << zoneId;
        return false;
    }

    if (!m_zoneManager->expandToFillSpace(zoneId, mouseX, mouseY)) {
        return false;
    }

    const ZoneGeometrySnapshot newGeometry = m_zoneManager->geometrySnapshot(zoneId);
    if (newGeometry.zoneId.isEmpty()) {
        return false;
    }

    auto* command = new FillZoneCommand(QPointer<ZoneManager>(m_zoneManager), oldGeometry, newGeometry, QString());
    m_undoController->push(command);

    markUnsaved();
    return true;
}

QVariantMap EditorController::calculateFillRegion(const QString& zoneId, qreal mouseX, qreal mouseY)
{
    if (!m_zoneManager) {
        return QVariantMap();
    }
    return m_zoneManager->calculateFillRegion(zoneId, mouseX, mouseY);
}

void EditorController::deleteZoneWithFill(const QString& zoneId, bool autoFill)
{
    if (!servicesReady("delete zone with fill")) {
        return;
    }

    const QVariantList oldZones = m_zoneManager->zones();

    const QVariantMap deletedZoneData = m_zoneManager->getZoneById(zoneId);
    if (deletedZoneData.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found for deletion with fill:" << zoneId;
        return;
    }

    m_zoneManager->deleteZoneWithFill(zoneId, autoFill);

    const QVariantList newZones = m_zoneManager->zones();

    auto* command = new DeleteZoneWithFillCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, deletedZoneData,
                                                  oldZones, newZones, QString());
    m_undoController->push(command);

    if (m_selectedZoneIds.contains(zoneId)) {
        m_selectedZoneIds.removeAll(zoneId);
        syncSelectionSignals();
    }

    markUnsaved();
}

void EditorController::changeZOrderImpl(const QString& zoneId, ZOrderOp op, const QString& actionName)
{
    if (!servicesReady("change z-order")) {
        return;
    }

    const QVariantList oldZones = m_zoneManager->zones();

    switch (op) {
    case ZOrderOp::BringToFront:
        m_zoneManager->bringToFront(zoneId);
        break;
    case ZOrderOp::SendToBack:
        m_zoneManager->sendToBack(zoneId);
        break;
    case ZOrderOp::BringForward:
        m_zoneManager->bringForward(zoneId);
        break;
    case ZOrderOp::SendBackward:
        m_zoneManager->sendBackward(zoneId);
        break;
    }

    const QVariantList newZones = m_zoneManager->zones();
    if (oldZones == newZones) {
        return;
    }
    auto* command =
        new ChangeZOrderCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, oldZones, newZones, actionName);
    m_undoController->push(command);
    markUnsaved();
}

void EditorController::bringToFront(const QString& zoneId)
{
    changeZOrderImpl(zoneId, ZOrderOp::BringToFront, tr("Bring to Front"));
}

void EditorController::sendToBack(const QString& zoneId)
{
    changeZOrderImpl(zoneId, ZOrderOp::SendToBack, tr("Send to Back"));
}

void EditorController::bringForward(const QString& zoneId)
{
    changeZOrderImpl(zoneId, ZOrderOp::BringForward, tr("Bring Forward"));
}

void EditorController::sendBackward(const QString& zoneId)
{
    changeZOrderImpl(zoneId, ZOrderOp::SendBackward, tr("Send Backward"));
}

QString EditorController::duplicateZone(const QString& zoneId)
{
    if (!servicesReady("duplicate zone")) {
        return QString();
    }

    if (m_zoneManager->getZoneById(zoneId).isEmpty()) {
        qCWarning(lcMullion) << "Source zone not found for duplication:" << zoneId;
        return QString();
    }

    const QString newZoneId = m_zoneManager->duplicateZone(zoneId);
    if (newZoneId.isEmpty()) {
        return QString();
    }

    const QVariantMap actualDuplicatedZoneData = m_zoneManager->getZoneById(newZoneId);
    if (actualDuplicatedZoneData.isEmpty()) {
        qCWarning(lcMullion) << "Failed to get duplicated zone data";
        return QString();
    }

    auto* command = new DuplicateZoneCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, newZoneId,
                                             actualDuplicatedZoneData, QString());
    m_undoController->push(command);

    setSelectedZoneId(newZoneId);
    markUnsaved();

    return newZoneId;
}

void EditorController::applyTemplate(const QString& templateType, int columns, int rows)
{
    if (!m_undoController || !m_templateService || !m_zoneManager) {
        qCWarning(lcMullion) << "Services not initialized";
        return;
    }

    const QVariantList oldZones = m_zoneManager->zones();

    QVariantList zones = m_templateService->applyTemplate(templateType, columns, rows);
    if (zones.isEmpty()) {
        qCWarning(lcMullion) << "Template application failed for" << templateType;
        return;
    }

    const QString defaultHighlight =
        m_defaultHighlightColor.isEmpty() ? QString(EditorConstants::DefaultHighlightColor) : m_defaultHighlightColor;
    const QString defaultInactive =
        m_defaultInactiveColor.isEmpty() ? QString(EditorConstants::DefaultInactiveColor) : m_defaultInactiveColor;
    const QString defaultBorder =
        m_defaultBorderColor.isEmpty() ? QString(EditorConstants::DefaultBorderColor) : m_defaultBorderColor;

    for (QVariant& zoneVar : zones) {
        QVariantMap zone = zoneVar.toMap();
        const QString currentHighlight = zone[::PhosphorZones::ZoneJsonKeys::HighlightColor].toString();
        const QString currentInactive = zone[::PhosphorZones::ZoneJsonKeys::InactiveColor].toString();
        const QString currentBorder = zone[::PhosphorZones::ZoneJsonKeys::BorderColor].toString();

        if (currentHighlight == EditorConstants::DefaultHighlightColor) {
            zone[::PhosphorZones::ZoneJsonKeys::HighlightColor] = defaultHighlight;
        }
        if (currentInactive == EditorConstants::DefaultInactiveColor) {
            zone[::PhosphorZones::ZoneJsonKeys::InactiveColor] = defaultInactive;
        }
        if (currentBorder == EditorConstants::DefaultBorderColor) {
            zone[::PhosphorZones::ZoneJsonKeys::BorderColor] = defaultBorder;
        }
        zoneVar = zone;
    }

    auto* command =
        new ApplyTemplateCommand(QPointer<ZoneManager>(m_zoneManager), templateType, oldZones, zones, QString());
    m_undoController->push(command);

    clearSelection();
    markUnsaved();
}

void EditorController::clearAllZones()
{
    if (!servicesReady("clear zones")) {
        return;
    }

    const QVariantList oldZones = m_zoneManager->zones();
    if (oldZones.isEmpty()) {
        return;
    }

    auto* command = new ClearAllZonesCommand(QPointer<ZoneManager>(m_zoneManager), oldZones, QString());
    m_undoController->push(command);

    clearSelection();
    markUnsaved();
}

QVariantList EditorController::getZonesSharingEdge(const QString& zoneId, qreal edgeX, qreal edgeY, qreal threshold)
{
    if (!m_zoneManager) {
        qCWarning(lcMullion) << "ZoneManager not initialized";
        return QVariantList();
    }

    return m_zoneManager->getZonesSharingEdge(zoneId, edgeX, edgeY, threshold);
}

QString EditorController::splitZone(const QString& zoneId, bool horizontal)
{
    if (!servicesReady("split zone")) {
        return QString();
    }

    const QVariantMap originalZoneData = m_zoneManager->getZoneById(zoneId);
    if (originalZoneData.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found for split:" << zoneId;
        return QString();
    }

    const QString newZoneId = m_zoneManager->splitZone(zoneId, horizontal);
    if (newZoneId.isEmpty()) {
        return QString();
    }

    const QVariantMap modifiedOriginalZone = m_zoneManager->getZoneById(zoneId);
    const QVariantMap newZone = m_zoneManager->getZoneById(newZoneId);
    QVariantList newZonesData;
    newZonesData.append(modifiedOriginalZone);
    newZonesData.append(newZone);

    auto* command =
        new SplitZoneCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, originalZoneData, newZonesData, QString());
    m_undoController->push(command);

    markUnsaved();
    return newZoneId;
}

void EditorController::resizeZonesAtDivider(const QString& zoneId1, const QString& zoneId2, qreal newDividerX,
                                            qreal newDividerY, bool isVertical)
{
    if (!servicesReady("resize zones at divider")) {
        return;
    }
    if (!qIsFinite(newDividerX) || !qIsFinite(newDividerY)) {
        qCWarning(lcMullion) << "Non-finite divider position rejected:" << newDividerX << newDividerY;
        return;
    }

    auto oldGeometries = m_zoneManager->collectGeometriesAtDivider(zoneId1, zoneId2, isVertical);
    if (oldGeometries.isEmpty()) {
        qCWarning(lcMullion) << "No zones affected by divider resize";
        return;
    }

    if (!m_zoneManager->resizeZonesAtDivider(zoneId1, zoneId2, newDividerX, newDividerY, isVertical)) {
        return;
    }

    auto* command = new DividerResizeCommand(QPointer<ZoneManager>(m_zoneManager), zoneId1, zoneId2, newDividerX,
                                             newDividerY, isVertical, std::move(oldGeometries), QString());
    m_undoController->push(command);
    markUnsaved();
}

} // namespace Mullion
