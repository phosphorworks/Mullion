// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/ZoneManager.h>

#include "../../Logging.h"
#include "../../helpers/VariantParsing.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorGapsModel.h>

#include <PhosphorZones/ZoneJsonKeys.h>

#include <QSet>
#include <QUuid>
#include <QtMath>

namespace Mullion {

void ZoneManager::setDefaultColors(const QString& highlightColor, const QString& inactiveColor,
                                   const QString& borderColor)
{
    m_defaultHighlightColor = highlightColor;
    m_defaultInactiveColor = inactiveColor;
    m_defaultBorderColor = borderColor;
}

QString ZoneManager::addZoneFromMap(const QVariantMap& zoneData, bool allowIdReuse, int insertIndex)
{
    if (zoneData.isEmpty()) {
        qCWarning(lcMullionZone) << "Empty zone data for addZoneFromMap";
        return QString();
    }

    if (!zoneData.contains(PhosphorZones::ZoneJsonKeys::Id) || !zoneData.contains(PhosphorZones::ZoneJsonKeys::X)
        || !zoneData.contains(PhosphorZones::ZoneJsonKeys::Y) || !zoneData.contains(PhosphorZones::ZoneJsonKeys::Width)
        || !zoneData.contains(PhosphorZones::ZoneJsonKeys::Height)) {
        qCWarning(lcMullionZone) << "Zone data: invalid, missing required fields";
        return QString();
    }

    const qreal x = zoneData[PhosphorZones::ZoneJsonKeys::X].toDouble();
    const qreal y = zoneData[PhosphorZones::ZoneJsonKeys::Y].toDouble();
    const qreal width = zoneData[PhosphorZones::ZoneJsonKeys::Width].toDouble();
    const qreal height = zoneData[PhosphorZones::ZoneJsonKeys::Height].toDouble();

    if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(width) || !qIsFinite(height)) {
        qCWarning(lcMullionZone) << "Non-finite zone geometry for addZoneFromMap";
        return QString();
    }

    if (isFixedMode(zoneData)) {
        const QRectF fixedGeo = extractFixedGeometry(zoneData);
        if (!qIsFinite(fixedGeo.x()) || !qIsFinite(fixedGeo.y()) || !qIsFinite(fixedGeo.width())
            || !qIsFinite(fixedGeo.height()) || fixedGeo.x() < 0.0 || fixedGeo.y() < 0.0
            || fixedGeo.width() < static_cast<qreal>(EditorConstants::MinFixedZoneSize)
            || fixedGeo.height() < static_cast<qreal>(EditorConstants::MinFixedZoneSize)) {
            qCWarning(lcMullionZone) << "Invalid fixed zone geometry for addZoneFromMap:" << fixedGeo;
            return QString();
        }
    } else {
        if (x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0 || width <= 0.0 || width > 1.0 || height <= 0.0 || height > 1.0) {
            qCWarning(lcMullionZone) << "Invalid zone geometry for addZoneFromMap";
            return QString();
        }
    }

    QString zoneId = zoneData[PhosphorZones::ZoneJsonKeys::Id].toString();
    int existingIndex = -1;
    if (zoneId.isEmpty()) {
        zoneId = QUuid::createUuid().toString();
    } else {
        existingIndex = findZoneIndex(zoneId);
        if (existingIndex >= 0 && !allowIdReuse) {
            zoneId = QUuid::createUuid().toString();
            existingIndex = -1;
        }
    }

    const QString name = zoneData.contains(PhosphorZones::ZoneJsonKeys::Name)
        ? zoneData[PhosphorZones::ZoneJsonKeys::Name].toString()
        : QString();
    const int zoneNumber = zoneData.contains(PhosphorZones::ZoneJsonKeys::ZoneNumber)
        ? zoneData[PhosphorZones::ZoneJsonKeys::ZoneNumber].toInt()
        : nextAvailableZoneNumber();

    QVariantMap zone = createZone(name, zoneNumber, x, y, width, height);
    zone[PhosphorZones::ZoneJsonKeys::Id] = zoneId;

