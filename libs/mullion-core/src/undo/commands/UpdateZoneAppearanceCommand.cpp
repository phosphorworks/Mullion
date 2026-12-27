// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/UpdateZoneAppearanceCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

UpdateZoneAppearanceCommand::UpdateZoneAppearanceCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                                         const QString& propertyName, const QVariant& oldValue,
                                                         const QVariant& newValue, const QString& text,
                                                         QUndoCommand* parent)
    : BaseZoneCommand(zoneManager,
                      text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Change Zone Appearance") : text,
                      parent)
    , m_zoneId(zoneId)
    , m_propertyName(propertyName)
    , m_oldValue(oldValue)
    , m_newValue(newValue)
{
}

void UpdateZoneAppearanceCommand::undo()
{
    if (m_propertyName.isEmpty() || !validateZoneExists(m_zoneId)) {
        return;
    }
    m_zoneManager->updateZoneAppearance(m_zoneId, m_propertyName, m_oldValue);
}

void UpdateZoneAppearanceCommand::redo()
{
    if (m_propertyName.isEmpty() || !validateZoneExists(m_zoneId)) {
        return;
    }
    m_zoneManager->updateZoneAppearance(m_zoneId, m_propertyName, m_newValue);
}

bool UpdateZoneAppearanceCommand::mergeWith(const QUndoCommand* other)
{
    if (!other || other->id() != id()) {
        return false;
    }

    const auto* cmd = static_cast<const UpdateZoneAppearanceCommand*>(other);
    if (cmd->m_zoneId != m_zoneId || cmd->m_propertyName != m_propertyName) {
        return false;
    }

    m_newValue = cmd->m_newValue;
    return true;
}

} // namespace Mullion
