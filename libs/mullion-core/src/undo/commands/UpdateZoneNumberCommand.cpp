// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/UpdateZoneNumberCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

UpdateZoneNumberCommand::UpdateZoneNumberCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                                 int oldNumber, int newNumber, const QString& text,
                                                 QUndoCommand* parent)
    : BaseZoneCommand(zoneManager,
                      text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Change Zone Number") : text,
                      parent)
    , m_zoneId(zoneId)
    , m_oldNumber(oldNumber)
    , m_newNumber(newNumber)
{
}

void UpdateZoneNumberCommand::undo()
{
    if (!validateZoneExists(m_zoneId)) {
        return;
    }
    m_zoneManager->updateZoneNumber(m_zoneId, m_oldNumber);
}

void UpdateZoneNumberCommand::redo()
{
    if (!validateZoneExists(m_zoneId)) {
        return;
    }
    m_zoneManager->updateZoneNumber(m_zoneId, m_newNumber);
}

} // namespace Mullion
