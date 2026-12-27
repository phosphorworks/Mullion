// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/UpdateZoneNameCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

UpdateZoneNameCommand::UpdateZoneNameCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                             const QString& oldName, const QString& newName, const QString& text,
                                             QUndoCommand* parent)
    : BaseZoneCommand(zoneManager, text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Rename Zone") : text,
                      parent)
    , m_zoneId(zoneId)
    , m_oldName(oldName)
    , m_newName(newName)
{
}

void UpdateZoneNameCommand::undo()
{
    if (!validateZoneExists(m_zoneId)) {
        return;
    }
    m_zoneManager->updateZoneName(m_zoneId, m_oldName);
}

void UpdateZoneNameCommand::redo()
{
    if (!validateZoneExists(m_zoneId)) {
        return;
    }
    m_zoneManager->updateZoneName(m_zoneId, m_newName);
}

} // namespace Mullion
