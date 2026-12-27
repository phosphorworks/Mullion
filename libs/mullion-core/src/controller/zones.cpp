// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>

#include "../Logging.h"
#include "../helpers/VariantParsing.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/SnappingService.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/ZoneManager.h>
#include <MullionCore/undo/commands/AddZoneCommand.h>
#include <MullionCore/undo/commands/BatchUpdateAppearanceCommand.h>
#include <MullionCore/undo/commands/DeleteZoneCommand.h>
#include <MullionCore/undo/commands/UpdateZoneAppearanceCommand.h>
#include <MullionCore/undo/commands/UpdateZoneGeometryCommand.h>
#include <MullionCore/undo/commands/UpdateZoneNameCommand.h>
#include <MullionCore/undo/commands/UpdateZoneNumberCommand.h>

#include <PhosphorZones/Zone.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QMap>
#include <QPointer>
#include <QtMath>

#include <array>
#include <utility>

namespace Mullion {

QString EditorController::addZone(qreal x, qreal y, qreal width, qreal height)
{
    if (!m_undoController || !m_zoneManager || !m_snappingService) {
        qCWarning(lcMullion) << "Services not initialized";
        return QString();
    }

    if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(width) || !qIsFinite(height) || x < 0.0 || x > 1.0 || y < 0.0
        || y > 1.0 || width <= 0.0 || width > 1.0 || height <= 0.0 || height > 1.0) {
        qCWarning(lcMullion) << "Invalid zone geometry:" << x << y << width << height;
        return QString();
    }

    const QVariantList allZones = m_zoneManager->zones();
    const QVariantMap snapped = m_snappingService->snapGeometry(x, y, width, height, allZones);
    x = snapped[::PhosphorZones::ZoneJsonKeys::X].toDouble();
    y = snapped[::PhosphorZones::ZoneJsonKeys::Y].toDouble();
    width = snapped[::PhosphorZones::ZoneJsonKeys::Width].toDouble();
    height = snapped[::PhosphorZones::ZoneJsonKeys::Height].toDouble();

    width = qMax(EditorConstants::MinZoneSize, width);
    height = qMax(EditorConstants::MinZoneSize, height);

    x = qBound(0.0, x, 1.0 - width);
    y = qBound(0.0, y, 1.0 - height);

    const QString zoneId = m_zoneManager->addZone(x, y, width, height);
    if (zoneId.isEmpty()) {
        return QString();
    }

    const QVariantMap zoneData = m_zoneManager->getZoneById(zoneId);
    if (zoneData.isEmpty()) {
        qCWarning(lcMullion) << "Failed to get zone data after creation:" << zoneId;
        return QString();
    }

    auto* command = new AddZoneCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, zoneData, QString());
    m_undoController->push(command);

    setSelectedZoneId(zoneId);
    markUnsaved();

    return zoneId;
}

