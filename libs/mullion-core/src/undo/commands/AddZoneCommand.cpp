// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/AddZoneCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

AddZoneCommand::AddZoneCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId, const QVariantMap& zoneData,
                               const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(zoneManager, text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Add Zone") : text,
                      parent)
    , m_zoneId(zoneId)
    , m_zoneData(zoneData)
{
}

void AddZoneCommand::undo()
{
    if (!validateZoneExists(m_zoneId)) {
        return;
    }
    m_zoneManager->deleteZone(m_zoneId);
}

void AddZoneCommand::redo()
{
    if (!m_zoneManager || m_zoneId.isEmpty() || m_zoneData.isEmpty()) {
        return;
    }
    if (!m_zoneManager->getZoneById(m_zoneId).isEmpty()) {
        return;
    }
    m_zoneManager->addZoneFromMap(m_zoneData, true);
}

} // namespace Mullion
