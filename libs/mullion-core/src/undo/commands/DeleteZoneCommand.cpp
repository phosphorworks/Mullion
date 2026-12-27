// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/DeleteZoneCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

DeleteZoneCommand::DeleteZoneCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                     const QVariantMap& zoneData, const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(zoneManager, text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Delete Zone") : text,
                      parent)
    , m_zoneId(zoneId)
    , m_zoneData(zoneData)
    , m_zoneIndex(zoneManager ? zoneManager->findZoneIndex(zoneId) : -1)
{
}

void DeleteZoneCommand::undo()
{
    if (!m_zoneManager || m_zoneId.isEmpty() || m_zoneData.isEmpty()) {
        return;
    }
    m_zoneManager->addZoneFromMap(m_zoneData, true, m_zoneIndex);
}

void DeleteZoneCommand::redo()
{
    if (!validateZoneExists(m_zoneId)) {
        return;
    }
    m_zoneManager->deleteZone(m_zoneId);
}

} // namespace Mullion
