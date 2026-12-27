// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/ZoneSerialization.h>

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorGapsModel.h>

#include <PhosphorZones/Zone.h>
#include <PhosphorZones/ZoneDefaults.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <QtMath>

namespace Mullion::ZoneSerialization {

namespace {

bool isSupportedClipboardApplication(const QString& application)
{
    return application == QLatin1String("Phosphor") || application == QLatin1String("Mullion")
        || application == QLatin1String("PlasmaZones");
}

} // namespace

QString serializeZonesToClipboard(const QVariantList& zones, bool fixedGeometryInDevicePixels)
{
    QJsonObject clipboardData;
    clipboardData[QLatin1String("version")] = QLatin1String("1.0");
    clipboardData[QLatin1String("application")] = QLatin1String("Phosphor");
    clipboardData[QLatin1String("dataType")] = QLatin1String("zones");
    clipboardData[PhosphorZones::ZoneJsonKeys::FixedGeometryInDevicePixels] = fixedGeometryInDevicePixels;

    QJsonArray zonesArray;
    for (const QVariant& zoneVar : zones) {
        QVariantMap zone = zoneVar.toMap();
        QJsonObject zoneObj;

        zoneObj[QLatin1String("id")] = QUuid::createUuid().toString();
        zoneObj[QLatin1String("name")] = zone[PhosphorZones::ZoneJsonKeys::Name].toString();
        zoneObj[QLatin1String("zoneNumber")] = zone[PhosphorZones::ZoneJsonKeys::ZoneNumber].toInt();
        zoneObj[PhosphorZones::ZoneJsonKeys::X] = zone[PhosphorZones::ZoneJsonKeys::X].toDouble();
        zoneObj[PhosphorZones::ZoneJsonKeys::Y] = zone[PhosphorZones::ZoneJsonKeys::Y].toDouble();
        zoneObj[PhosphorZones::ZoneJsonKeys::Width] = zone[PhosphorZones::ZoneJsonKeys::Width].toDouble();
        zoneObj[PhosphorZones::ZoneJsonKeys::Height] = zone[PhosphorZones::ZoneJsonKeys::Height].toDouble();

        const bool isFixed = zone.value(PhosphorZones::ZoneJsonKeys::GeometryMode, 0).toInt()
            == static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed);
        if (isFixed && zone.contains(PhosphorZones::ZoneJsonKeys::FixedX)) {
            zoneObj[PhosphorZones::ZoneJsonKeys::GeometryMode] =
                static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed);
            QJsonObject fixedGeo;
            fixedGeo[PhosphorZones::ZoneJsonKeys::X] = zone[PhosphorZones::ZoneJsonKeys::FixedX].toDouble();
            fixedGeo[PhosphorZones::ZoneJsonKeys::Y] = zone[PhosphorZones::ZoneJsonKeys::FixedY].toDouble();
            fixedGeo[PhosphorZones::ZoneJsonKeys::Width] = zone[PhosphorZones::ZoneJsonKeys::FixedWidth].toDouble();
            fixedGeo[PhosphorZones::ZoneJsonKeys::Height] = zone[PhosphorZones::ZoneJsonKeys::FixedHeight].toDouble();
            zoneObj[PhosphorZones::ZoneJsonKeys::FixedGeometry] = fixedGeo;
        }

        zoneObj[QLatin1String("highlightColor")] = zone[PhosphorZones::ZoneJsonKeys::HighlightColor].toString();
        zoneObj[QLatin1String("inactiveColor")] = zone[PhosphorZones::ZoneJsonKeys::InactiveColor].toString();
        zoneObj[QLatin1String("borderColor")] = zone[PhosphorZones::ZoneJsonKeys::BorderColor].toString();
        zoneObj[QLatin1String("activeOpacity")] = zone.contains(PhosphorZones::ZoneJsonKeys::ActiveOpacity)
            ? zone[PhosphorZones::ZoneJsonKeys::ActiveOpacity].toDouble()
            : PhosphorZones::ZoneDefaults::Opacity;
        zoneObj[QLatin1String("inactiveOpacity")] = zone.contains(PhosphorZones::ZoneJsonKeys::InactiveOpacity)
            ? zone[PhosphorZones::ZoneJsonKeys::InactiveOpacity].toDouble()
            : PhosphorZones::ZoneDefaults::InactiveOpacity;
        zoneObj[QLatin1String("borderWidth")] = zone.contains(PhosphorZones::ZoneJsonKeys::BorderWidth)
            ? zone[PhosphorZones::ZoneJsonKeys::BorderWidth].toInt()
            : PhosphorZones::ZoneDefaults::BorderWidth;
        zoneObj[QLatin1String("borderRadius")] = zone.contains(PhosphorZones::ZoneJsonKeys::BorderRadius)
            ? zone[PhosphorZones::ZoneJsonKeys::BorderRadius].toInt()
            : PhosphorZones::ZoneDefaults::BorderRadius;

