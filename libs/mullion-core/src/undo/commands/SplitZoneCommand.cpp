// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/SplitZoneCommand.h>

#include "../../Logging.h"

#include <MullionCore/ZoneManager.h>

#include <PhosphorZones/ZoneJsonKeys.h>

#include <QCoreApplication>
#include <QSet>

namespace Mullion {

SplitZoneCommand::SplitZoneCommand(QPointer<ZoneManager> zoneManager, const QString& originalZoneId,
                                   const QVariantMap& originalZoneData, const QVariantList& newZonesData,
                                   const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(zoneManager, text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Split Zone") : text,
                      parent)
    , m_originalZoneId(originalZoneId)
    , m_originalZoneData(originalZoneData)
    , m_newZonesData(newZonesData)
{
}

void SplitZoneCommand::undo()
{
    if (!m_zoneManager || m_originalZoneId.isEmpty() || m_originalZoneData.isEmpty()) {
        return;
    }

    if (!m_originalZoneData.contains(PhosphorZones::ZoneJsonKeys::Id)
        || !m_originalZoneData.contains(PhosphorZones::ZoneJsonKeys::X)
        || !m_originalZoneData.contains(PhosphorZones::ZoneJsonKeys::Y)
        || !m_originalZoneData.contains(PhosphorZones::ZoneJsonKeys::Width)
        || !m_originalZoneData.contains(PhosphorZones::ZoneJsonKeys::Height)) {
        qCWarning(lcMullion) << "Original zone data is invalid, missing required fields";
        return;
    }

    QVariantMap originalZone = m_originalZoneData;
    if (originalZone[PhosphorZones::ZoneJsonKeys::Id].toString() != m_originalZoneId) {
        originalZone[PhosphorZones::ZoneJsonKeys::Id] = m_originalZoneId;
    }

    const QVariantList currentZones = m_zoneManager->zones();
    QVariantList newZonesList;
    QSet<QString> newZoneIds;

    for (const QVariant& zoneVar : m_newZonesData) {
        if (!zoneVar.canConvert<QVariantMap>()) {
            continue;
        }
        const QString zoneId = zoneVar.toMap()[PhosphorZones::ZoneJsonKeys::Id].toString();
        if (!zoneId.isEmpty()) {
            newZoneIds.insert(zoneId);
        }
    }

    for (const QVariant& zoneVar : currentZones) {
        const QVariantMap zone = zoneVar.toMap();
        const QString zoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();
        if (!newZoneIds.contains(zoneId)) {
            newZonesList.append(zone);
        }
    }

    newZonesList.append(originalZone);
    m_zoneManager->restoreZones(newZonesList);
}

void SplitZoneCommand::redo()
{
    if (!m_zoneManager || m_originalZoneId.isEmpty() || m_newZonesData.isEmpty()) {
        return;
    }

    const QVariantList currentZones = m_zoneManager->zones();
    QSet<QString> replacedIds;
    replacedIds.insert(m_originalZoneId);
    for (const QVariant& zoneVar : m_newZonesData) {
        if (!zoneVar.canConvert<QVariantMap>()) {
            continue;
        }
        const QString id = zoneVar.toMap()[PhosphorZones::ZoneJsonKeys::Id].toString();
        if (!id.isEmpty()) {
            replacedIds.insert(id);
        }
    }

    QVariantList newZonesList;
    for (const QVariant& zoneVar : currentZones) {
        const QVariantMap zone = zoneVar.toMap();
        const QString zoneId = zone[PhosphorZones::ZoneJsonKeys::Id].toString();
        if (!replacedIds.contains(zoneId)) {
            newZonesList.append(zone);
        }
    }

    for (const QVariant& zoneVar : m_newZonesData) {
        if (!zoneVar.canConvert<QVariantMap>()) {
            qCWarning(lcMullion) << "Invalid zone data in split redo";
            continue;
        }
        newZonesList.append(zoneVar);
    }

    m_zoneManager->restoreZones(newZonesList);
}

} // namespace Mullion
