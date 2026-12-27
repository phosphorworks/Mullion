// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/ZoneManager.h>

#include "../Logging.h"
#include "../helpers/VariantParsing.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/ZoneAutoFiller.h>

#include <PhosphorZones/Zone.h>
#include <PhosphorZones/ZoneDefaults.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QLatin1String>
#include <QSet>
#include <QUuid>
#include <QtMath>

#include <utility>

namespace Mullion {

QRectF ZoneManager::extractZoneGeometry(const QVariantMap& zone) const
{
    return QRectF(zone[PhosphorZones::ZoneJsonKeys::X].toDouble(), zone[PhosphorZones::ZoneJsonKeys::Y].toDouble(),
                  zone[PhosphorZones::ZoneJsonKeys::Width].toDouble(),
                  zone[PhosphorZones::ZoneJsonKeys::Height].toDouble());
}

QRectF ZoneManager::extractFixedGeometry(const QVariantMap& zone) const
{
    return QRectF(zone.value(PhosphorZones::ZoneJsonKeys::FixedX, 0.0).toDouble(),
                  zone.value(PhosphorZones::ZoneJsonKeys::FixedY, 0.0).toDouble(),
                  zone.value(PhosphorZones::ZoneJsonKeys::FixedWidth, 0.0).toDouble(),
                  zone.value(PhosphorZones::ZoneJsonKeys::FixedHeight, 0.0).toDouble());
}

bool ZoneManager::isFixedMode(const QVariantMap& zone)
{
    return zone.value(PhosphorZones::ZoneJsonKeys::GeometryMode, 0).toInt()
        == static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed);
}

QSizeF ZoneManager::effectiveScreenSizeF() const
{
    return QSizeF(qMax(1.0, static_cast<qreal>(m_referenceScreenSize.width())),
                  qMax(1.0, static_cast<qreal>(m_referenceScreenSize.height())));
}

std::optional<QVariantMap> ZoneManager::getValidatedZone(const QString& zoneId) const
{
    if (zoneId.isEmpty()) {
        return std::nullopt;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        return std::nullopt;
    }

    return m_zones[index].toMap();
}

ZoneManager::ValidatedGeometry ZoneManager::validateAndClampGeometry(qreal x, qreal y, qreal width, qreal height) const
{
    ValidatedGeometry result;

    if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(width) || !qIsFinite(height)) {
        result.isValid = false;
        return result;
    }
    if (x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0 || width <= 0.0 || width > 1.0 || height <= 0.0 || height > 1.0) {
        result.isValid = false;
        return result;
    }

    result.width = qMax(EditorConstants::MinZoneSize, width);
    result.height = qMax(EditorConstants::MinZoneSize, height);

    result.x = qBound(0.0, x, 1.0 - result.width);
    result.y = qBound(0.0, y, 1.0 - result.height);
    result.isValid = true;

    return result;
}

ZoneManager::ValidatedFixedGeometry ZoneManager::validateAndClampFixedGeometry(qreal x, qreal y, qreal width,
                                                                               qreal height) const
{
    ValidatedFixedGeometry result;

    if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(width) || !qIsFinite(height)) {
        result.isValid = false;
        return result;
    }

    result.width = qMax(static_cast<qreal>(EditorConstants::MinFixedZoneSize), width);
    result.height = qMax(static_cast<qreal>(EditorConstants::MinFixedZoneSize), height);
    result.x = qMax(0.0, x);
    result.y = qMax(0.0, y);
    result.isValid = true;

    return result;
}

void ZoneManager::syncFixedFromRelative(QVariantMap& zone) const
{
    const QSizeF ss = effectiveScreenSizeF();
    zone[PhosphorZones::ZoneJsonKeys::FixedX] = zone[PhosphorZones::ZoneJsonKeys::X].toDouble() * ss.width();
    zone[PhosphorZones::ZoneJsonKeys::FixedY] = zone[PhosphorZones::ZoneJsonKeys::Y].toDouble() * ss.height();
    zone[PhosphorZones::ZoneJsonKeys::FixedWidth] = zone[PhosphorZones::ZoneJsonKeys::Width].toDouble() * ss.width();
    zone[PhosphorZones::ZoneJsonKeys::FixedHeight] = zone[PhosphorZones::ZoneJsonKeys::Height].toDouble() * ss.height();
}

