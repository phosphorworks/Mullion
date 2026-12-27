// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorController.h>

#include "../Logging.h"
#include "../helpers/VariantParsing.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorIpcClient.h>
#include <MullionCore/SnappingService.h>
#include <MullionCore/ZoneManager.h>

#include <PhosphorIdentity/VirtualScreenId.h>
#include <PhosphorPlacementIpc/Names.h>
#include <PhosphorProtocol/ScrollAxisEnum.h>
#include <PhosphorScreens/ScreenIdentity.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QChar>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeySequence>
#include <QMetaType>
#include <QRegularExpression>
#include <QScreen>

namespace Mullion {

using VariantParsing::readExactInt;
using VariantParsing::readFiniteDouble;

bool EditorController::isValidEditorShortcut(const QString& value)
{
    const QString trimmed = value.trimmed();
    if (trimmed.isEmpty() || value != trimmed) {
        return false;
    }
    for (const QChar ch : value) {
        if (ch.category() == QChar::Other_Control) {
            return false;
        }
    }
    // Split on chord-separating commas matching Qt's PortableText grammar: a
    // comma at the start of a chord or immediately following '+' is the comma
    // key itself, not a separator.
    QStringList chords;
    QString current;
    bool hasNonSpace = false;
    QChar lastNonSpace;
    for (const QChar ch : value) {
        if (ch == QLatin1Char(',') && hasNonSpace && lastNonSpace != QLatin1Char('+')) {
            chords.append(current);
            current.clear();
            hasNonSpace = false;
            lastNonSpace = QChar();
            continue;
        }
        current.append(ch);
        if (!ch.isSpace()) {
            hasNonSpace = true;
            lastNonSpace = ch;
        }
    }
    chords.append(current);
    if (chords.isEmpty() || chords.size() > 4) {
        return false;
    }
    for (const QString& chord : chords) {
        if (chord.trimmed().isEmpty()) {
            return false;
        }
    }
    const QKeySequence parsed = QKeySequence::fromString(value, QKeySequence::PortableText);
    if (parsed.isEmpty() || parsed.count() != chords.size()) {
        return false;
    }
    for (int i = 0; i < parsed.count(); ++i) {
        if (parsed[i].key() == Qt::Key_unknown) {
            return false;
        }
    }
    return true;
}

bool EditorController::isValidEditorModifierMask(int value)
{
    return value == Qt::NoModifier || (value & EditorSettingDefaults::ValidModifierMask) == value;
}

QString EditorController::validateZoneName(const QString& zoneId, const QString& name)
{
    if (name.isEmpty()) {
        return QString();
    }

    if (name.length() > MaxLayoutNameLength) {
        return tr("Zone name cannot exceed %1 characters").arg(MaxLayoutNameLength);
    }

    static const QRegularExpression invalidChars(QStringLiteral("[<>\"'\\\\]"));
    if (invalidChars.match(name).hasMatch()) {
        return tr("Zone name contains invalid characters: < > \" ' \\");
    }

    if (m_zoneManager) {
        const QVariantList zones = m_zoneManager->zones();
        for (const QVariant& zoneVar : zones) {
            const QVariantMap zone = zoneVar.toMap();
            const QString otherZoneId = zone.value(::PhosphorZones::ZoneJsonKeys::Id).toString();
            if (otherZoneId != zoneId) {
                const QString otherName = zone.value(::PhosphorZones::ZoneJsonKeys::Name).toString();
                if (otherName == name) {
                    return tr("A zone with this name already exists");
                }
            }
        }
    }

    return QString();
}

QString EditorController::validateZoneNumber(const QString& zoneId, int number)
{
    if (number < 1) {
        return tr("Zone number must be at least 1");
    }
    if (number > 99) {
        return tr("Zone number cannot exceed 99");
    }

    if (!m_zoneManager) {
        return QString();
    }

    const QVariantList zones = m_zoneManager->zones();
    for (const QVariant& zoneVar : zones) {
        const QVariantMap zone = zoneVar.toMap();
        const QString otherZoneId = zone[::PhosphorZones::ZoneJsonKeys::Id].toString();
        if (otherZoneId == zoneId) {
            continue;
        }
        const int otherNumber = zone[::PhosphorZones::ZoneJsonKeys::ZoneNumber].toInt();
        if (otherNumber == number) {
            return tr("Zone number %1 is already in use").arg(number);
        }
    }

    return QString();
}

void EditorController::setDefaultZoneColors(const QString& highlightColor, const QString& inactiveColor,
                                            const QString& borderColor)
{
    m_defaultHighlightColor = highlightColor;
    m_defaultInactiveColor = inactiveColor;
    m_defaultBorderColor = borderColor;

    if (m_zoneManager) {
        m_zoneManager->setDefaultColors(highlightColor, inactiveColor, borderColor);
    }
}

void EditorController::refreshEditorSettings()
{
    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        return;
    }

