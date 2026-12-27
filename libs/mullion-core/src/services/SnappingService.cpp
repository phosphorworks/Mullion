// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/SnappingService.h>

#include "../Logging.h"

#include <MullionCore/EditorConstants.h>

#include <PhosphorZones/ZoneJsonKeys.h>

#include <QtMath>

#include <cmath>

namespace Mullion {

SnappingService::SnappingService(QObject* parent)
    : QObject(parent)
    , m_snapIntervalX(EditorSettingDefaults::SnapIntervalX)
    , m_snapIntervalY(EditorSettingDefaults::SnapIntervalY)
    , m_edgeThreshold(EditorConstants::EdgeThreshold)
{
}

void SnappingService::setGridSnappingEnabled(bool enabled)
{
    if (m_gridSnappingEnabled != enabled) {
        m_gridSnappingEnabled = enabled;
        Q_EMIT gridSnappingEnabledChanged();
    }
}

void SnappingService::setEdgeSnappingEnabled(bool enabled)
{
    if (m_edgeSnappingEnabled != enabled) {
        m_edgeSnappingEnabled = enabled;
        Q_EMIT edgeSnappingEnabledChanged();
    }
}

void SnappingService::setSnapIntervalX(qreal interval)
{
    if (!qIsFinite(interval)) {
        return;
    }
    interval = qBound(EditorSettingDefaults::SnapIntervalMin, interval, EditorSettingDefaults::SnapIntervalMax);
    if (!qFuzzyCompare(m_snapIntervalX, interval)) {
        m_snapIntervalX = interval;
        Q_EMIT snapIntervalXChanged();
    }
}

void SnappingService::setSnapIntervalY(qreal interval)
{
    if (!qIsFinite(interval)) {
        return;
    }
    interval = qBound(EditorSettingDefaults::SnapIntervalMin, interval, EditorSettingDefaults::SnapIntervalMax);
    if (!qFuzzyCompare(m_snapIntervalY, interval)) {
        m_snapIntervalY = interval;
        Q_EMIT snapIntervalYChanged();
    }
}

bool SnappingService::validateGeometry(qreal x, qreal y, qreal width, qreal height) const
{
    if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(width) || !qIsFinite(height)) {
        qCDebug(lcMullionSnapping) << "Geometry validation: rejected non-finite";
        return false;
    }
    if (width <= 0 || height <= 0) {
        qCDebug(lcMullionSnapping) << "Geometry validation: rejected non-positive dimensions";
        return false;
    }
    constexpr qreal tolerance = EditorConstants::GeometryBoundsTolerance;
    if (x < -tolerance || y < -tolerance || x + width > 1.0 + tolerance || y + height > 1.0 + tolerance) {
        qCDebug(lcMullionSnapping) << "Geometry validation: rejected out-of-bounds";
        return false;
    }
    return true;
}

qreal SnappingService::snapValueToGrid(qreal value, qreal interval) const
{
    qreal snapped = qRound(value / interval) * interval;
    snapped = qBound(0.0, snapped, 1.0);

    if (qFuzzyCompare(1.0 + snapped, 2.0)) {
        const qreal prevGridPoint = qFloor(value / interval) * interval;
        return qBound(0.0, prevGridPoint, 1.0 - interval);
    }
    if (qFuzzyCompare(1.0 + snapped, 1.0)) {
        const qreal nextGridPoint = qCeil(value / interval) * interval;
        return qBound(interval, nextGridPoint, 1.0);
    }

    return snapped;
}

SnappingService::EdgeLists SnappingService::collectZoneEdges(const QVariantList& allZones,
                                                             const QString& excludeZoneId) const
{
    using namespace PhosphorZones::ZoneJsonKeys;

    EdgeLists edges;
    edges.vertical = {0.0, 1.0};
    edges.horizontal = {0.0, 1.0};

    for (const QVariant& zoneVar : allZones) {
        const QVariantMap zone = zoneVar.toMap();
        if (zone[Id].toString() == excludeZoneId) {
            continue;
        }

        const qreal zx = zone[X].toDouble();
        const qreal zy = zone[Y].toDouble();
        const qreal zw = zone[Width].toDouble();
        const qreal zh = zone[Height].toDouble();

        edges.vertical << zx << (zx + zw);
        edges.horizontal << zy << (zy + zh);
    }

    return edges;
}

