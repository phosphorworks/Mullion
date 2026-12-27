// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorGapsModel.h>

#include "helpers/VariantParsing.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorController.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/undo/commands/UpdateGapOverrideCommand.h>

#include <PhosphorProtocol/ServiceConstants.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QMetaType>

namespace Mullion {

EditorGapsModel::EditorGapsModel(EditorController* controller, QObject* parent)
    : QObject(parent)
    , m_controller(controller)
    , m_cachedGlobalZonePadding(GapDefaults::InnerGap)
    , m_cachedGlobalOuterGap(GapDefaults::OuterGap)
    , m_cachedGlobalOuterGapTop(GapDefaults::OuterGap)
    , m_cachedGlobalOuterGapBottom(GapDefaults::OuterGap)
    , m_cachedGlobalOuterGapLeft(GapDefaults::OuterGap)
    , m_cachedGlobalOuterGapRight(GapDefaults::OuterGap)
{
}

int EditorGapsModel::zonePadding() const
{
    return m_zonePadding;
}

int EditorGapsModel::outerGap() const
{
    return m_outerGap;
}

bool EditorGapsModel::hasZonePaddingOverride() const
{
    return m_zonePadding >= 0;
}

bool EditorGapsModel::hasOuterGapOverride() const
{
    return m_outerGap >= 0;
}

int EditorGapsModel::globalZonePadding() const
{
    return m_cachedGlobalZonePadding;
}

int EditorGapsModel::globalOuterGap() const
{
    return m_cachedGlobalOuterGap;
}

int EditorGapsModel::zonePaddingMax()
{
    return GapDefaults::MaxGap;
}

int EditorGapsModel::outerGapMax()
{
    return GapDefaults::MaxGap;
}

int EditorGapsModel::clampOverride(int value, int maxValue)
{
    if (value < 0) {
        return -1;
    }
    return qMin(value, maxValue);
}

void EditorGapsModel::setZonePadding(int padding)
{
    padding = clampOverride(padding, zonePaddingMax());
    if (m_zonePadding != padding && m_controller && m_controller->undoController()) {
        auto* cmd = new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::ZonePadding,
                                                 m_zonePadding, padding);
        m_controller->undoController()->push(cmd);
    }
}

void EditorGapsModel::setZonePaddingDirect(int padding)
{
    padding = clampOverride(padding, zonePaddingMax());
    if (m_zonePadding != padding) {
        m_zonePadding = padding;
        if (m_controller) {
            m_controller->markUnsaved();
        }
        Q_EMIT zonePaddingChanged();
    }
}

void EditorGapsModel::setOuterGap(int gap)
{
    gap = clampOverride(gap, outerGapMax());
    if (m_outerGap != gap && m_controller && m_controller->undoController()) {
        auto* cmd =
            new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::OuterGap, m_outerGap, gap);
        m_controller->undoController()->push(cmd);
    }
}

void EditorGapsModel::setOuterGapDirect(int gap)
{
    gap = clampOverride(gap, outerGapMax());
    if (m_outerGap != gap) {
        m_outerGap = gap;
        if (m_controller) {
            m_controller->markUnsaved();
        }
        Q_EMIT outerGapChanged();
    }
}

bool EditorGapsModel::usePerSideOuterGap() const
{
    return m_usePerSideOuterGap;
}

int EditorGapsModel::outerGapTop() const
{
    return m_outerGapTop;
}

int EditorGapsModel::outerGapBottom() const
{
    return m_outerGapBottom;
}

int EditorGapsModel::outerGapLeft() const
{
    return m_outerGapLeft;
}

int EditorGapsModel::outerGapRight() const
{
    return m_outerGapRight;
}

bool EditorGapsModel::globalUsePerSideOuterGap() const
{
    return m_cachedGlobalUsePerSideOuterGap;
}

int EditorGapsModel::globalOuterGapTop() const
{
    return m_cachedGlobalOuterGapTop;
}

int EditorGapsModel::globalOuterGapBottom() const
{
    return m_cachedGlobalOuterGapBottom;
}