    static const QJsonArray kEditorKeys = {
        QString(EditorSettingKeys::GridSnappingEnabled),
        QString(EditorSettingKeys::EdgeSnappingEnabled),
        QString(EditorSettingKeys::SnapIntervalX),
        QString(EditorSettingKeys::SnapIntervalY),
        QString(EditorSettingKeys::SnapOverrideModifier),
        QString(EditorSettingKeys::DuplicateShortcut),
        QString(EditorSettingKeys::SplitHorizontalShortcut),
        QString(EditorSettingKeys::SplitVerticalShortcut),
        QString(EditorSettingKeys::FillShortcut),
        QString(EditorSettingKeys::FillOnDropEnabled),
        QString(EditorSettingKeys::FillOnDropModifier),
        QString(EditorSettingKeys::BackgroundOpacity),
    };

    const quint64 gen = ++m_editorSettingsRequestGen;
    m_ipcClient->call(PhosphorPlacementIpc::Target::Settings, QLatin1StringView("get"), QJsonArray{kEditorKeys}, this,
                      [this, gen](const PhosphorIpc::IpcReply& reply) {
                          if (gen != m_editorSettingsRequestGen || reply.isError() || !reply.result.isObject()) {
                              return;
                          }
                          applyEditorSettingValues(reply.result.toObject().toVariantMap());
                      });
}

void EditorController::refreshLabelFontSettings()
{
    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        return;
    }

    static const QJsonArray kLabelFontKeys = {
        QString(EditorSettingKeys::LabelFontFamily),    QString(EditorSettingKeys::LabelFontSizeScale),
        QString(EditorSettingKeys::LabelFontWeight),    QString(EditorSettingKeys::LabelFontItalic),
        QString(EditorSettingKeys::LabelFontUnderline), QString(EditorSettingKeys::LabelFontStrikeout),
    };

    const quint64 fontGen = ++m_labelFontRequestGen;
    m_ipcClient->call(PhosphorPlacementIpc::Target::Settings, QLatin1StringView("get"), QJsonArray{kLabelFontKeys},
                      this, [this, fontGen](const PhosphorIpc::IpcReply& reply) {
                          if (fontGen != m_labelFontRequestGen || reply.isError() || !reply.result.isObject()) {
                              return;
                          }
                          applyLabelFontValues(reply.result.toObject().toVariantMap());
                      });
}

void EditorController::applyLabelFontValues(const QVariantMap& values)
{
    bool changed = false;

    if (const auto it = values.constFind(QString(EditorSettingKeys::LabelFontFamily));
        it != values.constEnd() && it.value().typeId() == QMetaType::QString) {
        const QString val = it.value().toString();
        if (m_labelFontFamily != val) {
            m_labelFontFamily = val;
            changed = true;
        }
    }
    if (const auto it = values.constFind(QString(EditorSettingKeys::LabelFontSizeScale)); it != values.constEnd()) {
        if (const auto raw = readFiniteDouble(it.value())) {
            const qreal clamped = qBound(EditorSettingDefaults::LabelFontSizeScaleMin, *raw,
                                         EditorSettingDefaults::LabelFontSizeScaleMax);
            if (!qFuzzyCompare(m_labelFontSizeScale, clamped)) {
                m_labelFontSizeScale = clamped;
                changed = true;
            }
        }
    }
    if (const auto it = values.constFind(QString(EditorSettingKeys::LabelFontWeight)); it != values.constEnd()) {
        if (const auto raw = readExactInt(it.value())) {
            const int clamped =
                qBound(EditorSettingDefaults::LabelFontWeightMin, *raw, EditorSettingDefaults::LabelFontWeightMax);
            if (m_labelFontWeight != clamped) {
                m_labelFontWeight = clamped;
                changed = true;
            }
        }
    }
    if (const auto it = values.constFind(QString(EditorSettingKeys::LabelFontItalic));
        it != values.constEnd() && it.value().typeId() == QMetaType::Bool) {
        const bool val = it.value().toBool();
        if (m_labelFontItalic != val) {
            m_labelFontItalic = val;
            changed = true;
        }
    }
    if (const auto it = values.constFind(QString(EditorSettingKeys::LabelFontUnderline));
        it != values.constEnd() && it.value().typeId() == QMetaType::Bool) {
        const bool val = it.value().toBool();
        if (m_labelFontUnderline != val) {
            m_labelFontUnderline = val;
            changed = true;
        }
    }
    if (const auto it = values.constFind(QString(EditorSettingKeys::LabelFontStrikeout));
        it != values.constEnd() && it.value().typeId() == QMetaType::Bool) {
        const bool val = it.value().toBool();
        if (m_labelFontStrikeout != val) {
            m_labelFontStrikeout = val;
            changed = true;
        }
    }

    if (changed) {
        Q_EMIT labelFontChanged();
    }
}