QVariantMap SnappingService::snapGeometry(qreal x, qreal y, qreal width, qreal height, const QVariantList& allZones,
                                          const QString& excludeZoneId)
{
    using namespace PhosphorZones::ZoneJsonKeys;

    if (!validateGeometry(x, y, width, height)) {
        QVariantMap result;
        result[X] = x;
        result[Y] = y;
        result[Width] = width;
        result[Height] = height;
        return result;
    }

    QRectF rect(x, y, width, height);
    const qreal originalWidth = width;
    const qreal originalHeight = height;

    bool leftSnapped = false;
    bool rightSnapped = false;
    bool topSnapped = false;
    bool bottomSnapped = false;

    if (m_edgeSnappingEnabled) {
        const EdgeLists edges = collectZoneEdges(allZones, excludeZoneId);

        qreal left = rect.left();
        qreal top = rect.top();
        const qreal right = rect.right();
        const qreal bottom = rect.bottom();

        qreal closestLeft = left;
        qreal closestRight = right;
        qreal closestTop = top;
        qreal closestBottom = bottom;
        qreal minLeftDist = m_edgeThreshold;
        qreal minRightDist = m_edgeThreshold;
        qreal minTopDist = m_edgeThreshold;
        qreal minBottomDist = m_edgeThreshold;

        for (qreal edge : edges.vertical) {
            const qreal leftDist = qAbs(left - edge);
            if (leftDist < minLeftDist) {
                minLeftDist = leftDist;
                closestLeft = edge;
            }
            const qreal rightDist = qAbs(right - edge);
            if (rightDist < minRightDist) {
                minRightDist = rightDist;
                closestRight = edge;
            }
        }

        for (qreal edge : edges.horizontal) {
            const qreal topDist = qAbs(top - edge);
            if (topDist < minTopDist) {
                minTopDist = topDist;
                closestTop = edge;
            }
            const qreal bottomDist = qAbs(bottom - edge);
            if (bottomDist < minBottomDist) {
                minBottomDist = bottomDist;
                closestBottom = edge;
            }
        }

        if (minLeftDist < m_edgeThreshold && minLeftDist <= minRightDist) {
            left = closestLeft;
            leftSnapped = true;
        } else if (minRightDist < m_edgeThreshold) {
            left = closestRight - originalWidth;
            rightSnapped = true;
        }

        if (minTopDist < m_edgeThreshold && minTopDist <= minBottomDist) {
            top = closestTop;
            topSnapped = true;
        } else if (minBottomDist < m_edgeThreshold) {
            top = closestBottom - originalHeight;
            bottomSnapped = true;
        }

        rect = QRectF(left, top, originalWidth, originalHeight);
    }

    if (m_gridSnappingEnabled) {
        qreal left = rect.left();
        qreal top = rect.top();

        if (!leftSnapped && !rightSnapped) {
            left = snapValueToGrid(left, m_snapIntervalX);
        }
        if (!topSnapped && !bottomSnapped) {
            top = snapValueToGrid(top, m_snapIntervalY);
        }

        qreal maxLeft = 1.0 - originalWidth;
        qreal maxTop = 1.0 - originalHeight;

        if (m_snapIntervalX > 0) {
            qreal gridAlignedMaxLeft = std::floor(maxLeft / m_snapIntervalX) * m_snapIntervalX;
            if (std::abs(maxLeft - gridAlignedMaxLeft - m_snapIntervalX) < 1e-9) {
                gridAlignedMaxLeft += m_snapIntervalX;
            }
            maxLeft = gridAlignedMaxLeft;
        }
        if (m_snapIntervalY > 0) {
            qreal gridAlignedMaxTop = std::floor(maxTop / m_snapIntervalY) * m_snapIntervalY;
            if (std::abs(maxTop - gridAlignedMaxTop - m_snapIntervalY) < 1e-9) {
                gridAlignedMaxTop += m_snapIntervalY;
            }
            maxTop = gridAlignedMaxTop;
        }

        left = qBound(0.0, left, (leftSnapped || rightSnapped) ? (1.0 - originalWidth) : maxLeft);
        top = qBound(0.0, top, (topSnapped || bottomSnapped) ? (1.0 - originalHeight) : maxTop);

        rect = QRectF(left, top, originalWidth, originalHeight);
    }

    const qreal finalX = qBound(0.0, rect.x(), 1.0 - originalWidth + 1e-9);
    const qreal finalY = qBound(0.0, rect.y(), 1.0 - originalHeight + 1e-9);

    QVariantMap result;
    result[X] = finalX;
    result[Y] = finalY;
    result[Width] = originalWidth;
    result[Height] = originalHeight;
    return result;
}