int EditorGapsModel::globalOuterGapLeft() const
{
    return m_cachedGlobalOuterGapLeft;
}

int EditorGapsModel::globalOuterGapRight() const
{
    return m_cachedGlobalOuterGapRight;
}

void EditorGapsModel::setUsePerSideOuterGap(bool enabled)
{
    if (m_usePerSideOuterGap != enabled && m_controller && m_controller->undoController()) {
        auto* cmd = new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::UsePerSideOuterGap,
                                                 m_usePerSideOuterGap ? 1 : 0, enabled ? 1 : 0);
        m_controller->undoController()->push(cmd);
    }
}

void EditorGapsModel::setUsePerSideOuterGapDirect(bool enabled)
{
    if (m_usePerSideOuterGap != enabled) {
        m_usePerSideOuterGap = enabled;
        if (m_controller) {
            m_controller->markUnsaved();
        }
        Q_EMIT outerGapChanged();
    }
}

void EditorGapsModel::setOuterGapTop(int gap)
{
    gap = clampOverride(gap, outerGapMax());
    if (m_outerGapTop != gap && m_controller && m_controller->undoController()) {
        auto* cmd = new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::OuterGapTop,
                                                 m_outerGapTop, gap);
        m_controller->undoController()->push(cmd);
    }
}

void EditorGapsModel::setOuterGapTopDirect(int gap)
{
    gap = clampOverride(gap, outerGapMax());
    if (m_outerGapTop != gap) {
        m_outerGapTop = gap;
        if (m_controller) {
            m_controller->markUnsaved();
        }
        Q_EMIT outerGapChanged();
    }
}

void EditorGapsModel::setOuterGapBottom(int gap)
{
    gap = clampOverride(gap, outerGapMax());
    if (m_outerGapBottom != gap && m_controller && m_controller->undoController()) {
        auto* cmd = new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::OuterGapBottom,
                                                 m_outerGapBottom, gap);
        m_controller->undoController()->push(cmd);
    }
}

void EditorGapsModel::setOuterGapBottomDirect(int gap)
{
    gap = clampOverride(gap, outerGapMax());
    if (m_outerGapBottom != gap) {
        m_outerGapBottom = gap;
        if (m_controller) {
            m_controller->markUnsaved();
        }
        Q_EMIT outerGapChanged();
    }
}

void EditorGapsModel::setOuterGapLeft(int gap)
{
    gap = clampOverride(gap, outerGapMax());
    if (m_outerGapLeft != gap && m_controller && m_controller->undoController()) {
        auto* cmd = new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::OuterGapLeft,
                                                 m_outerGapLeft, gap);
        m_controller->undoController()->push(cmd);
    }
}

void EditorGapsModel::setOuterGapLeftDirect(int gap)
{
    gap = clampOverride(gap, outerGapMax());
    if (m_outerGapLeft != gap) {
        m_outerGapLeft = gap;
        if (m_controller) {
            m_controller->markUnsaved();
        }
        Q_EMIT outerGapChanged();
    }
}

void EditorGapsModel::setOuterGapRight(int gap)
{
    gap = clampOverride(gap, outerGapMax());
    if (m_outerGapRight != gap && m_controller && m_controller->undoController()) {
        auto* cmd = new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::OuterGapRight,
                                                 m_outerGapRight, gap);
        m_controller->undoController()->push(cmd);
    }
}

void EditorGapsModel::setOuterGapRightDirect(int gap)
{
    gap = clampOverride(gap, outerGapMax());
    if (m_outerGapRight != gap) {
        m_outerGapRight = gap;
        if (m_controller) {
            m_controller->markUnsaved();
        }
        Q_EMIT outerGapChanged();
    }
}

void EditorGapsModel::clearZonePaddingOverride()
{
    setZonePadding(-1);
}