void EditorController::applyEditorSettingValues(const QVariantMap& values)
{
    const auto canAdopt = [this](QLatin1StringView key) {
        const QString k(key);
        return !m_pendingEditorSettingKeys.contains(k) && !m_inFlightEditorSettingCounts.contains(k);
    };

    if (canAdopt(EditorSettingKeys::GridSnappingEnabled)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::GridSnappingEnabled));
            it != values.constEnd() && it.value().typeId() == QMetaType::Bool) {
            m_snappingService->setGridSnappingEnabled(it.value().toBool());
        }
    }
    if (canAdopt(EditorSettingKeys::EdgeSnappingEnabled)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::EdgeSnappingEnabled));
            it != values.constEnd() && it.value().typeId() == QMetaType::Bool) {
            m_snappingService->setEdgeSnappingEnabled(it.value().toBool());
        }
    }
    if (canAdopt(EditorSettingKeys::SnapIntervalX)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::SnapIntervalX)); it != values.constEnd()) {
            if (const auto val = readFiniteDouble(it.value())) {
                m_snappingService->setSnapIntervalX(*val);
            }
        }
    }
    if (canAdopt(EditorSettingKeys::SnapIntervalY)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::SnapIntervalY)); it != values.constEnd()) {
            if (const auto val = readFiniteDouble(it.value())) {
                m_snappingService->setSnapIntervalY(*val);
            }
        }
    }
    if (canAdopt(EditorSettingKeys::SnapOverrideModifier)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::SnapOverrideModifier));
            it != values.constEnd()) {
            if (const auto val = readExactInt(it.value());
                val && isValidEditorModifierMask(*val) && m_snapOverrideModifier != *val) {
                m_snapOverrideModifier = *val;
                Q_EMIT snapOverrideModifierChanged();
            }
        }
    }
    if (canAdopt(EditorSettingKeys::DuplicateShortcut)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::DuplicateShortcut));
            it != values.constEnd() && it.value().typeId() == QMetaType::QString) {
            const QString val = it.value().toString();
            if (isValidEditorShortcut(val) && m_editorDuplicateShortcut != val) {
                m_editorDuplicateShortcut = val;
                Q_EMIT editorDuplicateShortcutChanged();
            }
        }
    }
    if (canAdopt(EditorSettingKeys::SplitHorizontalShortcut)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::SplitHorizontalShortcut));
            it != values.constEnd() && it.value().typeId() == QMetaType::QString) {
            const QString val = it.value().toString();
            if (isValidEditorShortcut(val) && m_editorSplitHorizontalShortcut != val) {
                m_editorSplitHorizontalShortcut = val;
                Q_EMIT editorSplitHorizontalShortcutChanged();
            }
        }
    }
    if (canAdopt(EditorSettingKeys::SplitVerticalShortcut)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::SplitVerticalShortcut));
            it != values.constEnd() && it.value().typeId() == QMetaType::QString) {
            const QString val = it.value().toString();
            if (isValidEditorShortcut(val) && m_editorSplitVerticalShortcut != val) {
                m_editorSplitVerticalShortcut = val;
                Q_EMIT editorSplitVerticalShortcutChanged();
            }
        }
    }
    if (canAdopt(EditorSettingKeys::FillShortcut)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::FillShortcut));
            it != values.constEnd() && it.value().typeId() == QMetaType::QString) {
            const QString val = it.value().toString();
            if (isValidEditorShortcut(val) && m_editorFillShortcut != val) {
                m_editorFillShortcut = val;
                Q_EMIT editorFillShortcutChanged();
            }
        }
    }
    if (canAdopt(EditorSettingKeys::FillOnDropEnabled)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::FillOnDropEnabled));
            it != values.constEnd() && it.value().typeId() == QMetaType::Bool) {
            const bool val = it.value().toBool();
            if (m_fillOnDropEnabled != val) {
                m_fillOnDropEnabled = val;
                Q_EMIT fillOnDropEnabledChanged();
            }
        }
    }
    if (canAdopt(EditorSettingKeys::FillOnDropModifier)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::FillOnDropModifier)); it != values.constEnd()) {
            if (const auto val = readExactInt(it.value());
                val && isValidEditorModifierMask(*val) && m_fillOnDropModifier != *val) {
                m_fillOnDropModifier = *val;
                Q_EMIT fillOnDropModifierChanged();
            }
        }
    }
    if (canAdopt(EditorSettingKeys::BackgroundOpacity)) {
        if (const auto it = values.constFind(QString(EditorSettingKeys::BackgroundOpacity)); it != values.constEnd()) {
            if (const auto raw = readFiniteDouble(it.value())) {
                const qreal clamped = qBound(EditorSettingDefaults::BackgroundOpacityMin, *raw,
                                             EditorSettingDefaults::BackgroundOpacityMax);
                if (!qFuzzyCompare(1.0 + m_backgroundOpacity, 1.0 + clamped)) {
                    m_backgroundOpacity = clamped;
                    Q_EMIT backgroundOpacityChanged();
                }
            }
        }
    }
}

