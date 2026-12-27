// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/ZoneAutoFiller.h>

#include "../Logging.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/ZoneManager.h>

#include <PhosphorZones/ZoneJsonKeys.h>

#include <QSizeF>
#include <QtMath>

#include <algorithm>

namespace Mullion {

ZoneAutoFiller::ZoneAutoFiller(ZoneManager* manager, QObject* parent)
    : QObject(parent)
    , m_manager(manager)
{
}

void ZoneAutoFiller::applyRelativeGeometry(const QString& zoneId, qreal rx, qreal ry, qreal rw, qreal rh)
{
    const QVariantMap z = m_manager->getZoneById(zoneId);
    if (z.isEmpty()) {
        return;
    }
    if (ZoneManager::isFixedMode(z)) {
        const QSizeF ss = m_manager->effectiveScreenSizeF();
        m_manager->updateZoneGeometry(zoneId, rx * ss.width(), ry * ss.height(), rw * ss.width(), rh * ss.height());
    } else {
        m_manager->updateZoneGeometry(zoneId, rx, ry, rw, rh);
    }
}

bool ZoneAutoFiller::isRectangleEmpty(const QRectF& rect, const QString& excludeZoneId) const
{
    const qreal threshold = EditorConstants::OverlapThreshold;
    const QVariantList& zones = m_manager->zones();

    for (const QVariant& zoneVar : zones) {
        const QVariantMap zone = zoneVar.toMap();
        const QString zoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();

        if (!excludeZoneId.isEmpty() && zoneId == excludeZoneId) {
            continue;
        }

        const QRectF zoneRect = m_manager->extractZoneGeometry(zone);
        const bool overlapsX = (rect.x() + threshold < zoneRect.right()) && (rect.right() - threshold > zoneRect.x());
        const bool overlapsY = (rect.y() + threshold < zoneRect.bottom()) && (rect.bottom() - threshold > zoneRect.y());

        if (overlapsX && overlapsY) {
            return false;
        }
    }

    return true;
}

qreal ZoneAutoFiller::findMaxExpansion(const QString& zoneId, int direction) const
{
    const auto zoneOpt = m_manager->getValidatedZone(zoneId);
    if (!zoneOpt) {
        return 0.0;
    }

    const QRectF zoneRect = m_manager->extractZoneGeometry(*zoneOpt);
    const qreal step = EditorConstants::ExpansionStep;
    qreal maxExpansion = 0.0;

    switch (direction) {
    case 0: // Left
        for (qreal expansion = step; expansion <= zoneRect.x(); expansion += step) {
            const QRectF testRect(zoneRect.x() - expansion, zoneRect.y(), expansion, zoneRect.height());
            if (isRectangleEmpty(testRect, zoneId)) {
                maxExpansion = expansion;
            } else {
                break;
            }
        }
        break;

    case 1: // Right
        for (qreal expansion = step; expansion <= (1.0 - zoneRect.right()); expansion += step) {
            const QRectF testRect(zoneRect.right(), zoneRect.y(), expansion, zoneRect.height());
            if (isRectangleEmpty(testRect, zoneId)) {
                maxExpansion = expansion;
            } else {
                break;
            }
        }
        break;

    case 2: // Up
        for (qreal expansion = step; expansion <= zoneRect.y(); expansion += step) {
            const QRectF testRect(zoneRect.x(), zoneRect.y() - expansion, zoneRect.width(), expansion);
            if (isRectangleEmpty(testRect, zoneId)) {
                maxExpansion = expansion;
            } else {
                break;
            }
        }
        break;

    case 3: // Down
        for (qreal expansion = step; expansion <= (1.0 - zoneRect.bottom()); expansion += step) {
            const QRectF testRect(zoneRect.x(), zoneRect.bottom(), zoneRect.width(), expansion);
            if (isRectangleEmpty(testRect, zoneId)) {
                maxExpansion = expansion;
            } else {
                break;
            }
        }
        break;
    }

    return maxExpansion;
}

QVariantMap ZoneAutoFiller::findAdjacentZones(const QString& zoneId, qreal threshold) const
{
    QVariantMap result;
    QVariantList leftZones;
    QVariantList rightZones;
    QVariantList topZones;
    QVariantList bottomZones;

    const auto targetOpt = m_manager->getValidatedZone(zoneId);
    if (!targetOpt) {
        result[QStringLiteral("left")] = leftZones;
        result[QStringLiteral("right")] = rightZones;
        result[QStringLiteral("top")] = topZones;
        result[QStringLiteral("bottom")] = bottomZones;
        return result;
    }

    const QRectF targetRect = m_manager->extractZoneGeometry(*targetOpt);
    const QVariantList& zones = m_manager->zones();
    const int targetIndex = m_manager->findZoneIndex(zoneId);

    for (int i = 0; i < zones.size(); ++i) {
        if (i == targetIndex) {
            continue;
        }

        const QVariantMap zone = zones[i].toMap();
        const QString otherZoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();
        const QRectF zoneRect = m_manager->extractZoneGeometry(zone);

        const bool verticalOverlap =
            (targetRect.y() < zoneRect.bottom() - threshold) && (targetRect.bottom() > zoneRect.y() + threshold);
        const bool horizontalOverlap =
            (targetRect.x() < zoneRect.right() - threshold) && (targetRect.right() > zoneRect.x() + threshold);

        if (verticalOverlap && qAbs(zoneRect.right() - targetRect.x()) < threshold) {
            leftZones.append(otherZoneId);
        }
        if (verticalOverlap && qAbs(zoneRect.x() - targetRect.right()) < threshold) {
            rightZones.append(otherZoneId);
        }
        if (horizontalOverlap && qAbs(zoneRect.bottom() - targetRect.y()) < threshold) {
            topZones.append(otherZoneId);
        }
        if (horizontalOverlap && qAbs(zoneRect.y() - targetRect.bottom()) < threshold) {
            bottomZones.append(otherZoneId);
        }
    }

    result[QStringLiteral("left")] = leftZones;
    result[QStringLiteral("right")] = rightZones;
    result[QStringLiteral("top")] = topZones;
    result[QStringLiteral("bottom")] = bottomZones;

    return result;
}

QRectF ZoneAutoFiller::findBestEmptyRegion(qreal targetX, qreal targetY, int excludeZoneIndex) const
{
    const QVariantList& zones = m_manager->zones();

    const auto coordExists = [](const QList<qreal>& list, qreal val) {
        for (qreal v : list) {
            if (qAbs(v - val) < EditorConstants::CoordDedupeThreshold) {
                return true;
            }
        }
        return false;
    };

    QList<qreal> xCoords = {0.0, 1.0};
    QList<qreal> yCoords = {0.0, 1.0};

    QString excludeZoneId;
    if (excludeZoneIndex >= 0 && excludeZoneIndex < zones.size()) {
        excludeZoneId = zones[excludeZoneIndex].toMap()[PhosphorZones::ZoneJsonKeys::Id].toString();
    }

    for (int i = 0; i < zones.size(); ++i) {
        if (i == excludeZoneIndex) {
            continue;
        }

        const QRectF rect = m_manager->extractZoneGeometry(zones[i].toMap());

        if (!coordExists(xCoords, rect.x())) {
            xCoords.append(rect.x());
        }
        if (!coordExists(xCoords, rect.right())) {
            xCoords.append(rect.right());
        }
        if (!coordExists(yCoords, rect.y())) {
            yCoords.append(rect.y());
        }
        if (!coordExists(yCoords, rect.bottom())) {
            yCoords.append(rect.bottom());
        }
    }

    std::sort(xCoords.begin(), xCoords.end());
    std::sort(yCoords.begin(), yCoords.end());

    QRectF bestRegion;
    qreal bestArea = -1.0;

    for (int xi1 = 0; xi1 < xCoords.size(); ++xi1) {
        for (int xi2 = xi1 + 1; xi2 < xCoords.size(); ++xi2) {
            for (int yi1 = 0; yi1 < yCoords.size(); ++yi1) {
                for (int yi2 = yi1 + 1; yi2 < yCoords.size(); ++yi2) {
                    const qreal rx = xCoords[xi1];
                    const qreal ry = yCoords[yi1];
                    const qreal rw = xCoords[xi2] - rx;
                    const qreal rh = yCoords[yi2] - ry;

                    if (rw < EditorConstants::MinZoneSize || rh < EditorConstants::MinZoneSize) {
                        continue;
                    }

                    const bool containsTarget =
                        (targetX >= rx && targetX <= rx + rw && targetY >= ry && targetY <= ry + rh);
                    if (!containsTarget) {
                        continue;
                    }

                    const QRectF testRect(rx, ry, rw, rh);
                    if (!isRectangleEmpty(testRect, excludeZoneId)) {
                        continue;
                    }

                    const qreal area = rw * rh;
                    if (area > bestArea) {
                        bestArea = area;
                        bestRegion = testRect;
                    }
                }
            }
        }
    }

    return bestRegion;
}

bool ZoneAutoFiller::expandToFillSpace(const QString& zoneId, qreal mouseX, qreal mouseY)
{
    const auto zoneOpt = m_manager->getValidatedZone(zoneId);
    if (!zoneOpt) {
        qCWarning(lcMullionZone) << "Zone not found for expansion:" << zoneId;
        return false;
    }

    const bool hasMousePosition = (mouseX >= 0 && mouseX <= 1 && mouseY >= 0 && mouseY <= 1);
    if (hasMousePosition) {
        return smartFillZone(zoneId, mouseX, mouseY);
    }

    const QRectF zoneRect = m_manager->extractZoneGeometry(*zoneOpt);
    const QVariantList& zones = m_manager->zones();
    const int index = m_manager->findZoneIndex(zoneId);

    bool hasOverlap = false;
    for (int i = 0; i < zones.size(); ++i) {
        if (i == index) {
            continue;
        }
        const QRectF otherRect = m_manager->extractZoneGeometry(zones[i].toMap());
        if (zoneRect.intersects(otherRect)) {
            hasOverlap = true;
            break;
        }
    }

    if (hasOverlap) {
        return smartFillZone(zoneId, -1, -1);
    }

    bool changed = false;
    qreal x = zoneRect.x();
    qreal y = zoneRect.y();
    qreal w = zoneRect.width();
    qreal h = zoneRect.height();

    const qreal leftExpansion = findMaxExpansion(zoneId, 0);
    if (leftExpansion > EditorConstants::MinExpansionThreshold) {
        x -= leftExpansion;
        w += leftExpansion;
        changed = true;
    }

    const qreal rightExpansion = findMaxExpansion(zoneId, 1);
    if (rightExpansion > EditorConstants::MinExpansionThreshold) {
        w += rightExpansion;
        changed = true;
    }

    const qreal upExpansion = findMaxExpansion(zoneId, 2);
    if (upExpansion > EditorConstants::MinExpansionThreshold) {
        y -= upExpansion;
        h += upExpansion;
        changed = true;
    }

    const qreal downExpansion = findMaxExpansion(zoneId, 3);
    if (downExpansion > EditorConstants::MinExpansionThreshold) {
        h += downExpansion;
        changed = true;
    }

    if (changed) {
        x = qBound(0.0, x, 1.0 - EditorConstants::MinZoneSize);
        y = qBound(0.0, y, 1.0 - EditorConstants::MinZoneSize);
        w = qMin(w, 1.0 - x);
        h = qMin(h, 1.0 - y);

        applyRelativeGeometry(zoneId, x, y, w, h);
    }

    return changed;
}

bool ZoneAutoFiller::smartFillZone(const QString& zoneId, qreal mouseX, qreal mouseY)
{
    const int index = m_manager->findZoneIndex(zoneId);
    if (index < 0) {
        return false;
    }

    const auto zoneOpt = m_manager->getValidatedZone(zoneId);
    if (!zoneOpt) {
        return false;
    }

    const QRectF zoneRect = m_manager->extractZoneGeometry(*zoneOpt);
    const qreal targetX = (mouseX >= 0 && mouseX <= 1) ? mouseX : zoneRect.center().x();
    const qreal targetY = (mouseY >= 0 && mouseY <= 1) ? mouseY : zoneRect.center().y();

    const QRectF bestRegion = findBestEmptyRegion(targetX, targetY, index);
    if (!bestRegion.isValid() || bestRegion.width() < EditorConstants::MinZoneSize
        || bestRegion.height() < EditorConstants::MinZoneSize) {
        return false;
    }

    applyRelativeGeometry(zoneId, bestRegion.x(), bestRegion.y(), bestRegion.width(), bestRegion.height());
    return true;
}

QVariantMap ZoneAutoFiller::calculateFillRegion(const QString& zoneId, qreal mouseX, qreal mouseY) const
{
    const int index = m_manager->findZoneIndex(zoneId);
    if (index < 0) {
        return QVariantMap();
    }

    const QRectF bestRegion = findBestEmptyRegion(mouseX, mouseY, index);
    if (!bestRegion.isValid() || bestRegion.width() < EditorConstants::MinZoneSize
        || bestRegion.height() < EditorConstants::MinZoneSize) {
        return QVariantMap();
    }

    QVariantMap result;
    result[PhosphorZones::ZoneJsonKeys::X] = bestRegion.x();
    result[PhosphorZones::ZoneJsonKeys::Y] = bestRegion.y();
    result[PhosphorZones::ZoneJsonKeys::Width] = bestRegion.width();
    result[PhosphorZones::ZoneJsonKeys::Height] = bestRegion.height();
    return result;
}

void ZoneAutoFiller::expandAdjacentZonesToFill(const QRectF& deletedGeom, const QVariantMap& adjacentZones)
{
    const qreal threshold = EditorConstants::AdjacencyThreshold;

    const QVariantList rightZones = adjacentZones[QStringLiteral("right")].toList();
    const QVariantList leftZones = adjacentZones[QStringLiteral("left")].toList();
    const QVariantList bottomZones = adjacentZones[QStringLiteral("bottom")].toList();
    const QVariantList topZones = adjacentZones[QStringLiteral("top")].toList();

    for (const QVariant& rightZoneVar : rightZones) {
        const QString rightZoneId = rightZoneVar.toString();
        const auto zoneOpt = m_manager->getValidatedZone(rightZoneId);
        if (!zoneOpt) {
            continue;
        }
        const QRectF rightRect = m_manager->extractZoneGeometry(*zoneOpt);
        if (rightRect.y() >= deletedGeom.y() - threshold && rightRect.bottom() <= deletedGeom.bottom() + threshold) {
            const qreal expansion = rightRect.x() - deletedGeom.x();
            const QRectF testRect(deletedGeom.x(), rightRect.y(), expansion, rightRect.height());
            if (expansion > 0 && isRectangleEmpty(testRect, rightZoneId)) {
                applyRelativeGeometry(rightZoneId, deletedGeom.x(), rightRect.y(), rightRect.width() + expansion,
                                      rightRect.height());
            }
        }
    }

    for (const QVariant& leftZoneVar : leftZones) {
        const QString leftZoneId = leftZoneVar.toString();
        const auto zoneOpt = m_manager->getValidatedZone(leftZoneId);
        if (!zoneOpt) {
            continue;
        }
        const QRectF leftRect = m_manager->extractZoneGeometry(*zoneOpt);
        if (leftRect.y() >= deletedGeom.y() - threshold && leftRect.bottom() <= deletedGeom.bottom() + threshold) {
            const qreal newRight = deletedGeom.right();
            const qreal expansion = newRight - leftRect.right();
            const QRectF testRect(leftRect.right(), leftRect.y(), expansion, leftRect.height());
            if (expansion > 0 && isRectangleEmpty(testRect, leftZoneId)) {
                applyRelativeGeometry(leftZoneId, leftRect.x(), leftRect.y(), leftRect.width() + expansion,
                                      leftRect.height());
            }
        }
    }

    for (const QVariant& bottomZoneVar : bottomZones) {
        const QString bottomZoneId = bottomZoneVar.toString();
        const auto zoneOpt = m_manager->getValidatedZone(bottomZoneId);
        if (!zoneOpt) {
            continue;
        }
        const QRectF bottomRect = m_manager->extractZoneGeometry(*zoneOpt);
        if (bottomRect.x() >= deletedGeom.x() - threshold && bottomRect.right() <= deletedGeom.right() + threshold) {
            const qreal expansion = bottomRect.y() - deletedGeom.y();
            const QRectF testRect(bottomRect.x(), deletedGeom.y(), bottomRect.width(), expansion);
            if (expansion > 0 && isRectangleEmpty(testRect, bottomZoneId)) {
                applyRelativeGeometry(bottomZoneId, bottomRect.x(), deletedGeom.y(), bottomRect.width(),
                                      bottomRect.height() + expansion);
            }
        }
    }

    for (const QVariant& topZoneVar : topZones) {
        const QString topZoneId = topZoneVar.toString();
        const auto zoneOpt = m_manager->getValidatedZone(topZoneId);
        if (!zoneOpt) {
            continue;
        }
        const QRectF topRect = m_manager->extractZoneGeometry(*zoneOpt);
        if (topRect.x() >= deletedGeom.x() - threshold && topRect.right() <= deletedGeom.right() + threshold) {
            const qreal newBottom = deletedGeom.bottom();
            const qreal expansion = newBottom - topRect.bottom();
            const QRectF testRect(topRect.x(), topRect.bottom(), topRect.width(), expansion);
            if (expansion > 0 && isRectangleEmpty(testRect, topZoneId)) {
                applyRelativeGeometry(topZoneId, topRect.x(), topRect.y(), topRect.width(),
                                      topRect.height() + expansion);
            }
        }
    }
}

void ZoneAutoFiller::deleteZoneWithFill(const QString& zoneId, bool autoFill)
{
    const auto zoneOpt = m_manager->getValidatedZone(zoneId);
    if (!zoneOpt) {
        qCWarning(lcMullionZone) << "Zone not found for deletion:" << zoneId;
        return;
    }

    const QRectF deletedGeom = m_manager->extractZoneGeometry(*zoneOpt);
    QVariantMap adjacentZones;

    if (autoFill) {
        adjacentZones = findAdjacentZones(zoneId);
    }

    m_manager->deleteZone(zoneId);

    if (autoFill) {
        expandAdjacentZonesToFill(deletedGeom, adjacentZones);
    }
}

} // namespace Mullion
