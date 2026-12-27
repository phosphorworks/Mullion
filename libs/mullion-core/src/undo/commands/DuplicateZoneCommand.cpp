// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/DuplicateZoneCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

DuplicateZoneCommand::DuplicateZoneCommand(QPointer<ZoneManager> zoneManager, const QString& sourceZoneId,
                                           const QString& duplicatedZoneId, const QVariantMap& duplicatedZoneData,
                                           const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(zoneManager,
                      text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Duplicate Zone") : text, parent)
    , m_sourceZoneId(sourceZoneId)
    , m_duplicatedZoneId(duplicatedZoneId)
    , m_duplicatedZoneData(duplicatedZoneData)
{
}

void DuplicateZoneCommand::undo()
{
    if (!validateZoneExists(m_duplicatedZoneId)) {
        return;
    }
    m_zoneManager->deleteZone(m_duplicatedZoneId);
}

void DuplicateZoneCommand::redo()
{
    if (!m_zoneManager || m_duplicatedZoneId.isEmpty() || m_duplicatedZoneData.isEmpty()) {
        return;
    }
    if (!m_zoneManager->getZoneById(m_duplicatedZoneId).isEmpty()) {
        return;
    }
    m_zoneManager->addZoneFromMap(m_duplicatedZoneData, true);
}

} // namespace Mullion