QVariantMap SnappingService::snapGeometrySelective(qreal x, qreal y, qreal width, qreal height,
                                                   const QVariantList& allZones, const QString& excludeZoneId,
                                                   bool snapLeft, bool snapRight, bool snapTop, bool snapBottom)
{
    using namespace PhosphorZones::ZoneJsonKeys;

    if (!validateGeometry(x, y, width, height)) {
        QVariantMap result;
        result[X] = x;
        result[Y] = y;
        result[Width] = width;
        result[Height] = height;
        return result;
    }

    QRectF rect(x, y, width, height);

    bool leftEdgeSnapped = false;
    bool rightEdgeSnapped = false;
    bool topEdgeSnapped = false;
    bool bottomEdgeSnapped = false;

    if (m_edgeSnappingEnabled) {
        rect = snapToEdgesSelectiveWithTracking(rect, allZones, excludeZoneId, snapLeft, snapRight, snapTop, snapBottom,
                                                leftEdgeSnapped, rightEdgeSnapped, topEdgeSnapped, bottomEdgeSnapped);
    }

    if (m_gridSnappingEnabled) {
        rect = snapToGridSelective(rect, !leftEdgeSnapped && snapLeft, !rightEdgeSnapped && snapRight,
                                   !topEdgeSnapped && snapTop, !bottomEdgeSnapped && snapBottom);
    }

    QVariantMap result;
    result[X] = rect.x();
    result[Y] = rect.y();
    result[Width] = rect.width();
    result[Height] = rect.height();
    return result;
}