void EditorGapsModel::clearOuterGapOverride()
{
    const bool hasAnyOverride = m_outerGap != -1 || m_usePerSideOuterGap || m_outerGapTop != -1
        || m_outerGapBottom != -1 || m_outerGapLeft != -1 || m_outerGapRight != -1;
    if (!hasAnyOverride || !m_controller || !m_controller->undoController()) {
        return;
    }

    UndoController* undo = m_controller->undoController();
    undo->beginMacro(tr("Clear Edge Gap Override"));
    if (m_outerGap != -1) {
        undo->push(
            new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::OuterGap, m_outerGap, -1));
    }
    if (m_usePerSideOuterGap) {
        undo->push(
            new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::UsePerSideOuterGap, 1, 0));
    }
    if (m_outerGapTop != -1) {
        undo->push(new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::OuterGapTop,
                                                m_outerGapTop, -1));
    }
    if (m_outerGapBottom != -1) {
        undo->push(new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::OuterGapBottom,
                                                m_outerGapBottom, -1));
    }
    if (m_outerGapLeft != -1) {
        undo->push(new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::OuterGapLeft,
                                                m_outerGapLeft, -1));
    }
    if (m_outerGapRight != -1) {
        undo->push(new UpdateGapOverrideCommand(m_controller, UpdateGapOverrideCommand::GapType::OuterGapRight,
                                                m_outerGapRight, -1));
    }
    undo->endMacro();
}

void EditorGapsModel::resetOverrides()
{
    const bool paddingChanged = (m_zonePadding != -1);
    const bool outerChanged = (m_outerGap != -1) || m_usePerSideOuterGap || (m_outerGapTop != -1)
        || (m_outerGapBottom != -1) || (m_outerGapLeft != -1) || (m_outerGapRight != -1);

    m_zonePadding = -1;
    m_outerGap = -1;
    m_usePerSideOuterGap = false;
    m_outerGapTop = -1;
    m_outerGapBottom = -1;
    m_outerGapLeft = -1;
    m_outerGapRight = -1;

    if (paddingChanged) {
        Q_EMIT zonePaddingChanged();
    }
    if (outerChanged) {
        Q_EMIT outerGapChanged();
    }
}

void EditorGapsModel::loadFromJson(const QJsonObject& layoutObj)
{
    const int oldZonePadding = m_zonePadding;
    const int oldOuterGap = m_outerGap;
    const bool oldUsePerSide = m_usePerSideOuterGap;
    const int oldOuterGapTop = m_outerGapTop;
    const int oldOuterGapBottom = m_outerGapBottom;
    const int oldOuterGapLeft = m_outerGapLeft;
    const int oldOuterGapRight = m_outerGapRight;

    const auto readOverride = [&layoutObj](QLatin1String key) {
        if (!layoutObj.contains(key)) {
            return -1;
        }
        return clampOverride(layoutObj[key].toInt(-1), GapDefaults::MaxGap);
    };

    m_zonePadding = readOverride(PhosphorZones::ZoneJsonKeys::ZonePadding);
    m_outerGap = readOverride(PhosphorZones::ZoneJsonKeys::OuterGap);
    m_usePerSideOuterGap = layoutObj[QLatin1String(PhosphorZones::ZoneJsonKeys::UsePerSideOuterGap)].toBool(false);
    m_outerGapTop = readOverride(PhosphorZones::ZoneJsonKeys::OuterGapTop);
    m_outerGapBottom = readOverride(PhosphorZones::ZoneJsonKeys::OuterGapBottom);
    m_outerGapLeft = readOverride(PhosphorZones::ZoneJsonKeys::OuterGapLeft);
    m_outerGapRight = readOverride(PhosphorZones::ZoneJsonKeys::OuterGapRight);

    if (m_zonePadding != oldZonePadding) {
        Q_EMIT zonePaddingChanged();
    }
    const bool outerChanged = (m_outerGap != oldOuterGap) || (m_usePerSideOuterGap != oldUsePerSide)
        || (m_outerGapTop != oldOuterGapTop) || (m_outerGapBottom != oldOuterGapBottom)
        || (m_outerGapLeft != oldOuterGapLeft) || (m_outerGapRight != oldOuterGapRight);
    if (outerChanged) {
        Q_EMIT outerGapChanged();
    }
}

