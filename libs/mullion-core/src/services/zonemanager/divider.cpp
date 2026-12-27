// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/ZoneManager.h>

#include "../../Logging.h"

#include <MullionCore/EditorConstants.h>

#include <PhosphorZones/ZoneJsonKeys.h>

#include <QtMath>

namespace Mullion {

QVariantList ZoneManager::getZonesSharingEdge(const QString& zoneId, qreal edgeX, qreal edgeY, qreal threshold)
{
    QVariantList result;

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCDebug(lcMullionZone) << "Zone not found:" << zoneId;
        return result;
    }

    const QVariantMap zone1 = m_zones[index].toMap();
    const qreal z1x = zone1[PhosphorZones::ZoneJsonKeys::X].toDouble();
    const qreal z1y = zone1[PhosphorZones::ZoneJsonKeys::Y].toDouble();
    const qreal z1w = zone1[PhosphorZones::ZoneJsonKeys::Width].toDouble();
    const qreal z1h = zone1[PhosphorZones::ZoneJsonKeys::Height].toDouble();

    const bool checkRightEdge = qAbs(edgeX - (z1x + z1w)) < threshold;
    const bool checkBottomEdge = qAbs(edgeY - (z1y + z1h)) < threshold;

    for (int i = 0; i < m_zones.size(); ++i) {
        if (i == index) {
            continue;
        }

        const QVariantMap zone2 = m_zones[i].toMap();
        const qreal z2x = zone2[PhosphorZones::ZoneJsonKeys::X].toDouble();
        const qreal z2y = zone2[PhosphorZones::ZoneJsonKeys::Y].toDouble();
        const qreal z2w = zone2[PhosphorZones::ZoneJsonKeys::Width].toDouble();
        const qreal z2h = zone2[PhosphorZones::ZoneJsonKeys::Height].toDouble();

        bool sharesEdge = false;

        if (checkRightEdge && qAbs((z1x + z1w) - z2x) < threshold && z1y < (z2y + z2h) && (z1y + z1h) > z2y) {
            sharesEdge = true;
        }

        if (checkBottomEdge && qAbs((z1y + z1h) - z2y) < threshold && z1x < (z2x + z2w) && (z1x + z1w) > z2x) {
            sharesEdge = true;
        }

        if (sharesEdge) {
            QVariantMap zoneInfo;
            zoneInfo[PhosphorZones::ZoneJsonKeys::Id] = zone2[PhosphorZones::ZoneJsonKeys::Id].toString();
            zoneInfo[PhosphorZones::ZoneJsonKeys::X] = z2x;
            zoneInfo[PhosphorZones::ZoneJsonKeys::Y] = z2y;
            zoneInfo[PhosphorZones::ZoneJsonKeys::Width] = z2w;
            zoneInfo[PhosphorZones::ZoneJsonKeys::Height] = z2h;
            result.append(zoneInfo);
        }
    }

    return result;
}

