// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/DeleteZoneWithFillCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

DeleteZoneWithFillCommand::DeleteZoneWithFillCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                                     const QVariantMap& deletedZoneData, const QVariantList& oldZones,
                                                     const QVariantList& newZones, const QString& text,
                                                     QUndoCommand* parent)
    : BaseZoneCommand(zoneManager, text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Delete Zone") : text,
                      parent)
    , m_zoneId(zoneId)
    , m_deletedZoneData(deletedZoneData)
    , m_oldZones(oldZones)
    , m_newZones(newZones)
{
}

void DeleteZoneWithFillCommand::undo()
{
    if (!m_zoneManager || m_oldZones.isEmpty()) {
        return;
    }
    m_zoneManager->restoreZones(m_oldZones);
}

void DeleteZoneWithFillCommand::redo()
{
    if (!m_zoneManager) {
        return;
    }
    if (m_newZones.isEmpty()) {
        m_zoneManager->clearAllZones();
        return;
    }
    m_zoneManager->restoreZones(m_newZones);
}

} // namespace Mullion
