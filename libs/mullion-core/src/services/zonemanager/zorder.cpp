// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/ZoneManager.h>

#include "../../Logging.h"

#include <MullionCore/EditorConstants.h>

#include <PhosphorZones/Zone.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QtMath>

namespace Mullion {

QString ZoneManager::duplicateZone(const QString& zoneId)
{
    const auto zoneOpt = getValidatedZone(zoneId);
    if (!zoneOpt) {
        qCWarning(lcMullionZone) << "Zone not found for duplication:" << zoneId;
        return QString();
    }

    const QVariantMap& srcZone = *zoneOpt;
    const QString originalName = srcZone[PhosphorZones::ZoneJsonKeys::Name].toString();
    const int zoneNumber = nextAvailableZoneNumber();
    const QString copyName = tr("%1 (Copy)").arg(originalName);

    if (isFixedMode(srcZone)) {
        const QRectF fixedGeo = extractFixedGeometry(srcZone);
        const qreal fx = qMax(0.0, fixedGeo.x() + EditorConstants::DuplicateOffsetPixels);
        const qreal fy = qMax(0.0, fixedGeo.y() + EditorConstants::DuplicateOffsetPixels);

        QVariantMap duplicate = createZone(copyName, zoneNumber, 0, 0, 0.25, 0.25);
        duplicate[PhosphorZones::ZoneJsonKeys::GeometryMode] = static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed);
        duplicate[PhosphorZones::ZoneJsonKeys::FixedX] = fx;
        duplicate[PhosphorZones::ZoneJsonKeys::FixedY] = fy;
        duplicate[PhosphorZones::ZoneJsonKeys::FixedWidth] = fixedGeo.width();
        duplicate[PhosphorZones::ZoneJsonKeys::FixedHeight] = fixedGeo.height();
        syncRelativeFromFixed(duplicate);

        const QString newZoneId = duplicate[PhosphorZones::ZoneJsonKeys::Id].toString();
        m_zones.append(duplicate);
        emitZoneSignal(SignalType::ZoneAdded, newZoneId);
        return newZoneId;
    }

    const QRectF original = extractZoneGeometry(srcZone);
    const qreal newX = qMin(original.x() + EditorConstants::DuplicateOffset, 1.0 - original.width());
    const qreal newY = qMin(original.y() + EditorConstants::DuplicateOffset, 1.0 - original.height());

    const QVariantMap duplicate = createZone(copyName, zoneNumber, newX, newY, original.width(), original.height());
    const QString newZoneId = duplicate[PhosphorZones::ZoneJsonKeys::Id].toString();

    m_zones.append(duplicate);
    emitZoneSignal(SignalType::ZoneAdded, newZoneId);

    return newZoneId;
}

