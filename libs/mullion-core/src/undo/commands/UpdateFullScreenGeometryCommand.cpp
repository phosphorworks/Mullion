// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/UpdateFullScreenGeometryCommand.h>

#include <MullionCore/EditorController.h>

#include <QCoreApplication>

namespace Mullion {

UpdateFullScreenGeometryCommand::UpdateFullScreenGeometryCommand(QPointer<EditorController> editorController,
                                                                 bool oldValue, bool newValue, const QString& text,
                                                                 QUndoCommand* parent)
    : QUndoCommand(text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Toggle Use Full Screen Area") : text,
                   parent)
    , m_editorController(editorController)
    , m_oldValue(oldValue)
    , m_newValue(newValue)
{
}

void UpdateFullScreenGeometryCommand::undo()
{
    if (!m_editorController) {
        return;
    }
    m_editorController->setUseFullScreenGeometryDirect(m_oldValue);
}

void UpdateFullScreenGeometryCommand::redo()
{
    if (!m_editorController) {
        return;
    }
    m_editorController->setUseFullScreenGeometryDirect(m_newValue);
}

} // namespace Mullion
