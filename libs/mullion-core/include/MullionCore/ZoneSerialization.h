// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QString>
#include <QVariantList>

namespace Mullion::ZoneSerialization {

/// Serialize zones to JSON format for clipboard.
///
/// The output includes version ("1.0"), application ("Phosphor"),
/// dataType ("zones"), fixedGeometryInDevicePixels, and the zones array.
[[nodiscard]] MULLIONCORE_EXPORT QString serializeZonesToClipboard(const QVariantList& zones,
                                                                   bool fixedGeometryInDevicePixels);

/// Deserialize zones from clipboard JSON format.
///
/// Accepts application "Phosphor", "Mullion", or legacy "PlasmaZones" with
/// dataType "zones".
[[nodiscard]] MULLIONCORE_EXPORT QVariantList
deserializeZonesFromClipboard(const QString& clipboardText, bool* fixedGeometryInDevicePixels = nullptr);

/// Quick validation for canPaste() checks.
[[nodiscard]] MULLIONCORE_EXPORT bool isValidClipboardFormat(const QString& clipboardText);

/// Prepare zones for pasting with new IDs and adjusted positions.
[[nodiscard]] MULLIONCORE_EXPORT QVariantList prepareZonesForPaste(const QVariantList& zones, qreal offsetX,
                                                                   qreal offsetY, int startingZoneNumber);

} // namespace Mullion::ZoneSerialization
