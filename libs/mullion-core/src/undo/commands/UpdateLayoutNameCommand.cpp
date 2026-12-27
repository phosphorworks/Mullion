// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/UpdateLayoutNameCommand.h>

#include <MullionCore/EditorController.h>

#include <QCoreApplication>

namespace Mullion {

UpdateLayoutNameCommand::UpdateLayoutNameCommand(QPointer<EditorController> editorController, const QString& oldName,
                                                 const QString& newName, const QString& text, QUndoCommand* parent)
    : QUndoCommand(text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Rename Layout") : text, parent)
    , m_editorController(editorController)
    , m_oldName(oldName)
    , m_newName(newName)
{
}

void UpdateLayoutNameCommand::undo()
{
    if (!m_editorController) {
        return;
    }
    m_editorController->setLayoutNameDirect(m_oldName);
}

void UpdateLayoutNameCommand::redo()
{
    if (!m_editorController) {
        return;
    }
    m_editorController->setLayoutNameDirect(m_newName);
}

bool UpdateLayoutNameCommand::mergeWith(const QUndoCommand* other)
{
    if (!other || other->id() != id()) {
        return false;
    }
    const auto* cmd = static_cast<const UpdateLayoutNameCommand*>(other);
    m_newName = cmd->m_newName;
    return true;
}

} // namespace Mullion
