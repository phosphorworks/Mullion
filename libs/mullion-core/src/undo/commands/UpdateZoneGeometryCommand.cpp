// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/UpdateZoneGeometryCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

UpdateZoneGeometryCommand::UpdateZoneGeometryCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                                     const QRectF& oldGeometry, const QRectF& newGeometry,
                                                     const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(zoneManager, text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Move Zone") : text,
                      parent)
    , m_zoneId(zoneId)
    , m_oldGeometry(oldGeometry)
    , m_newGeometry(newGeometry)
{
}

void UpdateZoneGeometryCommand::undo()
{
    if (!validateZoneExists(m_zoneId)) {
        return;
    }
    m_zoneManager->beginBatchUpdate();
    m_zoneManager->updateZoneGeometry(m_zoneId, m_oldGeometry.x(), m_oldGeometry.y(), m_oldGeometry.width(),
                                      m_oldGeometry.height());
    m_zoneManager->endBatchUpdate();
}

void UpdateZoneGeometryCommand::redo()
{
    if (!validateZoneExists(m_zoneId)) {
        return;
    }
    m_zoneManager->beginBatchUpdate();
    m_zoneManager->updateZoneGeometry(m_zoneId, m_newGeometry.x(), m_newGeometry.y(), m_newGeometry.width(),
                                      m_newGeometry.height());
    m_zoneManager->endBatchUpdate();
}

bool UpdateZoneGeometryCommand::mergeWith(const QUndoCommand* other)
{
    if (!other || other->id() != id()) {
        return false;
    }

    const auto* cmd = static_cast<const UpdateZoneGeometryCommand*>(other);
    if (cmd->m_zoneId != m_zoneId) {
        return false;
    }

    m_newGeometry = cmd->m_newGeometry;
    return true;
}

} // namespace Mullion