QVector<ZoneGeometrySnapshot> ZoneManager::collectGeometriesAtDivider(const QString& zoneId1, const QString& zoneId2,
                                                                      bool isVertical)
{
    QVector<ZoneGeometrySnapshot> result;
    const auto snapshotAt = [this](int idx) {
        return geometrySnapshot(m_zones[idx].toMap()[PhosphorZones::ZoneJsonKeys::Id].toString());
    };
    const int index1 = findZoneIndex(zoneId1);
    const int index2 = findZoneIndex(zoneId2);

    if (index1 < 0 || index1 >= m_zones.size() || index2 < 0 || index2 >= m_zones.size()) {
        return result;
    }

    const QVariantMap zone1 = m_zones[index1].toMap();
    const QVariantMap zone2 = m_zones[index2].toMap();

    const qreal z1x = zone1[PhosphorZones::ZoneJsonKeys::X].toDouble();
    const qreal z1y = zone1[PhosphorZones::ZoneJsonKeys::Y].toDouble();
    const qreal z1w = zone1[PhosphorZones::ZoneJsonKeys::Width].toDouble();
    const qreal z2x = zone2[PhosphorZones::ZoneJsonKeys::X].toDouble();
    const qreal z2y = zone2[PhosphorZones::ZoneJsonKeys::Y].toDouble();
    const qreal z2h = zone2[PhosphorZones::ZoneJsonKeys::Height].toDouble();

    const qreal threshold = EditorConstants::EdgeThreshold;

    if (isVertical) {
        const qreal oldDividerPos =
            (z1x < z2x) ? (z1x + z1w) : (z2x + zone2[PhosphorZones::ZoneJsonKeys::Width].toDouble());

        QList<int> leftZones;
        QList<int> rightZones;
        leftZones.reserve(m_zones.size() / 2);
        rightZones.reserve(m_zones.size() / 2);

        for (int i = 0; i < m_zones.size(); ++i) {
            const QVariantMap zone = m_zones[i].toMap();
            const qreal zx = zone[PhosphorZones::ZoneJsonKeys::X].toDouble();
            const qreal zw = zone[PhosphorZones::ZoneJsonKeys::Width].toDouble();
            const qreal rightEdge = zx + zw;

            if (qAbs(rightEdge - oldDividerPos) < threshold) {
                leftZones.append(i);
            } else if (qAbs(zx - oldDividerPos) < threshold) {
                rightZones.append(i);
            }
        }

        for (int idx : leftZones) {
            result.append(snapshotAt(idx));
        }
        for (int idx : rightZones) {
            result.append(snapshotAt(idx));
        }
    } else {
        const qreal oldDividerPos =
            (z1y < z2y) ? (z1y + zone1[PhosphorZones::ZoneJsonKeys::Height].toDouble()) : (z2y + z2h);

        QList<int> topZones;
        QList<int> bottomZones;
        topZones.reserve(m_zones.size() / 2);
        bottomZones.reserve(m_zones.size() / 2);

        for (int i = 0; i < m_zones.size(); ++i) {
            const QVariantMap zone = m_zones[i].toMap();
            const qreal zy = zone[PhosphorZones::ZoneJsonKeys::Y].toDouble();
            const qreal zh = zone[PhosphorZones::ZoneJsonKeys::Height].toDouble();
            const qreal bottomEdge = zy + zh;

            if (qAbs(bottomEdge - oldDividerPos) < threshold) {
                topZones.append(i);
            } else if (qAbs(zy - oldDividerPos) < threshold) {
                bottomZones.append(i);
            }
        }

        for (int idx : topZones) {
            result.append(snapshotAt(idx));
        }
        for (int idx : bottomZones) {
            result.append(snapshotAt(idx));
        }
    }

    return result;
}