void EditorController::queueEditorSettingSave(QLatin1StringView key)
{
    m_editorSettingsRetryCount = 0;
    m_pendingEditorSettingKeys.insert(QString(key));
    m_editorSettingsSaveTimer.start(EditorSettingsSaveDebounceMs);
}

QJsonObject EditorController::buildEditorSettingsPatch(const QSet<QString>& keys) const
{
    QJsonObject patch;
    if (keys.contains(QString(EditorSettingKeys::GridSnappingEnabled))) {
        patch.insert(QString(EditorSettingKeys::GridSnappingEnabled), m_snappingService->gridSnappingEnabled());
    }
    if (keys.contains(QString(EditorSettingKeys::EdgeSnappingEnabled))) {
        patch.insert(QString(EditorSettingKeys::EdgeSnappingEnabled), m_snappingService->edgeSnappingEnabled());
    }
    if (keys.contains(QString(EditorSettingKeys::SnapIntervalX))) {
        patch.insert(QString(EditorSettingKeys::SnapIntervalX), m_snappingService->snapIntervalX());
    }
    if (keys.contains(QString(EditorSettingKeys::SnapIntervalY))) {
        patch.insert(QString(EditorSettingKeys::SnapIntervalY), m_snappingService->snapIntervalY());
    }
    if (keys.contains(QString(EditorSettingKeys::SnapOverrideModifier))) {
        patch.insert(QString(EditorSettingKeys::SnapOverrideModifier), m_snapOverrideModifier);
    }
    if (keys.contains(QString(EditorSettingKeys::DuplicateShortcut))) {
        patch.insert(QString(EditorSettingKeys::DuplicateShortcut), m_editorDuplicateShortcut);
    }
    if (keys.contains(QString(EditorSettingKeys::SplitHorizontalShortcut))) {
        patch.insert(QString(EditorSettingKeys::SplitHorizontalShortcut), m_editorSplitHorizontalShortcut);
    }
    if (keys.contains(QString(EditorSettingKeys::SplitVerticalShortcut))) {
        patch.insert(QString(EditorSettingKeys::SplitVerticalShortcut), m_editorSplitVerticalShortcut);
    }
    if (keys.contains(QString(EditorSettingKeys::FillShortcut))) {
        patch.insert(QString(EditorSettingKeys::FillShortcut), m_editorFillShortcut);
    }
    if (keys.contains(QString(EditorSettingKeys::FillOnDropEnabled))) {
        patch.insert(QString(EditorSettingKeys::FillOnDropEnabled), m_fillOnDropEnabled);
    }
    if (keys.contains(QString(EditorSettingKeys::FillOnDropModifier))) {
        patch.insert(QString(EditorSettingKeys::FillOnDropModifier), m_fillOnDropModifier);
    }
    if (keys.contains(QString(EditorSettingKeys::BackgroundOpacity))) {
        patch.insert(QString(EditorSettingKeys::BackgroundOpacity), m_backgroundOpacity);
    }
    return patch;
}

