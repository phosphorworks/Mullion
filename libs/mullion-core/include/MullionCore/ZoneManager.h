// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QObject>
#include <QRectF>
#include <QSet>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <memory>
#include <optional>

namespace Mullion {

class ZoneAutoFiller;

/// A zone's geometry as an undo snapshot.
struct MULLIONCORE_EXPORT ZoneGeometrySnapshot
{
    QString zoneId;
    QRectF relative;
    QRectF fixed; ///< Invalid for a relative zone.
};

/// Manages zone CRUD operations, z-ordering, divider resizing, and auto-fill.
class MULLIONCORE_EXPORT ZoneManager : public QObject
{
    Q_OBJECT

public:
    explicit ZoneManager(QObject* parent = nullptr);
    ~ZoneManager() override;

    // Zone CRUD operations
    QString addZone(qreal x, qreal y, qreal width, qreal height);
    void updateZoneGeometry(const QString& zoneId, qreal x, qreal y, qreal width, qreal height);
    void updateZoneGeometryDirect(const QString& zoneId, qreal x, qreal y, qreal width, qreal height);
    void updateZoneName(const QString& zoneId, const QString& name);
    void updateZoneNumber(const QString& zoneId, int number);
    void updateZoneColor(const QString& zoneId, const QString& colorType, const QString& color);
    void updateZoneAppearance(const QString& zoneId, const QString& propertyName, const QVariant& value);
    void deleteZone(const QString& zoneId);
    QString duplicateZone(const QString& zoneId);
    QString splitZone(const QString& zoneId, bool horizontal);

    // Divider operations
    QVariantList getZonesSharingEdge(const QString& zoneId, qreal edgeX, qreal edgeY, qreal threshold = 0.01);
    bool resizeZonesAtDivider(const QString& zoneId1, const QString& zoneId2, qreal newDividerX, qreal newDividerY,
                              bool isVertical);
    QVector<ZoneGeometrySnapshot> collectGeometriesAtDivider(const QString& zoneId1, const QString& zoneId2,
                                                             bool isVertical);

    [[nodiscard]] ZoneGeometrySnapshot geometrySnapshot(const QString& zoneId) const;
    void restoreGeometrySnapshot(const ZoneGeometrySnapshot& snapshot, bool markModified = true);

    // Auto-fill operations
    QVariantMap findAdjacentZones(const QString& zoneId, qreal threshold = 0.02);
    bool expandToFillSpace(const QString& zoneId, qreal mouseX = -1, qreal mouseY = -1);
    QVariantMap calculateFillRegion(const QString& zoneId, qreal mouseX, qreal mouseY);
    void deleteZoneWithFill(const QString& zoneId, bool autoFill = true);

    // Geometry extraction helpers
    [[nodiscard]] QRectF extractZoneGeometry(const QVariantMap& zone) const;
    [[nodiscard]] QRectF extractFixedGeometry(const QVariantMap& zone) const;
    [[nodiscard]] static bool isFixedMode(const QVariantMap& zone);
    [[nodiscard]] std::optional<QVariantMap> getValidatedZone(const QString& zoneId) const;

    // Z-order operations
    void bringToFront(const QString& zoneId);
    void sendToBack(const QString& zoneId);
    void bringForward(const QString& zoneId);
    void sendBackward(const QString& zoneId);

    // Bulk operations
    void clearAllZones();
    void setZones(const QVariantList& zones);
    [[nodiscard]] QVariantList zones() const;

    // Batch update support
    void beginBatchUpdate();
    void endBatchUpdate();

    // Default colors
    Q_INVOKABLE void setDefaultColors(const QString& highlightColor, const QString& inactiveColor,
                                      const QString& borderColor);

    // Screen reference for fixed geometry relative fallback computation
    void setReferenceScreenSize(const QSize& size)
    {
        m_referenceScreenSize = size;
    }
    [[nodiscard]] QSize referenceScreenSize() const
    {
        return m_referenceScreenSize;
    }

    [[nodiscard]] QSizeF effectiveScreenSizeF() const;
    void syncFixedFromRelative(QVariantMap& zone) const;
    void resyncFixedZones();
    void syncRelativeFromFixed(QVariantMap& zone) const;

    [[nodiscard]] int findZoneIndex(const QString& zoneId) const;
    [[nodiscard]] int zoneCount() const
    {
        return m_zones.size();
    }

    QString addZoneFromMap(const QVariantMap& zoneData, bool allowIdReuse = false, int insertIndex = -1);
    Q_INVOKABLE QVariantMap getZoneById(const QString& zoneId) const;
    void setZoneData(const QString& zoneId, const QVariantMap& zoneData);
    void restoreZones(const QVariantList& zones);

Q_SIGNALS:
    void zoneGeometryChanged(const QString& zoneId);
    void zoneNameChanged(const QString& zoneId);
    void zoneNumberChanged(const QString& zoneId);
    void zoneColorChanged(const QString& zoneId);
    void zoneAdded(const QString& zoneId);
    void zoneRemoved(const QString& zoneId);
    void zonesChanged();
    void zonesModified();

private:
    friend class ZoneAutoFiller;

    QVariantMap createZone(const QString& name, int number, qreal x, qreal y, qreal width, qreal height);
    [[nodiscard]] int nextAvailableZoneNumber() const;

    struct ValidatedGeometry
    {
        qreal x = 0.0;
        qreal y = 0.0;
        qreal width = 0.0;
        qreal height = 0.0;
        bool isValid = false;
    };

    struct ValidatedFixedGeometry
    {
        qreal x = 0.0;
        qreal y = 0.0;
        qreal width = 0.0;
        qreal height = 0.0;
        bool isValid = false;
    };

    [[nodiscard]] ValidatedGeometry validateAndClampGeometry(qreal x, qreal y, qreal width, qreal height) const;
    [[nodiscard]] ValidatedFixedGeometry validateAndClampFixedGeometry(qreal x, qreal y, qreal width,
                                                                       qreal height) const;
    bool applyGeometryToZoneMap(QVariantMap& zone, qreal x, qreal y, qreal width, qreal height) const;

    enum class SignalType {
        ZoneAdded,
        ZoneRemoved,
        GeometryChanged,
        NameChanged,
        NumberChanged,
        ColorChanged,
        ZOrderChanged
    };

    void emitZoneSignal(SignalType type, const QString& zoneId, bool includeModified = true);
    void updateAllZOrderValues();
    void emitDeferredSignals();

    QVariantList m_zones;
    QSize m_referenceScreenSize{1920, 1080};

    QString m_defaultHighlightColor;
    QString m_defaultInactiveColor;
    QString m_defaultBorderColor;

    std::unique_ptr<ZoneAutoFiller> m_autoFiller;

    int m_batchUpdateDepth = 0;
    bool m_pendingZonesChanged = false;
    bool m_pendingZonesModified = false;
    QSet<QString> m_pendingColorChanges;
    QSet<QString> m_pendingGeometryChanges;
    QSet<QString> m_pendingNameChanges;
    QSet<QString> m_pendingNumberChanges;
    QSet<QString> m_pendingZoneAdded;
    QSet<QString> m_pendingZoneRemoved;
};

} // namespace Mullion
