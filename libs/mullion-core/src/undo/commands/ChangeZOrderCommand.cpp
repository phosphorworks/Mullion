// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/ChangeZOrderCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

ChangeZOrderCommand::ChangeZOrderCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                         const QVariantList& oldZones, const QVariantList& newZones,
                                         const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(zoneManager,
                      text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Change Z-Order") : text, parent)
    , m_zoneId(zoneId)
    , m_oldZones(oldZones)
    , m_newZones(newZones)
{
}

void ChangeZOrderCommand::undo()
{
    if (!m_zoneManager || m_oldZones.isEmpty()) {
        return;
    }
    m_zoneManager->restoreZones(m_oldZones);
}

void ChangeZOrderCommand::redo()
{
    if (!m_zoneManager || m_newZones.isEmpty()) {
        return;
    }
    m_zoneManager->restoreZones(m_newZones);
}

bool ChangeZOrderCommand::mergeWith(const QUndoCommand* other)
{
    if (!other || other->id() != id()) {
        return false;
    }
    const auto* cmd = static_cast<const ChangeZOrderCommand*>(other);
    if (cmd->m_zoneId != m_zoneId) {
        return false;
    }
    m_newZones = cmd->m_newZones;
    return true;
}

} // namespace Mullion