void EditorController::flushEditorSettings()
{
    m_editorSettingsSaveTimer.stop();
    if (m_pendingEditorSettingKeys.isEmpty()) {
        return;
    }
    if (!m_ipcClient || !m_ipcClient->isConnected()) {
        return;
    }

    const QSet<QString> sentKeys = std::exchange(m_pendingEditorSettingKeys, {});
    const QJsonObject patch = buildEditorSettingsPatch(sentKeys);
    if (patch.isEmpty()) {
        return;
    }
    for (const QString& key : sentKeys) {
        m_inFlightEditorSettingCounts[key] += 1;
    }

    m_ipcClient->call(PhosphorPlacementIpc::Target::Settings, QLatin1StringView("set"), QJsonArray{patch}, this,
                      [this, sentKeys](const PhosphorIpc::IpcReply& reply) {
                          for (const QString& key : sentKeys) {
                              const auto it = m_inFlightEditorSettingCounts.find(key);
                              if (it != m_inFlightEditorSettingCounts.end()) {
                                  if (--(*it) <= 0) {
                                      m_inFlightEditorSettingCounts.erase(it);
                                  }
                              }
                          }
                          if (!reply.isError()) {
                              m_editorSettingsRetryCount = 0;
                              return;
                          }
                          qCWarning(lcMullion) << "settings.set failed:" << reply.errorCode << reply.errorMessage;
                          if (reply.fromClient) {
                              m_pendingEditorSettingKeys.unite(sentKeys);
                              if (m_ipcClient && m_ipcClient->isConnected()
                                  && m_editorSettingsRetryCount < MaxEditorSettingsWriteRetries) {
                                  ++m_editorSettingsRetryCount;
                                  const int delayMs = EditorSettingsSaveDebounceMs << (m_editorSettingsRetryCount - 1);
                                  if (!m_editorSettingsSaveTimer.isActive()) {
                                      m_editorSettingsSaveTimer.start(delayMs);
                                  }
                              }
                          } else {
                              // Host rejected the patch (e.g. INVALID_ARG, WRITE_FAILED,
                              // LOCKED, NO_KEY): resync from host so local state does not
                              // stay permanently diverged.
                              m_editorSettingsRetryCount = 0;
                              refreshEditorSettings();
                          }
                      });
}

void EditorController::refreshTemplatePreviewVertical()
{
    const bool vertical = resolveTemplatePreviewVertical();
    if (m_templatePreviewVertical != vertical) {
        m_templatePreviewVertical = vertical;
        Q_EMIT templatePreviewVerticalChanged();
    }
}

bool EditorController::templatePreviewVertical() const
{
    return resolveTemplatePreviewVertical();
}

bool EditorController::resolveTemplatePreviewVertical() const
{
    QString screenId = m_targetScreen;
    if (screenId.isEmpty()) {
        if (QScreen* primary = QGuiApplication::primaryScreen()) {
            screenId = PhosphorScreens::ScreenIdentity::identifierFor(primary);
        }
    }

    QString stripAxis;
    bool matched = false;
    if (!screenId.isEmpty()) {
        const bool isVirtual = PhosphorIdentity::VirtualScreenId::isVirtual(screenId);
        const QStringList variants =
            isVirtual ? QStringList{screenId} : PhosphorScreens::ScreenIdentity::variantsFor(screenId);
        for (const CachedScreen& info : std::as_const(m_cachedScreens)) {
            if (!isVirtual
                && (variants.contains(info.screen) || (!info.output.isEmpty() && variants.contains(info.output)))) {
                stripAxis = info.stripAxis;
                matched = true;
                break;
            }
            if (isVirtual) {
                for (const CachedScreenPart& part : info.parts) {
                    if (part.screen == screenId) {
                        stripAxis = part.stripAxis.isEmpty() ? info.stripAxis : part.stripAxis;
                        matched = true;
                        break;
                    }
                }
                if (matched) {
                    break;
                }
            }
        }
    }
    if (m_targetScreen.isEmpty() && !matched && !m_cachedScreens.isEmpty()) {
        for (const CachedScreen& info : std::as_const(m_cachedScreens)) {
            if (info.primary) {
                stripAxis = info.stripAxis;
                break;
            }
        }
    }

    if (stripAxis == PhosphorPlacementIpc::StripAxis::Vertical) {
        return true;
    }
    if (stripAxis == PhosphorPlacementIpc::StripAxis::Horizontal) {
        return false;
    }

    const QSize size = targetScreenSize();
    return PhosphorProtocol::autoScrollAxisFor(size.width(), size.height()) == PhosphorProtocol::ScrollAxis::Vertical;
}

} // namespace Mullion