void ZoneManager::syncRelativeFromFixed(QVariantMap& zone) const
{
    const QSizeF ss = effectiveScreenSizeF();
    zone[PhosphorZones::ZoneJsonKeys::X] = zone[PhosphorZones::ZoneJsonKeys::FixedX].toDouble() / ss.width();
    zone[PhosphorZones::ZoneJsonKeys::Y] = zone[PhosphorZones::ZoneJsonKeys::FixedY].toDouble() / ss.height();
    zone[PhosphorZones::ZoneJsonKeys::Width] = zone[PhosphorZones::ZoneJsonKeys::FixedWidth].toDouble() / ss.width();
    zone[PhosphorZones::ZoneJsonKeys::Height] = zone[PhosphorZones::ZoneJsonKeys::FixedHeight].toDouble() / ss.height();
}

void ZoneManager::resyncFixedZones()
{
    beginBatchUpdate();
    for (QVariant& zoneVar : m_zones) {
        QVariantMap zone = zoneVar.toMap();
        if (!isFixedMode(zone) || !zone.contains(PhosphorZones::ZoneJsonKeys::FixedX)) {
            continue;
        }
        syncRelativeFromFixed(zone);
        const QString zoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();
        zoneVar = zone;
        emitZoneSignal(SignalType::GeometryChanged, zoneId, /*includeModified*/ false);
    }
    endBatchUpdate();
}

ZoneGeometrySnapshot ZoneManager::geometrySnapshot(const QString& zoneId) const
{
    ZoneGeometrySnapshot snapshot;
    const int index = findZoneIndex(zoneId);
    if (index < 0) {
        return snapshot;
    }
    const QVariantMap zone = m_zones[index].toMap();
    snapshot.zoneId = zoneId;
    snapshot.relative = extractZoneGeometry(zone);
    if (isFixedMode(zone) && zone.contains(PhosphorZones::ZoneJsonKeys::FixedX)) {
        snapshot.fixed = extractFixedGeometry(zone);
    }
    return snapshot;
}

void ZoneManager::restoreGeometrySnapshot(const ZoneGeometrySnapshot& snapshot, bool markModified)
{
    const int index = findZoneIndex(snapshot.zoneId);
    if (snapshot.zoneId.isEmpty() || index < 0) {
        return;
    }
    QVariantMap zone = m_zones[index].toMap();
    if (snapshot.fixed.isValid() && isFixedMode(zone)) {
        zone[PhosphorZones::ZoneJsonKeys::FixedX] = snapshot.fixed.x();
        zone[PhosphorZones::ZoneJsonKeys::FixedY] = snapshot.fixed.y();
        zone[PhosphorZones::ZoneJsonKeys::FixedWidth] = snapshot.fixed.width();
        zone[PhosphorZones::ZoneJsonKeys::FixedHeight] = snapshot.fixed.height();
        syncRelativeFromFixed(zone);
    } else {
        zone[PhosphorZones::ZoneJsonKeys::X] = snapshot.relative.x();
        zone[PhosphorZones::ZoneJsonKeys::Y] = snapshot.relative.y();
        zone[PhosphorZones::ZoneJsonKeys::Width] = snapshot.relative.width();
        zone[PhosphorZones::ZoneJsonKeys::Height] = snapshot.relative.height();
    }
    m_zones[index] = zone;
    emitZoneSignal(SignalType::GeometryChanged, snapshot.zoneId, markModified);
}

