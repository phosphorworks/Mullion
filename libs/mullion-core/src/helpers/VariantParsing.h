// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorGapsModel.h>

#include <QMetaType>
#include <QVariant>

#include <cmath>
#include <limits>
#include <optional>

namespace Mullion::VariantParsing {

[[nodiscard]] inline bool isNumericVariantType(int typeId)
{
    return typeId == QMetaType::Double || typeId == QMetaType::Float || typeId == QMetaType::Int
        || typeId == QMetaType::UInt || typeId == QMetaType::LongLong || typeId == QMetaType::ULongLong;
}

[[nodiscard]] inline std::optional<double> readFiniteDouble(const QVariant& value)
{
    if (!isNumericVariantType(value.typeId())) {
        return std::nullopt;
    }
    bool ok = false;
    const double parsed = value.toDouble(&ok);
    if (!ok || !std::isfinite(parsed)) {
        return std::nullopt;
    }
    return parsed;
}

[[nodiscard]] inline std::optional<int> readExactInt(const QVariant& value)
{
    const int typeId = value.typeId();
    if (!isNumericVariantType(typeId)) {
        return std::nullopt;
    }
    if (typeId == QMetaType::Double || typeId == QMetaType::Float) {
        bool ok = false;
        const double parsed = value.toDouble(&ok);
        if (!ok || !std::isfinite(parsed) || std::trunc(parsed) != parsed || parsed < std::numeric_limits<int>::min()
            || parsed > std::numeric_limits<int>::max()) {
            return std::nullopt;
        }
        return static_cast<int>(parsed);
    }
    if (typeId == QMetaType::UInt || typeId == QMetaType::ULongLong) {
        bool ok = false;
        const qulonglong parsed = value.toULongLong(&ok);
        if (!ok || parsed > static_cast<qulonglong>(std::numeric_limits<int>::max())) {
            return std::nullopt;
        }
        return static_cast<int>(parsed);
    }
    bool ok = false;
    const qlonglong parsed = value.toLongLong(&ok);
    if (!ok || parsed < std::numeric_limits<int>::min() || parsed > std::numeric_limits<int>::max()) {
        return std::nullopt;
    }
    return static_cast<int>(parsed);
}

[[nodiscard]] inline int parseOverlayDisplayMode(const QVariant& value)
{
    const auto parsed = readExactInt(value);
    return parsed ? EditorGapsModel::clampOverride(*parsed, GapDefaults::OverlayDisplayModeMax) : -1;
}

} // namespace Mullion::VariantParsing
