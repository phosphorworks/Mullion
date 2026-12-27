// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/ClearAllZonesCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

ClearAllZonesCommand::ClearAllZonesCommand(QPointer<ZoneManager> zoneManager, const QVariantList& oldZones,
                                           const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(zoneManager,
                      text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Clear All Zones") : text, parent)
    , m_oldZones(oldZones)
{
}

void ClearAllZonesCommand::undo()
{
    if (!m_zoneManager) {
        return;
    }
    m_zoneManager->restoreZones(m_oldZones);
}

void ClearAllZonesCommand::redo()
{
    if (!m_zoneManager) {
        return;
    }
    m_zoneManager->clearAllZones();
}

} // namespace Mullion