bool ZoneManager::applyGeometryToZoneMap(QVariantMap& zone, qreal x, qreal y, qreal width, qreal height) const
{
    if (isFixedMode(zone)) {
        const ValidatedFixedGeometry geom = validateAndClampFixedGeometry(x, y, width, height);
        if (!geom.isValid) {
            return false;
        }
        zone[PhosphorZones::ZoneJsonKeys::FixedX] = geom.x;
        zone[PhosphorZones::ZoneJsonKeys::FixedY] = geom.y;
        zone[PhosphorZones::ZoneJsonKeys::FixedWidth] = geom.width;
        zone[PhosphorZones::ZoneJsonKeys::FixedHeight] = geom.height;
        const QSizeF ss = effectiveScreenSizeF();
        zone[PhosphorZones::ZoneJsonKeys::X] = geom.x / ss.width();
        zone[PhosphorZones::ZoneJsonKeys::Y] = geom.y / ss.height();
        zone[PhosphorZones::ZoneJsonKeys::Width] = geom.width / ss.width();
        zone[PhosphorZones::ZoneJsonKeys::Height] = geom.height / ss.height();
    } else {
        const ValidatedGeometry geom = validateAndClampGeometry(x, y, width, height);
        if (!geom.isValid) {
            return false;
        }
        zone[PhosphorZones::ZoneJsonKeys::X] = geom.x;
        zone[PhosphorZones::ZoneJsonKeys::Y] = geom.y;
        zone[PhosphorZones::ZoneJsonKeys::Width] = geom.width;
        zone[PhosphorZones::ZoneJsonKeys::Height] = geom.height;
    }
    return true;
}

void ZoneManager::emitZoneSignal(SignalType type, const QString& zoneId, bool includeModified)
{
    if (m_batchUpdateDepth > 0) {
        switch (type) {
        case SignalType::ZoneAdded:
            m_pendingZoneAdded.insert(zoneId);
            break;
        case SignalType::ZoneRemoved:
            m_pendingZoneRemoved.insert(zoneId);
            break;
        case SignalType::GeometryChanged:
            m_pendingGeometryChanges.insert(zoneId);
            break;
        case SignalType::NameChanged:
            m_pendingNameChanges.insert(zoneId);
            break;
        case SignalType::NumberChanged:
            m_pendingNumberChanges.insert(zoneId);
            break;
        case SignalType::ColorChanged:
            m_pendingColorChanges.insert(zoneId);
            break;
        case SignalType::ZOrderChanged:
            break;
        }
        m_pendingZonesChanged = true;
        if (includeModified) {
            m_pendingZonesModified = true;
        }
    } else {
        switch (type) {
        case SignalType::ZoneAdded:
            Q_EMIT zoneAdded(zoneId);
            break;
        case SignalType::ZoneRemoved:
            Q_EMIT zoneRemoved(zoneId);
            break;
        case SignalType::GeometryChanged:
            Q_EMIT zoneGeometryChanged(zoneId);
            break;
        case SignalType::NameChanged:
            Q_EMIT zoneNameChanged(zoneId);
            break;
        case SignalType::NumberChanged:
            Q_EMIT zoneNumberChanged(zoneId);
            break;
        case SignalType::ColorChanged:
            Q_EMIT zoneColorChanged(zoneId);
            break;
        case SignalType::ZOrderChanged:
            break;
        }
        Q_EMIT zonesChanged();
        if (includeModified) {
            Q_EMIT zonesModified();
        }
    }
}

void ZoneManager::updateAllZOrderValues()
{
    for (int i = 0; i < m_zones.size(); ++i) {
        QVariantMap zoneMap = m_zones[i].toMap();
        zoneMap[PhosphorZones::ZoneJsonKeys::ZOrder] = i;
        m_zones[i] = zoneMap;
    }
}

ZoneManager::ZoneManager(QObject* parent)
    : QObject(parent)
    , m_defaultHighlightColor(QString::fromLatin1(EditorConstants::DefaultHighlightColor))
    , m_defaultInactiveColor(QString::fromLatin1(EditorConstants::DefaultInactiveColor))
    , m_defaultBorderColor(QString::fromLatin1(EditorConstants::DefaultBorderColor))
    , m_autoFiller(std::make_unique<ZoneAutoFiller>(this))
{
}

ZoneManager::~ZoneManager() = default;