void EditorController::updateZoneGeometry(const QString& zoneId, qreal x, qreal y, qreal width, qreal height,
                                          bool skipSnapping)
{
    if (!m_undoController || !m_zoneManager || !m_snappingService) {
        qCWarning(lcMullion) << "updateZoneGeometry: services not initialized";
        return;
    }

    if (zoneId.isEmpty()) {
        qCWarning(lcMullion) << "Empty zone ID for geometry update";
        return;
    }

    const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
    if (zone.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found for geometry update:" << zoneId;
        Q_EMIT layoutSaveFailed(tr("Zone not found"));
        return;
    }

    if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(width) || !qIsFinite(height)) {
        qCWarning(lcMullion) << "Non-finite zone geometry:" << x << y << width << height;
        return;
    }

    const int geoMode = zone.value(::PhosphorZones::ZoneJsonKeys::GeometryMode, 0).toInt();
    const bool isFixed = (geoMode == static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed));

    if (isFixed) {
        if (width < EditorConstants::MinFixedZoneSize || height < EditorConstants::MinFixedZoneSize) {
            qCWarning(lcMullion) << "Fixed zone too small:" << width << height;
            return;
        }
        if (x < 0.0 || y < 0.0) {
            qCWarning(lcMullion) << "Fixed zone negative position:" << x << y;
            return;
        }
    } else {
        if (x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0 || width <= 0.0 || width > 1.0 || height <= 0.0 || height > 1.0) {
            qCWarning(lcMullion) << "Invalid zone geometry:" << x << y << width << height;
            return;
        }
    }

    QRectF oldGeometry;
    if (isFixed) {
        oldGeometry = QRectF(zone.value(::PhosphorZones::ZoneJsonKeys::FixedX, 0.0).toReal(),
                             zone.value(::PhosphorZones::ZoneJsonKeys::FixedY, 0.0).toReal(),
                             zone.value(::PhosphorZones::ZoneJsonKeys::FixedWidth, 0.0).toReal(),
                             zone.value(::PhosphorZones::ZoneJsonKeys::FixedHeight, 0.0).toReal());
    } else {
        oldGeometry = QRectF(
            zone[::PhosphorZones::ZoneJsonKeys::X].toReal(), zone[::PhosphorZones::ZoneJsonKeys::Y].toReal(),
            zone[::PhosphorZones::ZoneJsonKeys::Width].toReal(), zone[::PhosphorZones::ZoneJsonKeys::Height].toReal());
    }

    if (isFixed) {
        width = qMax(static_cast<qreal>(EditorConstants::MinFixedZoneSize), width);
        height = qMax(static_cast<qreal>(EditorConstants::MinFixedZoneSize), height);
        x = qMax(0.0, x);
        y = qMax(0.0, y);
    } else {
        if (!skipSnapping) {
            const QVariantList allZones = m_zoneManager->zones();
            const QVariantMap snapped = m_snappingService->snapGeometry(x, y, width, height, allZones, zoneId);
            x = snapped[::PhosphorZones::ZoneJsonKeys::X].toDouble();
            y = snapped[::PhosphorZones::ZoneJsonKeys::Y].toDouble();
            width = snapped[::PhosphorZones::ZoneJsonKeys::Width].toDouble();
            height = snapped[::PhosphorZones::ZoneJsonKeys::Height].toDouble();
        }

        width = qMax(EditorConstants::MinZoneSize, width);
        height = qMax(EditorConstants::MinZoneSize, height);

        x = qBound(0.0, x, 1.0 - width);
        y = qBound(0.0, y, 1.0 - height);
    }

    const QRectF newGeometry(x, y, width, height);

    constexpr qreal tolerance = 0.0001;
    if (qAbs(oldGeometry.x() - newGeometry.x()) < tolerance && qAbs(oldGeometry.y() - newGeometry.y()) < tolerance
        && qAbs(oldGeometry.width() - newGeometry.width()) < tolerance
        && qAbs(oldGeometry.height() - newGeometry.height()) < tolerance) {
        return;
    }

    auto* command = new UpdateZoneGeometryCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, oldGeometry,
                                                  newGeometry, QString());
    m_undoController->push(command);
    markUnsaved();
}

void EditorController::updateZoneName(const QString& zoneId, const QString& name)
{
    if (!m_undoController || !m_zoneManager) {
        qCWarning(lcMullion) << "updateZoneName: undo controller or zone manager is null";
        Q_EMIT zoneNameValidationError(zoneId, tr("Services not initialized"));
        return;
    }

    const QString validationError = validateZoneName(zoneId, name);
    if (!validationError.isEmpty()) {
        Q_EMIT zoneNameValidationError(zoneId, validationError);
        return;
    }

    const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
    if (zone.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found for name update:" << zoneId;
        Q_EMIT zoneNameValidationError(zoneId, tr("Zone not found"));
        return;
    }

    const QString oldName = zone[::PhosphorZones::ZoneJsonKeys::Name].toString();
    if (oldName == name) {
        return;
    }

    auto* command = new UpdateZoneNameCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, oldName, name, QString());
    m_undoController->push(command);
    markUnsaved();
}

void EditorController::updateZoneNumber(const QString& zoneId, int number)
{
    if (!m_undoController || !m_zoneManager) {
        qCWarning(lcMullion) << "updateZoneNumber: undo controller or zone manager is null";
        Q_EMIT zoneNumberValidationError(zoneId, tr("Services not initialized"));
        return;
    }

    const QString validationError = validateZoneNumber(zoneId, number);
    if (!validationError.isEmpty()) {
        Q_EMIT zoneNumberValidationError(zoneId, validationError);
        return;
    }

    const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
    if (zone.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found for number update:" << zoneId;
        Q_EMIT zoneNumberValidationError(zoneId, tr("Zone not found"));
        return;
    }

    const int oldNumber = zone[::PhosphorZones::ZoneJsonKeys::ZoneNumber].toInt();
    if (oldNumber == number) {
        return;
    }

    auto* command =
        new UpdateZoneNumberCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, oldNumber, number, QString());
    m_undoController->push(command);

    markUnsaved();
}