        const QString useCustomColorsKey = QString::fromLatin1(PhosphorZones::ZoneJsonKeys::UseCustomColors);
        zoneObj[QLatin1String("useCustomColors")] =
            zone.contains(useCustomColorsKey) ? zone[useCustomColorsKey].toBool() : false;
        if (zone.contains(PhosphorZones::ZoneJsonKeys::OverlayDisplayMode)) {
            zoneObj[PhosphorZones::ZoneJsonKeys::OverlayDisplayMode] =
                zone[PhosphorZones::ZoneJsonKeys::OverlayDisplayMode].toInt();
        }

        zonesArray.append(zoneObj);
    }
    clipboardData[QLatin1String("zones")] = zonesArray;

    const QJsonDocument doc(clipboardData);
    return QString::fromUtf8(doc.toJson(QJsonDocument::Compact));
}

QVariantList deserializeZonesFromClipboard(const QString& clipboardText, bool* fixedGeometryInDevicePixels)
{
    if (fixedGeometryInDevicePixels) {
        *fixedGeometryInDevicePixels = false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(clipboardText.toUtf8());
    if (doc.isNull() || !doc.isObject()) {
        return QVariantList();
    }

    const QJsonObject clipboardData = doc.object();
    if (!isSupportedClipboardApplication(clipboardData[QLatin1String("application")].toString())
        || clipboardData[QLatin1String("dataType")].toString() != QLatin1String("zones")) {
        return QVariantList();
    }
    if (fixedGeometryInDevicePixels) {
        *fixedGeometryInDevicePixels =
            clipboardData[PhosphorZones::ZoneJsonKeys::FixedGeometryInDevicePixels].toBool(false);
    }

    const QJsonArray zonesArray = clipboardData[QLatin1String("zones")].toArray();
    QVariantList zones;

    for (const QJsonValue& zoneVal : zonesArray) {
        const QJsonObject zoneObj = zoneVal.toObject();
        QVariantMap zone;

        zone[PhosphorZones::ZoneJsonKeys::Id] = zoneObj[QLatin1String("id")].toString();
        zone[PhosphorZones::ZoneJsonKeys::Name] = zoneObj[QLatin1String("name")].toString();
        zone[PhosphorZones::ZoneJsonKeys::ZoneNumber] = zoneObj[QLatin1String("zoneNumber")].toInt();
        const qreal x = zoneObj[PhosphorZones::ZoneJsonKeys::X].toDouble();
        const qreal y = zoneObj[PhosphorZones::ZoneJsonKeys::Y].toDouble();
        const qreal width = zoneObj[PhosphorZones::ZoneJsonKeys::Width].toDouble();
        const qreal height = zoneObj[PhosphorZones::ZoneJsonKeys::Height].toDouble();
        if (!qIsFinite(x) || !qIsFinite(y) || !qIsFinite(width) || !qIsFinite(height)) {
            continue;
        }

        const QJsonObject fixedGeo = zoneObj[PhosphorZones::ZoneJsonKeys::FixedGeometry].toObject();
        const bool isFixed = zoneObj[PhosphorZones::ZoneJsonKeys::GeometryMode].toInt(0)
                == static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed)
            && !fixedGeo.isEmpty();
        if (isFixed) {
            const qreal fx = fixedGeo[PhosphorZones::ZoneJsonKeys::X].toDouble();
            const qreal fy = fixedGeo[PhosphorZones::ZoneJsonKeys::Y].toDouble();
            const qreal fw = fixedGeo[PhosphorZones::ZoneJsonKeys::Width].toDouble();
            const qreal fh = fixedGeo[PhosphorZones::ZoneJsonKeys::Height].toDouble();
            if (!qIsFinite(fx) || !qIsFinite(fy) || !qIsFinite(fw) || !qIsFinite(fh) || fx < 0.0 || fy < 0.0
                || fw < static_cast<qreal>(EditorConstants::MinFixedZoneSize)
                || fh < static_cast<qreal>(EditorConstants::MinFixedZoneSize)) {
                continue;
            }
            zone[PhosphorZones::ZoneJsonKeys::X] = x;
            zone[PhosphorZones::ZoneJsonKeys::Y] = y;
            zone[PhosphorZones::ZoneJsonKeys::Width] = width;
            zone[PhosphorZones::ZoneJsonKeys::Height] = height;
            zone[PhosphorZones::ZoneJsonKeys::GeometryMode] = static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed);
            zone[PhosphorZones::ZoneJsonKeys::FixedX] = fx;
            zone[PhosphorZones::ZoneJsonKeys::FixedY] = fy;
            zone[PhosphorZones::ZoneJsonKeys::FixedWidth] = fw;
            zone[PhosphorZones::ZoneJsonKeys::FixedHeight] = fh;
        } else {
            if (x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0 || width <= 0.0 || width > 1.0 || height <= 0.0
                || height > 1.0) {
                continue;
            }
            zone[PhosphorZones::ZoneJsonKeys::X] = x;
            zone[PhosphorZones::ZoneJsonKeys::Y] = y;
            zone[PhosphorZones::ZoneJsonKeys::Width] = width;
            zone[PhosphorZones::ZoneJsonKeys::Height] = height;
            zone[PhosphorZones::ZoneJsonKeys::GeometryMode] =
                static_cast<int>(PhosphorZones::ZoneGeometryMode::Relative);
        }

        zone[PhosphorZones::ZoneJsonKeys::HighlightColor] = zoneObj[QLatin1String("highlightColor")].toString();
        zone[PhosphorZones::ZoneJsonKeys::InactiveColor] = zoneObj[QLatin1String("inactiveColor")].toString();
        zone[PhosphorZones::ZoneJsonKeys::BorderColor] = zoneObj[QLatin1String("borderColor")].toString();
        zone[PhosphorZones::ZoneJsonKeys::ActiveOpacity] =
            zoneObj[QLatin1String("activeOpacity")].toDouble(PhosphorZones::ZoneDefaults::Opacity);
        zone[PhosphorZones::ZoneJsonKeys::InactiveOpacity] =
            zoneObj[QLatin1String("inactiveOpacity")].toDouble(PhosphorZones::ZoneDefaults::InactiveOpacity);
        zone[PhosphorZones::ZoneJsonKeys::BorderWidth] =
            zoneObj[QLatin1String("borderWidth")].toInt(PhosphorZones::ZoneDefaults::BorderWidth);
        zone[PhosphorZones::ZoneJsonKeys::BorderRadius] =
            zoneObj[QLatin1String("borderRadius")].toInt(PhosphorZones::ZoneDefaults::BorderRadius);

        const QString useCustomColorsKey = QString::fromLatin1(PhosphorZones::ZoneJsonKeys::UseCustomColors);
        zone[useCustomColorsKey] = zoneObj[QLatin1String("useCustomColors")].toBool(false);
        if (zoneObj.contains(PhosphorZones::ZoneJsonKeys::OverlayDisplayMode)) {
            zone[PhosphorZones::ZoneJsonKeys::OverlayDisplayMode] = EditorGapsModel::clampOverride(
                zoneObj[PhosphorZones::ZoneJsonKeys::OverlayDisplayMode].toInt(-1), GapDefaults::OverlayDisplayModeMax);
        }

        zones.append(zone);
    }

    return zones;
}

