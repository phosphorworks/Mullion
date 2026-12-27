// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QObject>
#include <QRectF>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace Mullion {

class ZoneManager;

/// Handles auto-fill and space-finding operations for zones.
class MULLIONCORE_EXPORT ZoneAutoFiller : public QObject
{
    Q_OBJECT

public:
    explicit ZoneAutoFiller(ZoneManager* manager, QObject* parent = nullptr);

    [[nodiscard]] QVariantMap findAdjacentZones(const QString& zoneId, qreal threshold = 0.02) const;
    bool expandToFillSpace(const QString& zoneId, qreal mouseX = -1, qreal mouseY = -1);
    [[nodiscard]] QVariantMap calculateFillRegion(const QString& zoneId, qreal mouseX, qreal mouseY) const;
    void deleteZoneWithFill(const QString& zoneId, bool autoFill = true);
    [[nodiscard]] bool isRectangleEmpty(const QRectF& rect, const QString& excludeZoneId = QString()) const;
    [[nodiscard]] qreal findMaxExpansion(const QString& zoneId, int direction) const;

private:
    void applyRelativeGeometry(const QString& zoneId, qreal rx, qreal ry, qreal rw, qreal rh);
    bool smartFillZone(const QString& zoneId, qreal mouseX = -1, qreal mouseY = -1);
    [[nodiscard]] QRectF findBestEmptyRegion(qreal targetX, qreal targetY, int excludeZoneIndex) const;
    void expandAdjacentZonesToFill(const QRectF& deletedGeom, const QVariantMap& adjacentZones);

    ZoneManager* m_manager;
};

} // namespace Mullion