    if (zoneData.contains(PhosphorZones::ZoneJsonKeys::HighlightColor)) {
        zone[PhosphorZones::ZoneJsonKeys::HighlightColor] =
            zoneData[PhosphorZones::ZoneJsonKeys::HighlightColor].toString();
    }
    if (zoneData.contains(PhosphorZones::ZoneJsonKeys::InactiveColor)) {
        zone[PhosphorZones::ZoneJsonKeys::InactiveColor] =
            zoneData[PhosphorZones::ZoneJsonKeys::InactiveColor].toString();
    }
    if (zoneData.contains(PhosphorZones::ZoneJsonKeys::BorderColor)) {
        zone[PhosphorZones::ZoneJsonKeys::BorderColor] = zoneData[PhosphorZones::ZoneJsonKeys::BorderColor].toString();
    }
    if (zoneData.contains(PhosphorZones::ZoneJsonKeys::ActiveOpacity)) {
        zone[PhosphorZones::ZoneJsonKeys::ActiveOpacity] =
            zoneData[PhosphorZones::ZoneJsonKeys::ActiveOpacity].toDouble();
    }
    if (zoneData.contains(PhosphorZones::ZoneJsonKeys::InactiveOpacity)) {
        zone[PhosphorZones::ZoneJsonKeys::InactiveOpacity] =
            zoneData[PhosphorZones::ZoneJsonKeys::InactiveOpacity].toDouble();
    }
    if (zoneData.contains(PhosphorZones::ZoneJsonKeys::BorderWidth)) {
        zone[PhosphorZones::ZoneJsonKeys::BorderWidth] = zoneData[PhosphorZones::ZoneJsonKeys::BorderWidth].toInt();
    }
    if (zoneData.contains(PhosphorZones::ZoneJsonKeys::BorderRadius)) {
        zone[PhosphorZones::ZoneJsonKeys::BorderRadius] = zoneData[PhosphorZones::ZoneJsonKeys::BorderRadius].toInt();
    }
    if (zoneData.contains(PhosphorZones::ZoneJsonKeys::OverlayDisplayMode)) {
        const auto parsedMode = VariantParsing::readExactInt(zoneData[PhosphorZones::ZoneJsonKeys::OverlayDisplayMode]);
        zone[PhosphorZones::ZoneJsonKeys::OverlayDisplayMode] =
            parsedMode ? EditorGapsModel::clampOverride(*parsedMode, GapDefaults::OverlayDisplayModeMax) : -1;
    }

    const QString useCustomColorsKey = QString::fromLatin1(PhosphorZones::ZoneJsonKeys::UseCustomColors);
    if (zoneData.contains(useCustomColorsKey)) {
        zone[useCustomColorsKey] = zoneData[useCustomColorsKey].toBool();
    }

    if (zoneData.contains(PhosphorZones::ZoneJsonKeys::GeometryMode)) {
        zone[PhosphorZones::ZoneJsonKeys::GeometryMode] = zoneData[PhosphorZones::ZoneJsonKeys::GeometryMode].toInt();
    }
    if (zoneData.contains(PhosphorZones::ZoneJsonKeys::FixedX)) {
        zone[PhosphorZones::ZoneJsonKeys::FixedX] = zoneData[PhosphorZones::ZoneJsonKeys::FixedX].toDouble();
        zone[PhosphorZones::ZoneJsonKeys::FixedY] = zoneData[PhosphorZones::ZoneJsonKeys::FixedY].toDouble();
        zone[PhosphorZones::ZoneJsonKeys::FixedWidth] = zoneData[PhosphorZones::ZoneJsonKeys::FixedWidth].toDouble();
        zone[PhosphorZones::ZoneJsonKeys::FixedHeight] = zoneData[PhosphorZones::ZoneJsonKeys::FixedHeight].toDouble();
    }
    if (isFixedMode(zone) && zone.contains(PhosphorZones::ZoneJsonKeys::FixedX)) {
        syncRelativeFromFixed(zone);
    }

    const auto sanitizedNumber = [this](int desired, int selfIndex) -> int {
        if (desired >= 1 && desired <= 99) {
            bool collides = false;
            for (int i = 0; i < m_zones.size(); ++i) {
                if (i == selfIndex) {
                    continue;
                }
                if (m_zones[i].toMap().value(PhosphorZones::ZoneJsonKeys::ZoneNumber).toInt() == desired) {
                    collides = true;
                    break;
                }
            }
            if (!collides) {
                return desired;
            }
        }
        return nextAvailableZoneNumber();
    };

    if (existingIndex >= 0 && allowIdReuse) {
        zone[PhosphorZones::ZoneJsonKeys::ZOrder] = existingIndex;
        zone[PhosphorZones::ZoneJsonKeys::ZoneNumber] =
            sanitizedNumber(zone[PhosphorZones::ZoneJsonKeys::ZoneNumber].toInt(), existingIndex);
        m_zones[existingIndex] = zone;

        if (m_batchUpdateDepth > 0) {
            m_pendingColorChanges.insert(zoneId);
            m_pendingZonesChanged = true;
            m_pendingZonesModified = true;
        } else {
            Q_EMIT zoneGeometryChanged(zoneId);
            Q_EMIT zoneNameChanged(zoneId);
            Q_EMIT zoneNumberChanged(zoneId);
            Q_EMIT zoneColorChanged(zoneId);
            Q_EMIT zonesChanged();
            Q_EMIT zonesModified();
        }
    } else {
        zone[PhosphorZones::ZoneJsonKeys::ZoneNumber] =
            sanitizedNumber(zone[PhosphorZones::ZoneJsonKeys::ZoneNumber].toInt(), -1);

        const int at = (insertIndex >= 0 && insertIndex < m_zones.size()) ? insertIndex : m_zones.size();
        m_zones.insert(at, zone);
        updateAllZOrderValues();

        if (m_batchUpdateDepth > 0) {
            m_pendingZoneAdded.insert(zoneId);
            m_pendingZonesChanged = true;
            m_pendingZonesModified = true;
        } else {
            Q_EMIT zoneAdded(zoneId);
            Q_EMIT zonesChanged();
            Q_EMIT zonesModified();
        }
    }

