// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <QChar>
#include <QFont>
#include <QLatin1String>
#include <QLatin1StringView>
#include <QSize>
#include <QString>
#include <QtGlobal>

#include <cmath>

namespace Mullion {

/// Maximum UTF-16 code-unit length for user-visible layout and zone names.
inline constexpr int MaxLayoutNameLength = 40;

/// Maximum UTF-16 code-unit length for a scrolling template's description.
inline constexpr int MaxTemplateDescriptionLength = 500;

/// Bounds on a logical scale read from placement IPC.
inline constexpr qreal MinPlausibleScreenScale = 0.25;
inline constexpr qreal MaxPlausibleScreenScale = 8.0;

/// Clamp a user-visible name to @p maxLength UTF-16 code units without
/// splitting a surrogate pair, stripping trailing whitespace and lone high
/// surrogates.
[[nodiscard]] inline QString clampName(const QString& name, int maxLength = MaxLayoutNameLength)
{
    if (maxLength <= 0) {
        return QString();
    }
    const auto needsRepair = [](QChar c) {
        return c.isHighSurrogate() || c.isSpace();
    };
    if (name.size() <= maxLength && (name.isEmpty() || !needsRepair(name.back()))) {
        return name;
    }
    QString clamped = name.size() > maxLength ? name.left(maxLength) : name;
    while (!clamped.isEmpty() && needsRepair(clamped.back())) {
        clamped.chop(1);
    }
    return clamped;
}

/// Returns true when @p pixelSize (device pixels) matches @p logical at @p scale
/// within fractional-scale rounding tolerance.
[[nodiscard]] inline bool pixelSizeMatchesLogicalSize(const QSize& pixelSize, const QSize& logical, qreal scale)
{
    if (pixelSize.isEmpty() || logical.isEmpty() || !(scale > 0.0)) {
        return false;
    }
    const auto sideAgrees = [scale](int pixels, int logicalSide) {
        const qreal tolerance = scale + 1.0 + std::ceil(logicalSide / 240.0);
        return qAbs(pixels - logicalSide * scale) <= tolerance;
    };
    return sideAgrees(pixelSize.width(), logical.width()) && sideAgrees(pixelSize.height(), logical.height());
}

/// Placement gap and overlay defaults shared with the placement host.
namespace GapDefaults {
inline constexpr int InnerGap = 8;
inline constexpr int OuterGap = 8;
inline constexpr int MaxGap = 200;
inline constexpr int OverlayDisplayMode = 0;
inline constexpr int OverlayDisplayModeMin = 0;
inline constexpr int OverlayDisplayModeMax = 1;
} // namespace GapDefaults

/// Scrolling template width-kind and column-display wire constants.
namespace ScrollingDefaults {
inline constexpr int WidthKindProportion = 0;
inline constexpr int WidthKindFixed = 1;
inline constexpr int WidthKindClientDecides = 2;
inline constexpr int WidthKindPreset = 3;

inline constexpr qreal DefaultColumnWidthValue = 0.5;
inline constexpr qreal ProportionMin = 0.05;
inline constexpr qreal ProportionMax = 1.0;
inline constexpr qreal FixedMin = 100.0;
inline constexpr qreal FixedMax = 10000.0;
inline constexpr qreal FixedDefaultPx = 800.0;

inline constexpr int ColumnDisplayNormal = 0;
inline constexpr int ColumnDisplayTabbed = 1;

[[nodiscard]] constexpr bool isValidWidthKind(int v)
{
    return v == WidthKindProportion || v == WidthKindFixed || v == WidthKindClientDecides || v == WidthKindPreset;
}

[[nodiscard]] constexpr bool isValidColumnDisplay(int v)
{
    return v == ColumnDisplayNormal || v == ColumnDisplayTabbed;
}
} // namespace ScrollingDefaults

/// Editor-specific geometry, snapping, and default appearance constants.
namespace EditorConstants {
inline constexpr qreal MinZoneSize = 0.05;
inline constexpr int MinFixedZoneSize = 50;

inline constexpr qreal EdgeThreshold = 0.02;

inline constexpr qreal DuplicateOffset = 0.02;
inline constexpr int DuplicateOffsetPixels = 20;

inline constexpr int KeyboardStepPixels = 10;

inline constexpr qreal OverlapThreshold = 0.002;
inline constexpr qreal CoordDedupeThreshold = 0.001;
inline constexpr qreal MinExpansionThreshold = 0.005;
inline constexpr qreal AdjacencyThreshold = 0.02;
inline constexpr qreal ExpansionStep = 0.01;
inline constexpr qreal GeometryBoundsTolerance = 0.001;

inline constexpr QLatin1String DefaultHighlightColor{"#800078D4"};
inline constexpr QLatin1String DefaultInactiveColor{"#40808080"};
inline constexpr QLatin1String DefaultBorderColor{"#C8FFFFFF"};

inline constexpr QLatin1StringView ClipboardMimeType{"application/vnd.phosphor.zones+json"};
inline constexpr QLatin1StringView LegacyClipboardMimeType{"application/vnd.plasmazones.zones+json"};
} // namespace EditorConstants

/// Defaults and ranges for the 12 editor* placement IPC settings.
namespace EditorSettingDefaults {
inline constexpr bool GridSnappingEnabled = true;
inline constexpr bool EdgeSnappingEnabled = true;
inline constexpr qreal SnapInterval = 0.1;
inline constexpr qreal SnapIntervalX = SnapInterval;
inline constexpr qreal SnapIntervalY = SnapInterval;
inline constexpr qreal SnapIntervalMin = 0.01;
inline constexpr qreal SnapIntervalMax = 0.5;
inline constexpr int SnapOverrideModifier = static_cast<int>(Qt::ShiftModifier);

inline constexpr QLatin1StringView DuplicateShortcut{"Ctrl+D"};
inline constexpr QLatin1StringView SplitHorizontalShortcut{"Ctrl+Shift+H"};
inline constexpr QLatin1StringView SplitVerticalShortcut{"Ctrl+Alt+V"};
inline constexpr QLatin1StringView FillShortcut{"Ctrl+Shift+F"};

inline constexpr bool FillOnDropEnabled = true;
inline constexpr int FillOnDropModifier = static_cast<int>(Qt::ControlModifier);

inline constexpr qreal BackgroundOpacity = 0.7;
inline constexpr qreal BackgroundOpacityMin = 0.0;
inline constexpr qreal BackgroundOpacityMax = 1.0;

inline constexpr int ValidModifierMask =
    static_cast<int>(Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);

inline constexpr qreal LabelFontSizeScale = 1.0;
inline constexpr qreal LabelFontSizeScaleMin = 0.25;
inline constexpr qreal LabelFontSizeScaleMax = 3.0;
inline constexpr int LabelFontWeight = QFont::DemiBold;
inline constexpr int LabelFontWeightMin = 100;
inline constexpr int LabelFontWeightMax = 900;
} // namespace EditorSettingDefaults

/// Setting keys exchanged with the placement host over settings.get / settings.set.
namespace EditorSettingKeys {
inline constexpr QLatin1StringView GridSnappingEnabled{"editorGridSnappingEnabled"};
inline constexpr QLatin1StringView EdgeSnappingEnabled{"editorEdgeSnappingEnabled"};
inline constexpr QLatin1StringView SnapIntervalX{"editorSnapIntervalX"};
inline constexpr QLatin1StringView SnapIntervalY{"editorSnapIntervalY"};
inline constexpr QLatin1StringView SnapOverrideModifier{"editorSnapOverrideModifier"};
inline constexpr QLatin1StringView DuplicateShortcut{"editorDuplicateShortcut"};
inline constexpr QLatin1StringView SplitHorizontalShortcut{"editorSplitHorizontalShortcut"};
inline constexpr QLatin1StringView SplitVerticalShortcut{"editorSplitVerticalShortcut"};
inline constexpr QLatin1StringView FillShortcut{"editorFillShortcut"};
inline constexpr QLatin1StringView FillOnDropEnabled{"editorFillOnDropEnabled"};
inline constexpr QLatin1StringView FillOnDropModifier{"editorFillOnDropModifier"};
inline constexpr QLatin1StringView BackgroundOpacity{"editorBackgroundOpacity"};

inline constexpr QLatin1StringView OverlayDisplayMode{"overlayDisplayMode"};
inline constexpr QLatin1StringView LabelFontFamily{"labelFontFamily"};
inline constexpr QLatin1StringView LabelFontSizeScale{"labelFontSizeScale"};
inline constexpr QLatin1StringView LabelFontWeight{"labelFontWeight"};
inline constexpr QLatin1StringView LabelFontItalic{"labelFontItalic"};
inline constexpr QLatin1StringView LabelFontUnderline{"labelFontUnderline"};
inline constexpr QLatin1StringView LabelFontStrikeout{"labelFontStrikeout"};
} // namespace EditorSettingKeys

} // namespace Mullion