void EditorGapsModel::writeToJson(QJsonObject& layoutObj) const
{
    if (m_zonePadding >= 0) {
        layoutObj[QLatin1String(PhosphorZones::ZoneJsonKeys::ZonePadding)] = m_zonePadding;
    }
    if (m_outerGap >= 0) {
        layoutObj[QLatin1String(PhosphorZones::ZoneJsonKeys::OuterGap)] = m_outerGap;
    }
    if (m_usePerSideOuterGap) {
        layoutObj[QLatin1String(PhosphorZones::ZoneJsonKeys::UsePerSideOuterGap)] = true;
        if (m_outerGapTop >= 0) {
            layoutObj[QLatin1String(PhosphorZones::ZoneJsonKeys::OuterGapTop)] = m_outerGapTop;
        }
        if (m_outerGapBottom >= 0) {
            layoutObj[QLatin1String(PhosphorZones::ZoneJsonKeys::OuterGapBottom)] = m_outerGapBottom;
        }
        if (m_outerGapLeft >= 0) {
            layoutObj[QLatin1String(PhosphorZones::ZoneJsonKeys::OuterGapLeft)] = m_outerGapLeft;
        }
        if (m_outerGapRight >= 0) {
            layoutObj[QLatin1String(PhosphorZones::ZoneJsonKeys::OuterGapRight)] = m_outerGapRight;
        }
    }
}

void EditorGapsModel::applyGlobalSettings(const QVariantMap& values)
{
    const auto readInt = [&](const QString& key, int fallback) {
        const auto it = values.constFind(key);
        if (it == values.constEnd()) {
            return fallback;
        }
        const auto parsed = VariantParsing::readExactInt(it.value());
        if (!parsed || *parsed < 0) {
            return fallback;
        }
        return qBound(0, *parsed, GapDefaults::MaxGap);
    };
    const auto readBool = [&](const QString& key, bool fallback) {
        const auto it = values.constFind(key);
        if (it == values.constEnd() || it.value().typeId() != QMetaType::Bool) {
            return fallback;
        }
        return it.value().toBool();
    };

    {
        const int newValue =
            readInt(QString(PhosphorProtocol::Service::SettingProperty::InnerGap), GapDefaults::InnerGap);
        if (m_cachedGlobalZonePadding != newValue) {
            m_cachedGlobalZonePadding = newValue;
            Q_EMIT globalZonePaddingChanged();
        }
    }

    {
        const int newValue =
            readInt(QString(PhosphorProtocol::Service::SettingProperty::OuterGap), GapDefaults::OuterGap);
        const bool newUsePerSide =
            readBool(QString(PhosphorProtocol::Service::SettingProperty::UsePerSideOuterGap), false);
        const int newTop =
            readInt(QString(PhosphorProtocol::Service::SettingProperty::OuterGapTop), GapDefaults::OuterGap);
        const int newBottom =
            readInt(QString(PhosphorProtocol::Service::SettingProperty::OuterGapBottom), GapDefaults::OuterGap);
        const int newLeft =
            readInt(QString(PhosphorProtocol::Service::SettingProperty::OuterGapLeft), GapDefaults::OuterGap);
        const int newRight =
            readInt(QString(PhosphorProtocol::Service::SettingProperty::OuterGapRight), GapDefaults::OuterGap);

        const bool changed = (m_cachedGlobalOuterGap != newValue) || (m_cachedGlobalUsePerSideOuterGap != newUsePerSide)
            || (m_cachedGlobalOuterGapTop != newTop) || (m_cachedGlobalOuterGapBottom != newBottom)
            || (m_cachedGlobalOuterGapLeft != newLeft) || (m_cachedGlobalOuterGapRight != newRight);

        m_cachedGlobalOuterGap = newValue;
        m_cachedGlobalUsePerSideOuterGap = newUsePerSide;
        m_cachedGlobalOuterGapTop = newTop;
        m_cachedGlobalOuterGapBottom = newBottom;
        m_cachedGlobalOuterGapLeft = newLeft;
        m_cachedGlobalOuterGapRight = newRight;

        if (changed) {
            Q_EMIT globalOuterGapChanged();
        }
    }
}

} // namespace Mullion