    return zoneId;
}

QVariantMap ZoneManager::getZoneById(const QString& zoneId) const
{
    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        return QVariantMap();
    }
    return m_zones[index].toMap();
}

void ZoneManager::setZoneData(const QString& zoneId, const QVariantMap& zoneData)
{
    if (zoneId.isEmpty() || zoneData.isEmpty()) {
        qCWarning(lcMullionZone) << "Empty zone ID or data for setZoneData";
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for setZoneData:" << zoneId;
        return;
    }

    m_zones[index] = zoneData;
    Q_EMIT zonesChanged();
    Q_EMIT zonesModified();
}

void ZoneManager::restoreZones(const QVariantList& zones)
{
    QSet<QString> zoneIds;
    QSet<int> zoneNumbers;
    QVariantList validated;
    bool hasDuplicates = false;

    for (const QVariant& zoneVar : zones) {
        if (!zoneVar.canConvert<QVariantMap>()) {
            qCWarning(lcMullionZone) << "Invalid zone data type in restoreZones";
            return;
        }

        const QVariantMap zone = zoneVar.toMap();

        if (!zone.contains(PhosphorZones::ZoneJsonKeys::Id) || !zone.contains(PhosphorZones::ZoneJsonKeys::X)
            || !zone.contains(PhosphorZones::ZoneJsonKeys::Y) || !zone.contains(PhosphorZones::ZoneJsonKeys::Width)
            || !zone.contains(PhosphorZones::ZoneJsonKeys::Height)) {
            qCWarning(lcMullionZone) << "restoreZones: invalid zone data, missing required fields";
            return;
        }

        const qreal x = zone[PhosphorZones::ZoneJsonKeys::X].toDouble();
        const qreal y = zone[PhosphorZones::ZoneJsonKeys::Y].toDouble();
        const qreal width = zone[PhosphorZones::ZoneJsonKeys::Width].toDouble();
        const qreal height = zone[PhosphorZones::ZoneJsonKeys::Height].toDouble();

        if (isFixedMode(zone)) {
            if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(width) || !qIsFinite(height)) {
                qCWarning(lcMullionZone) << "Invalid relative fallback in fixed zone restoreZones";
                return;
            }
            const QRectF fixedGeo = extractFixedGeometry(zone);
            if (!qIsFinite(fixedGeo.x()) || !qIsFinite(fixedGeo.y()) || !qIsFinite(fixedGeo.width())
                || !qIsFinite(fixedGeo.height()) || fixedGeo.width() <= 0.0 || fixedGeo.height() <= 0.0) {
                qCWarning(lcMullionZone) << "Invalid fixed zone geometry in restoreZones:" << fixedGeo;
                return;
            }
        } else {
            if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(width) || !qIsFinite(height) || x < 0.0 || x > 1.0
                || y < 0.0 || y > 1.0 || width <= 0.0 || width > 1.0 || height <= 0.0 || height > 1.0) {
                qCWarning(lcMullionZone) << "Invalid zone geometry in restoreZones:" << x << y << width << height;
                return;
            }
        }

        const QString zoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();
        if (zoneId.isEmpty()) {
            qCWarning(lcMullionZone) << "Empty zone ID in restoreZones";
            return;
        }
        if (zoneIds.contains(zoneId)) {
            qCWarning(lcMullionZone) << "Duplicate zone ID in restoreZones, skipping:" << zoneId;
            hasDuplicates = true;
            continue;
        }
        zoneIds.insert(zoneId);

        const int zoneNumber = zone[PhosphorZones::ZoneJsonKeys::ZoneNumber].toInt();
        if (zoneNumber > 0 && zoneNumbers.contains(zoneNumber)) {
            qCWarning(lcMullionZone) << "Duplicate zone number in restoreZones, kept as-is:" << zoneNumber;
        }
        if (zoneNumber > 0) {
            zoneNumbers.insert(zoneNumber);
        }

        validated.append(zoneVar);
    }

    m_zones = hasDuplicates ? validated : zones;
    updateAllZOrderValues();
    Q_EMIT zonesChanged();
    Q_EMIT zonesModified();
}

} // namespace Mullion
