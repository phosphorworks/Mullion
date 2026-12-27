// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/FillZoneCommand.h>

#include <QCoreApplication>

namespace Mullion {

FillZoneCommand::FillZoneCommand(QPointer<ZoneManager> zoneManager, const ZoneGeometrySnapshot& oldGeometry,
                                 const ZoneGeometrySnapshot& newGeometry, const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(zoneManager, text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Fill Zone") : text,
                      parent)
    , m_oldGeometry(oldGeometry)
    , m_newGeometry(newGeometry)
{
}

void FillZoneCommand::undo()
{
    if (!validateZoneExists(m_oldGeometry.zoneId)) {
        return;
    }
    m_zoneManager->restoreGeometrySnapshot(m_oldGeometry);
}

void FillZoneCommand::redo()
{
    if (!validateZoneExists(m_newGeometry.zoneId)) {
        return;
    }
    m_zoneManager->restoreGeometrySnapshot(m_newGeometry);
}

} // namespace Mullion
