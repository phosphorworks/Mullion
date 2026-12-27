// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/BaseZoneCommand.h>

#include "../../Logging.h"

#include <MullionCore/ZoneManager.h>

namespace Mullion {

BaseZoneCommand::BaseZoneCommand(QPointer<ZoneManager> zoneManager, const QString& text, QUndoCommand* parent)
    : QUndoCommand(text, parent)
    , m_zoneManager(zoneManager)
{
}

bool BaseZoneCommand::validateZoneExists(const QString& zoneId) const
{
    if (!m_zoneManager || zoneId.isEmpty()) {
        return false;
    }
    const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
    if (zone.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found:" << zoneId;
        return false;
    }
    return true;
}

QVariantMap BaseZoneCommand::getValidatedZone(const QString& zoneId) const
{
    if (!m_zoneManager || zoneId.isEmpty()) {
        return QVariantMap();
    }
    const QVariantMap zone = m_zoneManager->getZoneById(zoneId);
    if (zone.isEmpty()) {
        qCWarning(lcMullion) << "Zone not found:" << zoneId;
    }
    return zone;
}

} // namespace Mullion