QRectF SnappingService::snapToEdgesSelectiveWithTracking(const QRectF& rect, const QVariantList& allZones,
                                                         const QString& excludeZoneId, bool snapLeft, bool snapRight,
                                                         bool snapTop, bool snapBottom, bool& leftSnapped,
                                                         bool& rightSnapped, bool& topSnapped, bool& bottomSnapped)
{
    leftSnapped = false;
    rightSnapped = false;
    topSnapped = false;
    bottomSnapped = false;

    const EdgeLists edges = collectZoneEdges(allZones, excludeZoneId);

    qreal left = rect.left();
    qreal top = rect.top();
    qreal right = rect.right();
    qreal bottom = rect.bottom();

    qreal closestLeft = left;
    qreal closestRight = right;
    qreal closestTop = top;
    qreal closestBottom = bottom;
    qreal minLeftDist = m_edgeThreshold;
    qreal minRightDist = m_edgeThreshold;
    qreal minTopDist = m_edgeThreshold;
    qreal minBottomDist = m_edgeThreshold;

    if (snapLeft || snapRight) {
        for (qreal edge : edges.vertical) {
            if (snapLeft) {
                const qreal leftDist = qAbs(left - edge);
                if (leftDist < minLeftDist) {
                    minLeftDist = leftDist;
                    closestLeft = edge;
                }
            }
            if (snapRight) {
                const qreal rightDist = qAbs(right - edge);
                if (rightDist < minRightDist) {
                    minRightDist = rightDist;
                    closestRight = edge;
                }
            }
        }
    }

    if (snapTop || snapBottom) {
        for (qreal edge : edges.horizontal) {
            if (snapTop) {
                const qreal topDist = qAbs(top - edge);
                if (topDist < minTopDist) {
                    minTopDist = topDist;
                    closestTop = edge;
                }
            }
            if (snapBottom) {
                const qreal bottomDist = qAbs(bottom - edge);
                if (bottomDist < minBottomDist) {
                    minBottomDist = bottomDist;
                    closestBottom = edge;
                }
            }
        }
    }

    if (snapLeft && minLeftDist < m_edgeThreshold) {
        left = closestLeft;
        leftSnapped = true;
    }
    if (snapRight && minRightDist < m_edgeThreshold) {
        right = closestRight;
        rightSnapped = true;
    }
    if (snapTop && minTopDist < m_edgeThreshold) {
        top = closestTop;
        topSnapped = true;
    }
    if (snapBottom && minBottomDist < m_edgeThreshold) {
        bottom = closestBottom;
        bottomSnapped = true;
    }

    constexpr qreal minSize = EditorConstants::MinZoneSize;
    qreal width = right - left;
    qreal height = bottom - top;

    if (width < minSize) {
        if (rightSnapped && !leftSnapped) {
            left = qMax(0.0, right - minSize);
        } else {
            right = qMin(1.0, left + minSize);
        }
        width = right - left;
    }
    if (height < minSize) {
        if (bottomSnapped && !topSnapped) {
            top = qMax(0.0, bottom - minSize);
        } else {
            bottom = qMin(1.0, top + minSize);
        }
        height = bottom - top;
    }

    return QRectF(left, top, width, height);
}

QRectF SnappingService::snapToGridSelective(const QRectF& rect, bool snapLeft, bool snapRight, bool snapTop,
                                            bool snapBottom)
{
    if (rect.width() <= 0 || rect.height() <= 0 || !qIsFinite(rect.left()) || !qIsFinite(rect.top())
        || !qIsFinite(rect.width()) || !qIsFinite(rect.height())) {
        return rect;
    }

    if (!snapLeft && !snapRight && !snapTop && !snapBottom) {
        return rect;
    }

    qreal left = rect.left();
    qreal top = rect.top();
    qreal right = rect.right();
    qreal bottom = rect.bottom();

    if (snapLeft) {
        left = snapValueToGrid(left, m_snapIntervalX);
    }
    if (snapTop) {
        top = snapValueToGrid(top, m_snapIntervalY);
    }
    if (snapRight) {
        right = snapValueToGrid(right, m_snapIntervalX);
    }
    if (snapBottom) {
        bottom = snapValueToGrid(bottom, m_snapIntervalY);
    }

    constexpr qreal minSize = EditorConstants::MinZoneSize;

    if (right - left < minSize) {
        if (snapRight && !snapLeft) {
            right = qMin(1.0, left + minSize);
        } else if (snapLeft && !snapRight) {
            left = qMax(0.0, right - minSize);
        } else {
            right = qMin(1.0, left + minSize);
            if (right - left < minSize) {
                left = qMax(0.0, right - minSize);
            }
        }
    }
    if (bottom - top < minSize) {
        if (snapBottom && !snapTop) {
            bottom = qMin(1.0, top + minSize);
        } else if (snapTop && !snapBottom) {
            top = qMax(0.0, bottom - minSize);
        } else {
            bottom = qMin(1.0, top + minSize);
            if (bottom - top < minSize) {
                top = qMax(0.0, bottom - minSize);
            }
        }
    }

    qreal width = right - left;
    qreal height = bottom - top;

    if (left + width > 1.0) {
        width = 1.0 - left;
    }
    if (top + height > 1.0) {
        height = 1.0 - top;
    }

    if (width < minSize || height < minSize || !qIsFinite(left) || !qIsFinite(top) || !qIsFinite(width)
        || !qIsFinite(height)) {
        qCDebug(lcMullionSnapping) << "Snapping produced invalid result, using original rect";
        return rect;
    }

    return QRectF(left, top, width, height);
}

} // namespace Mullion
