// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/ApplyTemplateCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

ApplyTemplateCommand::ApplyTemplateCommand(QPointer<ZoneManager> zoneManager, const QString& templateType,
                                           const QVariantList& oldZones, const QVariantList& newZones,
                                           const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(
          zoneManager,
          text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Apply Template: %1").arg(templateType) : text,
          parent)
    , m_templateType(templateType)
    , m_oldZones(oldZones)
    , m_newZones(newZones)
{
}

void ApplyTemplateCommand::undo()
{
    if (!m_zoneManager) {
        return;
    }
    if (m_oldZones.isEmpty()) {
        m_zoneManager->clearAllZones();
        return;
    }
    m_zoneManager->restoreZones(m_oldZones);
}

void ApplyTemplateCommand::redo()
{
    if (!m_zoneManager || m_newZones.isEmpty()) {
        return;
    }
    m_zoneManager->restoreZones(m_newZones);
}

} // namespace Mullion