QVariantMap ZoneManager::createZone(const QString& name, int number, qreal x, qreal y, qreal width, qreal height)
{
    QVariantMap zone;
    zone[PhosphorZones::ZoneJsonKeys::Id] = QUuid::createUuid().toString();
    zone[PhosphorZones::ZoneJsonKeys::Name] = name;
    zone[PhosphorZones::ZoneJsonKeys::ZoneNumber] = number;
    zone[PhosphorZones::ZoneJsonKeys::X] = x;
    zone[PhosphorZones::ZoneJsonKeys::Y] = y;
    zone[PhosphorZones::ZoneJsonKeys::Width] = width;
    zone[PhosphorZones::ZoneJsonKeys::Height] = height;
    zone[PhosphorZones::ZoneJsonKeys::ZOrder] = m_zones.size();
    zone[PhosphorZones::ZoneJsonKeys::HighlightColor] = m_defaultHighlightColor.isEmpty()
        ? QString::fromLatin1(EditorConstants::DefaultHighlightColor)
        : m_defaultHighlightColor;
    zone[PhosphorZones::ZoneJsonKeys::InactiveColor] = m_defaultInactiveColor.isEmpty()
        ? QString::fromLatin1(EditorConstants::DefaultInactiveColor)
        : m_defaultInactiveColor;
    zone[PhosphorZones::ZoneJsonKeys::BorderColor] = m_defaultBorderColor.isEmpty()
        ? QString::fromLatin1(EditorConstants::DefaultBorderColor)
        : m_defaultBorderColor;
    zone[PhosphorZones::ZoneJsonKeys::ActiveOpacity] = PhosphorZones::ZoneDefaults::Opacity;
    zone[PhosphorZones::ZoneJsonKeys::InactiveOpacity] = PhosphorZones::ZoneDefaults::InactiveOpacity;
    zone[PhosphorZones::ZoneJsonKeys::BorderWidth] = PhosphorZones::ZoneDefaults::BorderWidth;
    zone[PhosphorZones::ZoneJsonKeys::BorderRadius] = PhosphorZones::ZoneDefaults::BorderRadius;
    zone[PhosphorZones::ZoneJsonKeys::UseCustomColors] = false;
    zone[PhosphorZones::ZoneJsonKeys::GeometryMode] = 0;
    zone[PhosphorZones::ZoneJsonKeys::OverlayDisplayMode] = -1;
    return zone;
}

QString ZoneManager::addZone(qreal x, qreal y, qreal width, qreal height)
{
    const ValidatedGeometry geom = validateAndClampGeometry(x, y, width, height);
    if (!geom.isValid) {
        qCWarning(lcMullionZone) << "Invalid zone geometry:" << x << y << width << height;
        return QString();
    }

    const int zoneNumber = nextAvailableZoneNumber();
    const QString zoneName = tr("Zone %1").arg(zoneNumber);
    const QVariantMap zone = createZone(zoneName, zoneNumber, geom.x, geom.y, geom.width, geom.height);
    const QString zoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();

    m_zones.append(zone);
    emitZoneSignal(SignalType::ZoneAdded, zoneId);

    return zoneId;
}

void ZoneManager::updateZoneGeometry(const QString& zoneId, qreal x, qreal y, qreal width, qreal height)
{
    if (zoneId.isEmpty()) {
        qCWarning(lcMullionZone) << "Empty zone ID for geometry update";
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for geometry update:" << zoneId;
        return;
    }

    QVariantMap zone = m_zones[index].toMap();
    if (!applyGeometryToZoneMap(zone, x, y, width, height)) {
        qCWarning(lcMullionZone) << "Invalid zone geometry:" << x << y << width << height;
        return;
    }

    m_zones[index] = zone;
    emitZoneSignal(SignalType::GeometryChanged, zoneId);
}

void ZoneManager::updateZoneGeometryDirect(const QString& zoneId, qreal x, qreal y, qreal width, qreal height)
{
    if (zoneId.isEmpty()) {
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        return;
    }

    QVariantMap zone = m_zones[index].toMap();
    if (!applyGeometryToZoneMap(zone, x, y, width, height)) {
        return;
    }

    m_zones[index] = zone;
    emitZoneSignal(SignalType::GeometryChanged, zoneId, false);
}

void ZoneManager::updateZoneName(const QString& zoneId, const QString& name)
{
    if (zoneId.isEmpty()) {
        qCWarning(lcMullionZone) << "Empty zone ID for name update";
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for name update:" << zoneId;
        return;
    }

    QVariantMap zone = m_zones[index].toMap();
    zone[PhosphorZones::ZoneJsonKeys::Name] = name;
    m_zones.replace(index, zone);

    emitZoneSignal(SignalType::NameChanged, zoneId);
}

