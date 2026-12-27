// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/ChangeSelectionCommand.h>

#include <MullionCore/EditorController.h>
#include <MullionCore/undo/commands/CommandId.h>

#include <QCoreApplication>

namespace Mullion {

ChangeSelectionCommand::ChangeSelectionCommand(QPointer<EditorController> controller, const QStringList& oldSelection,
                                               const QStringList& newSelection, const QString& text)
    : QUndoCommand(text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Change Selection") : text)
    , m_controller(controller)
    , m_oldSelection(oldSelection)
    , m_newSelection(newSelection)
{
}

void ChangeSelectionCommand::undo()
{
    if (!m_controller) {
        return;
    }
    m_controller->setSelectedZoneIdsDirect(m_oldSelection);
}

void ChangeSelectionCommand::redo()
{
    if (m_firstRedo) {
        m_firstRedo = false;
        return;
    }
    if (!m_controller) {
        return;
    }
    m_controller->setSelectedZoneIdsDirect(m_newSelection);
}

int ChangeSelectionCommand::id() const
{
    return CommandId::ChangeSelection;
}

bool ChangeSelectionCommand::mergeWith(const QUndoCommand* other)
{
    if (!other || other->id() != id()) {
        return false;
    }
    const auto* otherCmd = static_cast<const ChangeSelectionCommand*>(other);
    m_newSelection = otherCmd->m_newSelection;
    return true;
}

} // namespace Mullion