void EditorController::updateZoneColor(const QString& zoneId, const QString& colorType, const QString& color)
{
    if (!servicesReady("update zone color")) {
        return;
    }

    const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
    if (zone.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found for color update:" << zoneId;
        return;
    }

    const QVariant oldValue = zone.value(colorType);
    if (oldValue.toString() == color) {
        return;
    }

    auto* command = new UpdateZoneAppearanceCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, colorType, oldValue,
                                                    color, QString());
    m_undoController->push(command);

    markUnsaved();
}

void EditorController::updateZoneAppearance(const QString& zoneId, const QString& propertyName, const QVariant& value)
{
    if (!servicesReady("update zone appearance")) {
        return;
    }

    const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
    if (zone.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found for appearance update:" << zoneId;
        return;
    }

    QVariant normalizedValue = value;
    QVariant oldValue = zone.value(propertyName);
    if (propertyName.compare(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode, Qt::CaseInsensitive) == 0) {
        normalizedValue = VariantParsing::parseOverlayDisplayMode(value);
        oldValue =
            VariantParsing::parseOverlayDisplayMode(zone.value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode));
    }
    if (oldValue == normalizedValue) {
        return;
    }

    const bool enablesCustomColors =
        propertyName.compare(::PhosphorZones::ZoneJsonKeys::UseCustomColors, Qt::CaseInsensitive) == 0
        && normalizedValue.toBool() && !oldValue.toBool();
    if (enablesCustomColors) {
        m_undoController->beginMacro(tr("Change Zone Appearance"));
    }

    auto* command = new UpdateZoneAppearanceCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, propertyName,
                                                    oldValue, normalizedValue, QString());
    m_undoController->push(command);

    if (enablesCustomColors) {
        seedCustomColors({zoneId});
        m_undoController->endMacro();
    }
    markUnsaved();
}

void EditorController::seedCustomColors(const QStringList& zoneIds)
{
    const std::array<std::pair<QLatin1String, QString>, 3> defaults{{
        {::PhosphorZones::ZoneJsonKeys::HighlightColor, m_defaultHighlightColor},
        {::PhosphorZones::ZoneJsonKeys::InactiveColor, m_defaultInactiveColor},
        {::PhosphorZones::ZoneJsonKeys::BorderColor, m_defaultBorderColor},
    }};
    for (const auto& [key, color] : defaults) {
        if (color.isEmpty()) {
            continue;
        }
        const QString colorType(key);
        QMap<QString, QString> oldColors;
        for (const QString& zoneId : zoneIds) {
            const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
            if (!zone.isEmpty()) {
                oldColors[zoneId] = zone.value(colorType).toString();
            }
        }
        m_undoController->push(
            new BatchUpdateColorCommand(QPointer<ZoneManager>(m_zoneManager), zoneIds, colorType, oldColors, color));
    }
}

void EditorController::deleteZone(const QString& zoneId)
{
    if (!servicesReady("delete zone")) {
        return;
    }

    const QVariantMap zoneData = m_zoneManager->getZoneById(zoneId);
    if (zoneData.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found for deletion:" << zoneId;
        Q_EMIT layoutSaveFailed(tr("Zone not found"));
        return;
    }

    auto* command = new DeleteZoneCommand(QPointer<ZoneManager>(m_zoneManager), zoneId, zoneData, QString());
    m_undoController->push(command);

    if (m_selectedZoneIds.contains(zoneId)) {
        m_selectedZoneIds.removeAll(zoneId);
        syncSelectionSignals();
    }

    markUnsaved();
}

int EditorController::zoneIndexById(const QString& zoneId) const
{
    if (!m_zoneManager) {
        return -1;
    }
    return m_zoneManager->findZoneIndex(zoneId);
}

QVariantMap EditorController::getZoneById(const QString& zoneId) const
{
    if (!m_zoneManager) {
        return QVariantMap();
    }
    return m_zoneManager->getZoneById(zoneId);
}

} // namespace Mullion