bool isValidClipboardFormat(const QString& clipboardText)
{
    if (clipboardText.isEmpty()) {
        return false;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(clipboardText.toUtf8());
    if (doc.isNull() || !doc.isObject()) {
        return false;
    }

    const QJsonObject clipboardData = doc.object();
    return isSupportedClipboardApplication(clipboardData[QLatin1String("application")].toString())
        && clipboardData[QLatin1String("dataType")].toString() == QLatin1String("zones");
}

QVariantList prepareZonesForPaste(const QVariantList& zones, qreal offsetX, qreal offsetY, int startingZoneNumber)
{
    QVariantList preparedZones;
    int zoneNumber = startingZoneNumber;

    for (const QVariant& zoneVar : zones) {
        QVariantMap zone = zoneVar.toMap();

        zone[PhosphorZones::ZoneJsonKeys::Id] = QUuid::createUuid().toString();

        qreal x = zone[PhosphorZones::ZoneJsonKeys::X].toDouble() + offsetX;
        qreal y = zone[PhosphorZones::ZoneJsonKeys::Y].toDouble() + offsetY;
        const qreal width = zone[PhosphorZones::ZoneJsonKeys::Width].toDouble();
        const qreal height = zone[PhosphorZones::ZoneJsonKeys::Height].toDouble();

        x = qBound(0.0, x, qMax(0.0, 1.0 - width));
        y = qBound(0.0, y, qMax(0.0, 1.0 - height));

        zone[PhosphorZones::ZoneJsonKeys::X] = x;
        zone[PhosphorZones::ZoneJsonKeys::Y] = y;
        zone[PhosphorZones::ZoneJsonKeys::ZoneNumber] = zoneNumber++;

        preparedZones.append(zone);
    }

    return preparedZones;
}

} // namespace Mullion::ZoneSerialization