bool ZoneManager::resizeZonesAtDivider(const QString& zoneId1, const QString& zoneId2, qreal newDividerX,
                                       qreal newDividerY, bool isVertical)
{
    if (!qIsFinite(newDividerX) || !qIsFinite(newDividerY)) {
        qCWarning(lcMullionZone) << "Non-finite divider position rejected:" << newDividerX << newDividerY;
        return false;
    }

    const int index1 = findZoneIndex(zoneId1);
    const int index2 = findZoneIndex(zoneId2);

    if (index1 < 0 || index1 >= m_zones.size() || index2 < 0 || index2 >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Invalid zone IDs for divider resize";
        return false;
    }

    const QVariantMap zone1 = m_zones[index1].toMap();
    const QVariantMap zone2 = m_zones[index2].toMap();

    const qreal z1x = zone1[PhosphorZones::ZoneJsonKeys::X].toDouble();
    const qreal z1y = zone1[PhosphorZones::ZoneJsonKeys::Y].toDouble();
    const qreal z1w = zone1[PhosphorZones::ZoneJsonKeys::Width].toDouble();
    const qreal z2x = zone2[PhosphorZones::ZoneJsonKeys::X].toDouble();
    const qreal z2y = zone2[PhosphorZones::ZoneJsonKeys::Y].toDouble();
    const qreal z2h = zone2[PhosphorZones::ZoneJsonKeys::Height].toDouble();

    const qreal threshold = EditorConstants::EdgeThreshold;
    const qreal minSize = EditorConstants::MinZoneSize;
    bool changed = false;

    if (isVertical) {
        const qreal oldDividerPos =
            (z1x < z2x) ? (z1x + z1w) : (z2x + zone2[PhosphorZones::ZoneJsonKeys::Width].toDouble());

        QList<int> leftZones;
        QList<int> rightZones;
        leftZones.reserve(m_zones.size() / 2);
        rightZones.reserve(m_zones.size() / 2);

        for (int i = 0; i < m_zones.size(); ++i) {
            const QVariantMap zone = m_zones[i].toMap();
            const qreal zx = zone[PhosphorZones::ZoneJsonKeys::X].toDouble();
            const qreal zw = zone[PhosphorZones::ZoneJsonKeys::Width].toDouble();
            if (qAbs((zx + zw) - oldDividerPos) < threshold) {
                leftZones.append(i);
            } else if (qAbs(zx - oldDividerPos) < threshold) {
                rightZones.append(i);
            }
        }

        const qreal deltaX = newDividerX - oldDividerPos;
        bool valid = true;

        for (int idx : leftZones) {
            const QVariantMap zone = m_zones[idx].toMap();
            const qreal newWidth = zone[PhosphorZones::ZoneJsonKeys::Width].toDouble() + deltaX;
            const qreal zx = zone[PhosphorZones::ZoneJsonKeys::X].toDouble();
            if (newWidth < minSize || zx + newWidth > 1.0) {
                valid = false;
                break;
            }
        }

        if (valid) {
            for (int idx : rightZones) {
                const QVariantMap zone = m_zones[idx].toMap();
                const qreal zx = zone[PhosphorZones::ZoneJsonKeys::X].toDouble();
                const qreal zw = zone[PhosphorZones::ZoneJsonKeys::Width].toDouble();
                const qreal newX = zx + deltaX;
                const qreal newWidth = zw - deltaX;
                if (newWidth < minSize || newX < 0.0 || newX + newWidth > 1.0) {
                    valid = false;
                    break;
                }
            }
        }

        if (!valid) {
            qCWarning(lcMullionZone) << "Divider resize would create invalid zones";
            return false;
        }
        if (leftZones.isEmpty() && rightZones.isEmpty()) {
            return false;
        }

        for (int idx : leftZones) {
            QVariantMap zone = m_zones[idx].toMap();
            const QString zoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();
            const qreal zx = zone[PhosphorZones::ZoneJsonKeys::X].toDouble();
            const qreal oldW = zone[PhosphorZones::ZoneJsonKeys::Width].toDouble();
            const qreal newWidth = qMax(minSize, newDividerX - zx);
            if (qFuzzyCompare(1.0 + oldW, 1.0 + newWidth)) {
                continue;
            }

            changed = true;
            zone[PhosphorZones::ZoneJsonKeys::Width] = newWidth;
            if (isFixedMode(zone)) {
                syncFixedFromRelative(zone);
            }
            m_zones[idx] = zone;
            if (m_batchUpdateDepth > 0) {
                m_pendingGeometryChanges.insert(zoneId);
                m_pendingZonesChanged = true;
                m_pendingZonesModified = true;
            } else {
                Q_EMIT zoneGeometryChanged(zoneId);
            }
        }

        for (int idx : rightZones) {
            QVariantMap zone = m_zones[idx].toMap();
            const QString zoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();
            const qreal oldX = zone[PhosphorZones::ZoneJsonKeys::X].toDouble();
            const qreal oldW = zone[PhosphorZones::ZoneJsonKeys::Width].toDouble();
            qreal newX = newDividerX;
            qreal newWidth = (oldX + oldW) - newX;

            if (newWidth < minSize) {
                newWidth = minSize;
                newX = (oldX + oldW) - minSize;
            }
            if (qFuzzyCompare(1.0 + oldX, 1.0 + newX) && qFuzzyCompare(1.0 + oldW, 1.0 + newWidth)) {
                continue;
            }

            changed = true;
            zone[PhosphorZones::ZoneJsonKeys::X] = newX;
            zone[PhosphorZones::ZoneJsonKeys::Width] = newWidth;
            if (isFixedMode(zone)) {
                syncFixedFromRelative(zone);
            }
            m_zones[idx] = zone;
            if (m_batchUpdateDepth > 0) {
                m_pendingGeometryChanges.insert(zoneId);
                m_pendingZonesChanged = true;
                m_pendingZonesModified = true;
            } else {
                Q_EMIT zoneGeometryChanged(zoneId);
            }
        }
    } else {
        const qreal oldDividerPos =
            (z1y < z2y) ? (z1y + zone1[PhosphorZones::ZoneJsonKeys::Height].toDouble()) : (z2y + z2h);

        QList<int> topZones;
        QList<int> bottomZones;
        topZones.reserve(m_zones.size() / 2);
        bottomZones.reserve(m_zones.size() / 2);

        for (int i = 0; i < m_zones.size(); ++i) {
            const QVariantMap zone = m_zones[i].toMap();
            const qreal zy = zone[PhosphorZones::ZoneJsonKeys::Y].toDouble();
            const qreal zh = zone[PhosphorZones::ZoneJsonKeys::Height].toDouble();
            if (qAbs((zy + zh) - oldDividerPos) < threshold) {
                topZones.append(i);
            } else if (qAbs(zy - oldDividerPos) < threshold) {
                bottomZones.append(i);
            }
        }

        const qreal deltaY = newDividerY - oldDividerPos;
        bool valid = true;

        for (int idx : topZones) {
            const QVariantMap zone = m_zones[idx].toMap();
            const qreal newHeight = zone[PhosphorZones::ZoneJsonKeys::Height].toDouble() + deltaY;
            const qreal zy = zone[PhosphorZones::ZoneJsonKeys::Y].toDouble();
            if (newHeight < minSize || zy + newHeight > 1.0) {
                valid = false;
                break;
            }
        }

        if (valid) {
            for (int idx : bottomZones) {
                const QVariantMap zone = m_zones[idx].toMap();
                const qreal zy = zone[PhosphorZones::ZoneJsonKeys::Y].toDouble();
                const qreal zh = zone[PhosphorZones::ZoneJsonKeys::Height].toDouble();
                const qreal newY = zy + deltaY;
                const qreal newHeight = zh - deltaY;
                if (newHeight < minSize || newY < 0.0 || newY + newHeight > 1.0) {
                    valid = false;
                    break;
                }
            }
        }

        if (!valid) {
            qCWarning(lcMullionZone) << "Divider resize would create invalid zones";
            return false;
        }
        if (topZones.isEmpty() && bottomZones.isEmpty()) {
            return false;
        }

        for (int idx : topZones) {
            QVariantMap zone = m_zones[idx].toMap();
            const QString zoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();
            const qreal zy = zone[PhosphorZones::ZoneJsonKeys::Y].toDouble();
            const qreal oldH = zone[PhosphorZones::ZoneJsonKeys::Height].toDouble();
            const qreal newHeight = qMax(minSize, newDividerY - zy);
            if (qFuzzyCompare(1.0 + oldH, 1.0 + newHeight)) {
                continue;
            }

            changed = true;
            zone[PhosphorZones::ZoneJsonKeys::Height] = newHeight;
            if (isFixedMode(zone)) {
                syncFixedFromRelative(zone);
            }
            m_zones[idx] = zone;
            if (m_batchUpdateDepth > 0) {
                m_pendingGeometryChanges.insert(zoneId);
                m_pendingZonesChanged = true;
                m_pendingZonesModified = true;
            } else {
                Q_EMIT zoneGeometryChanged(zoneId);
            }
        }

        for (int idx : bottomZones) {
            QVariantMap zone = m_zones[idx].toMap();
            const QString zoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();
            const qreal oldY = zone[PhosphorZones::ZoneJsonKeys::Y].toDouble();
            const qreal oldH = zone[PhosphorZones::ZoneJsonKeys::Height].toDouble();
            qreal newY = newDividerY;
            qreal newHeight = (oldY + oldH) - newY;

            if (newHeight < minSize) {
                newHeight = minSize;
                newY = (oldY + oldH) - minSize;
            }
            if (qFuzzyCompare(1.0 + oldY, 1.0 + newY) && qFuzzyCompare(1.0 + oldH, 1.0 + newHeight)) {
                continue;
            }

            changed = true;
            zone[PhosphorZones::ZoneJsonKeys::Y] = newY;
            zone[PhosphorZones::ZoneJsonKeys::Height] = newHeight;
            if (isFixedMode(zone)) {
                syncFixedFromRelative(zone);
            }
            m_zones[idx] = zone;
            if (m_batchUpdateDepth > 0) {
                m_pendingGeometryChanges.insert(zoneId);
                m_pendingZonesChanged = true;
                m_pendingZonesModified = true;
            } else {
                Q_EMIT zoneGeometryChanged(zoneId);
            }
        }
    }

    if (!changed) {
        return false;
    }

    if (m_batchUpdateDepth == 0) {
        Q_EMIT zonesChanged();
        Q_EMIT zonesModified();
    }
    return true;
}

} // namespace Mullion