void ZoneManager::updateZoneNumber(const QString& zoneId, int number)
{
    if (zoneId.isEmpty() || number < 1) {
        qCWarning(lcMullionZone) << "Invalid zone ID or number:" << zoneId << number;
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for number update:" << zoneId;
        return;
    }

    QVariantMap zone = m_zones[index].toMap();
    zone[PhosphorZones::ZoneJsonKeys::ZoneNumber] = number;
    m_zones.replace(index, zone);

    emitZoneSignal(SignalType::NumberChanged, zoneId);
}

void ZoneManager::updateZoneColor(const QString& zoneId, const QString& colorType, const QString& color)
{
    if (zoneId.isEmpty() || colorType.isEmpty()) {
        qCWarning(lcMullionZone) << "Invalid parameters for color update";
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for color update:" << zoneId;
        return;
    }

    QVariantMap zone = m_zones[index].toMap();
    zone[colorType] = color;
    m_zones.replace(index, zone);

    emitZoneSignal(SignalType::ColorChanged, zoneId);
}

void ZoneManager::updateZoneAppearance(const QString& zoneId, const QString& propertyName, const QVariant& value)
{
    if (zoneId.isEmpty() || propertyName.isEmpty()) {
        qCWarning(lcMullionZone) << "Invalid parameters for appearance update";
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for appearance update:" << zoneId;
        return;
    }

    QVariantMap zone = m_zones[index].toMap();

    QString normalizedKey = propertyName;
    const QString useCustomColorsKey = QString::fromLatin1(PhosphorZones::ZoneJsonKeys::UseCustomColors);

    if (propertyName.compare(QLatin1String("useCustomColors"), Qt::CaseInsensitive) == 0
        || propertyName == useCustomColorsKey) {
        normalizedKey = useCustomColorsKey;
    } else if (propertyName.compare(QLatin1String("activeOpacity"), Qt::CaseInsensitive) == 0) {
        normalizedKey = QString::fromLatin1(PhosphorZones::ZoneJsonKeys::ActiveOpacity);
    } else if (propertyName.compare(QLatin1String("inactiveOpacity"), Qt::CaseInsensitive) == 0) {
        normalizedKey = QString::fromLatin1(PhosphorZones::ZoneJsonKeys::InactiveOpacity);
    } else if (propertyName.compare(QLatin1String("borderWidth"), Qt::CaseInsensitive) == 0) {
        normalizedKey = QString::fromLatin1(PhosphorZones::ZoneJsonKeys::BorderWidth);
    } else if (propertyName.compare(QLatin1String("borderRadius"), Qt::CaseInsensitive) == 0) {
        normalizedKey = QString::fromLatin1(PhosphorZones::ZoneJsonKeys::BorderRadius);
    } else if (propertyName.compare(QLatin1String("overlayDisplayMode"), Qt::CaseInsensitive) == 0) {
        normalizedKey = QString::fromLatin1(PhosphorZones::ZoneJsonKeys::OverlayDisplayMode);
    }

    QVariant storedValue = value;
    if (normalizedKey == PhosphorZones::ZoneJsonKeys::OverlayDisplayMode) {
        storedValue = VariantParsing::parseOverlayDisplayMode(value);
    }

    zone[normalizedKey] = storedValue;
    m_zones.replace(index, zone);

    emitZoneSignal(SignalType::ColorChanged, zoneId);
}

void ZoneManager::deleteZone(const QString& zoneId)
{
    if (zoneId.isEmpty()) {
        qCWarning(lcMullionZone) << "Empty zone ID for deletion";
        return;
    }

    const int index = findZoneIndex(zoneId);
    if (index < 0 || index >= m_zones.size()) {
        qCWarning(lcMullionZone) << "Zone not found for deletion:" << zoneId;
        return;
    }

    m_zones.removeAt(index);
    updateAllZOrderValues();
    emitZoneSignal(SignalType::ZoneRemoved, zoneId);
}

