// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "EditorConstants.h"
#include "mullioncore_export.h"

#include <QList>
#include <QObject>
#include <QRectF>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace Mullion {

/// Service for snapping zone geometry to grid and edges.
class MULLIONCORE_EXPORT SnappingService : public QObject
{
    Q_OBJECT

public:
    explicit SnappingService(QObject* parent = nullptr);
    ~SnappingService() override = default;

    [[nodiscard]] bool gridSnappingEnabled() const
    {
        return m_gridSnappingEnabled;
    }
    void setGridSnappingEnabled(bool enabled);

    [[nodiscard]] bool edgeSnappingEnabled() const
    {
        return m_edgeSnappingEnabled;
    }
    void setEdgeSnappingEnabled(bool enabled);

    [[nodiscard]] qreal snapIntervalX() const
    {
        return m_snapIntervalX;
    }
    void setSnapIntervalX(qreal interval);

    [[nodiscard]] qreal snapIntervalY() const
    {
        return m_snapIntervalY;
    }
    void setSnapIntervalY(qreal interval);

    Q_INVOKABLE QVariantMap snapGeometry(qreal x, qreal y, qreal width, qreal height, const QVariantList& allZones,
                                         const QString& excludeZoneId = QString());

    Q_INVOKABLE QVariantMap snapGeometrySelective(qreal x, qreal y, qreal width, qreal height,
                                                  const QVariantList& allZones, const QString& excludeZoneId,
                                                  bool snapLeft, bool snapRight, bool snapTop, bool snapBottom);

Q_SIGNALS:
    void gridSnappingEnabledChanged();
    void edgeSnappingEnabledChanged();
    void snapIntervalXChanged();
    void snapIntervalYChanged();

private:
    [[nodiscard]] qreal snapValueToGrid(qreal value, qreal interval) const;
    [[nodiscard]] QRectF snapToGridSelective(const QRectF& rect, bool snapLeft, bool snapRight, bool snapTop,
                                             bool snapBottom);
    [[nodiscard]] QRectF snapToEdgesSelectiveWithTracking(const QRectF& rect, const QVariantList& allZones,
                                                          const QString& excludeZoneId, bool snapLeft, bool snapRight,
                                                          bool snapTop, bool snapBottom, bool& leftSnapped,
                                                          bool& rightSnapped, bool& topSnapped, bool& bottomSnapped);
    [[nodiscard]] bool validateGeometry(qreal x, qreal y, qreal width, qreal height) const;

    struct EdgeLists
    {
        QList<qreal> vertical;
        QList<qreal> horizontal;
    };

    [[nodiscard]] EdgeLists collectZoneEdges(const QVariantList& allZones, const QString& excludeZoneId) const;

    bool m_gridSnappingEnabled = EditorSettingDefaults::GridSnappingEnabled;
    bool m_edgeSnappingEnabled = EditorSettingDefaults::EdgeSnappingEnabled;
    qreal m_snapIntervalX = EditorSettingDefaults::SnapIntervalX;
    qreal m_snapIntervalY = EditorSettingDefaults::SnapIntervalY;
    qreal m_edgeThreshold = EditorConstants::EdgeThreshold;
};

} // namespace Mullion