QString ZoneManager::splitZone(const QString& zoneId, bool horizontal)
{
    const auto zoneOpt = getValidatedZone(zoneId);
    if (!zoneOpt) {
        qCWarning(lcMullionZone) << "Zone not found for split:" << zoneId;
        return QString();
    }

    const int index = findZoneIndex(zoneId);
    QVariantMap original = *zoneOpt;

    if (isFixedMode(original)) {
        const QRectF fixedGeo = extractFixedGeometry(original);
        const qreal minFixedSize = static_cast<qreal>(EditorConstants::MinFixedZoneSize);

        const qreal splitDim = horizontal ? qRound(fixedGeo.height() / 2.0) : qRound(fixedGeo.width() / 2.0);
        const qreal remainDim = horizontal ? (fixedGeo.height() - splitDim) : (fixedGeo.width() - splitDim);
        if (splitDim < minFixedSize || remainDim < minFixedSize) {
            qCWarning(lcMullionZone) << "split fixed zone: resulting zones too small"
                                     << "(dimension:" << (horizontal ? fixedGeo.height() : fixedGeo.width())
                                     << "px, min:" << minFixedSize << "px)";
            return QString();
        }

        if (horizontal) {
            original[PhosphorZones::ZoneJsonKeys::FixedHeight] = splitDim;
        } else {
            original[PhosphorZones::ZoneJsonKeys::FixedWidth] = splitDim;
        }
        syncRelativeFromFixed(original);
        m_zones[index] = original;
        emitZoneSignal(SignalType::GeometryChanged, zoneId, false);

        const int zoneNumber = nextAvailableZoneNumber();
        QVariantMap newZone = createZone(tr("Zone %1").arg(zoneNumber), zoneNumber, 0, 0, 0.25, 0.25);
        newZone[PhosphorZones::ZoneJsonKeys::GeometryMode] = static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed);
        if (horizontal) {
            newZone[PhosphorZones::ZoneJsonKeys::FixedX] = fixedGeo.x();
            newZone[PhosphorZones::ZoneJsonKeys::FixedY] = fixedGeo.y() + splitDim;
            newZone[PhosphorZones::ZoneJsonKeys::FixedWidth] = fixedGeo.width();
            newZone[PhosphorZones::ZoneJsonKeys::FixedHeight] = remainDim;
        } else {
            newZone[PhosphorZones::ZoneJsonKeys::FixedX] = fixedGeo.x() + splitDim;
            newZone[PhosphorZones::ZoneJsonKeys::FixedY] = fixedGeo.y();
            newZone[PhosphorZones::ZoneJsonKeys::FixedWidth] = remainDim;
            newZone[PhosphorZones::ZoneJsonKeys::FixedHeight] = fixedGeo.height();
        }
        syncRelativeFromFixed(newZone);

        const QString newZoneId = newZone[PhosphorZones::ZoneJsonKeys::Id].toString();
        m_zones.append(newZone);
        emitZoneSignal(SignalType::ZoneAdded, newZoneId);
        return newZoneId;
    }

    const QRectF geom = extractZoneGeometry(original);
    const qreal minSize = EditorConstants::MinZoneSize;

    if (horizontal) {
        const qreal newH = geom.height() / 2.0;
        if (newH < minSize) {
            qCWarning(lcMullionZone) << "split horizontally: resulting zones would be too small";
            return QString();
        }
    } else {
        const qreal newW = geom.width() / 2.0;
        if (newW < minSize) {
            qCWarning(lcMullionZone) << "split vertically: resulting zones would be too small";
            return QString();
        }
    }

    const int zoneNumber = nextAvailableZoneNumber();
    QVariantMap newZone;

    if (horizontal) {
        const qreal newH = geom.height() / 2.0;
        original[PhosphorZones::ZoneJsonKeys::Height] = newH;
        m_zones[index] = original;
        emitZoneSignal(SignalType::GeometryChanged, zoneId, false);
        newZone = createZone(tr("Zone %1").arg(zoneNumber), zoneNumber, geom.x(), geom.y() + newH, geom.width(), newH);
    } else {
        const qreal newW = geom.width() / 2.0;
        original[PhosphorZones::ZoneJsonKeys::Width] = newW;
        m_zones[index] = original;
        emitZoneSignal(SignalType::GeometryChanged, zoneId, false);
        newZone = createZone(tr("Zone %1").arg(zoneNumber), zoneNumber, geom.x() + newW, geom.y(), newW, geom.height());
    }

    const QString newZoneId = newZone[PhosphorZones::ZoneJsonKeys::Id].toString();
    m_zones.append(newZone);
    emitZoneSignal(SignalType::ZoneAdded, newZoneId);

    return newZoneId;
}

void ZoneManager::bringToFront(const QString& zoneId)
{
    if (zoneId.isEmpty()) {
        qCWarning(lcMullionZone) << "Empty zone ID for bring to front";
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for bring to front:" << zoneId;
        return;
    }
    if (index == m_zones.size() - 1) {
        return;
    }

    const QVariant zone = m_zones.takeAt(index);
    m_zones.append(zone);

    updateAllZOrderValues();
    emitZoneSignal(SignalType::ZOrderChanged, zoneId);
}

void ZoneManager::sendToBack(const QString& zoneId)
{
    if (zoneId.isEmpty()) {
        qCWarning(lcMullionZone) << "Empty zone ID for send to back";
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for send to back:" << zoneId;
        return;
    }
    if (index == 0) {
        return;
    }

    const QVariant zone = m_zones.takeAt(index);
    m_zones.prepend(zone);

    updateAllZOrderValues();
    emitZoneSignal(SignalType::ZOrderChanged, zoneId);
}

void ZoneManager::bringForward(const QString& zoneId)
{
    if (zoneId.isEmpty()) {
        qCWarning(lcMullionZone) << "Empty zone ID for bring forward";
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for bring forward:" << zoneId;
        return;
    }
    if (index == m_zones.size() - 1) {
        return;
    }

    m_zones.swapItemsAt(index, index + 1);

    QVariantMap zone1 = m_zones[index].toMap();
    QVariantMap zone2 = m_zones[index + 1].toMap();
    zone1[PhosphorZones::ZoneJsonKeys::ZOrder] = index;
    zone2[PhosphorZones::ZoneJsonKeys::ZOrder] = index + 1;
    m_zones[index] = zone1;
    m_zones[index + 1] = zone2;

    emitZoneSignal(SignalType::ZOrderChanged, zoneId);
}

void ZoneManager::sendBackward(const QString& zoneId)
{
    if (zoneId.isEmpty()) {
        qCWarning(lcMullionZone) << "Empty zone ID for send backward";
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for send backward:" << zoneId;
        return;
    }
    if (index == 0) {
        return;
    }

    m_zones.swapItemsAt(index, index - 1);

    QVariantMap zone1 = m_zones[index - 1].toMap();
    QVariantMap zone2 = m_zones[index].toMap();
    zone1[PhosphorZones::ZoneJsonKeys::ZOrder] = index - 1;
    zone2[PhosphorZones::ZoneJsonKeys::ZOrder] = index;
    m_zones[index - 1] = zone1;
    m_zones[index] = zone2;

    emitZoneSignal(SignalType::ZOrderChanged, zoneId);
}

} // namespace Mullion