void ZoneManager::clearAllZones()
{
    m_zones.clear();
    Q_EMIT zonesChanged();
    Q_EMIT zonesModified();
}

void ZoneManager::setZones(const QVariantList& zones)
{
    m_zones = zones;
    updateAllZOrderValues();
    Q_EMIT zonesChanged();
}

QVariantList ZoneManager::zones() const
{
    return m_zones;
}

int ZoneManager::findZoneIndex(const QString& zoneId) const
{
    for (int i = 0; i < m_zones.size(); ++i) {
        const QVariantMap zone = m_zones[i].toMap();
        if (zone[PhosphorZones::ZoneJsonKeys::Id].toString() == zoneId) {
            return i;
        }
    }
    return -1;
}

int ZoneManager::nextAvailableZoneNumber() const
{
    int maxNumber = 0;
    QSet<int> used;
    used.reserve(m_zones.size());
    for (const QVariant& zoneVar : m_zones) {
        const int number = zoneVar.toMap().value(PhosphorZones::ZoneJsonKeys::ZoneNumber).toInt();
        if (number > 0) {
            used.insert(number);
            maxNumber = qMax(maxNumber, number);
        }
    }

    const int candidate = maxNumber + 1;
    if (candidate <= 99) {
        return candidate;
    }

    for (int number = 1; number <= 99; ++number) {
        if (!used.contains(number)) {
            return number;
        }
    }

    return candidate;
}

QVariantMap ZoneManager::findAdjacentZones(const QString& zoneId, qreal threshold)
{
    return m_autoFiller->findAdjacentZones(zoneId, threshold);
}

bool ZoneManager::expandToFillSpace(const QString& zoneId, qreal mouseX, qreal mouseY)
{
    return m_autoFiller->expandToFillSpace(zoneId, mouseX, mouseY);
}

QVariantMap ZoneManager::calculateFillRegion(const QString& zoneId, qreal mouseX, qreal mouseY)
{
    return m_autoFiller->calculateFillRegion(zoneId, mouseX, mouseY);
}

void ZoneManager::deleteZoneWithFill(const QString& zoneId, bool autoFill)
{
    m_autoFiller->deleteZoneWithFill(zoneId, autoFill);
}

void ZoneManager::beginBatchUpdate()
{
    ++m_batchUpdateDepth;
}

void ZoneManager::endBatchUpdate()
{
    if (m_batchUpdateDepth > 0) {
        --m_batchUpdateDepth;
        if (m_batchUpdateDepth == 0) {
            emitDeferredSignals();
        }
    }
}

void ZoneManager::emitDeferredSignals()
{
    const QSet<QString> zoneAddedIds = std::exchange(m_pendingZoneAdded, {});
    for (const QString& zoneId : zoneAddedIds) {
        Q_EMIT zoneAdded(zoneId);
    }

    const QSet<QString> zoneRemovedIds = std::exchange(m_pendingZoneRemoved, {});
    for (const QString& zoneId : zoneRemovedIds) {
        Q_EMIT zoneRemoved(zoneId);
    }

    const QSet<QString> geometryChangedIds = std::exchange(m_pendingGeometryChanges, {});
    for (const QString& zoneId : geometryChangedIds) {
        Q_EMIT zoneGeometryChanged(zoneId);
    }

    const QSet<QString> nameChangedIds = std::exchange(m_pendingNameChanges, {});
    for (const QString& zoneId : nameChangedIds) {
        Q_EMIT zoneNameChanged(zoneId);
    }

    const QSet<QString> numberChangedIds = std::exchange(m_pendingNumberChanges, {});
    for (const QString& zoneId : numberChangedIds) {
        Q_EMIT zoneNumberChanged(zoneId);
    }

    const QSet<QString> colorChangedIds = std::exchange(m_pendingColorChanges, {});
    for (const QString& zoneId : colorChangedIds) {
        Q_EMIT zoneColorChanged(zoneId);
    }

    if (std::exchange(m_pendingZonesChanged, false)) {
        Q_EMIT zonesChanged();
    }

    if (std::exchange(m_pendingZonesModified, false)) {
        Q_EMIT zonesModified();
    }
}

} // namespace Mullion
