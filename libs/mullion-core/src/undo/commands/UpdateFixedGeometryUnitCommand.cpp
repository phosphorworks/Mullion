// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/UpdateFixedGeometryUnitCommand.h>

#include <MullionCore/EditorController.h>

#include <QCoreApplication>

namespace Mullion {

UpdateFixedGeometryUnitCommand::UpdateFixedGeometryUnitCommand(QPointer<EditorController> editorController,
                                                               bool oldValue, bool newValue, const QString& text,
                                                               QUndoCommand* parent)
    : QUndoCommand(text.isEmpty()
                       ? QCoreApplication::translate("Mullion::Undo", "Toggle Physical Pixels for Fixed Sizes")
                       : text,
                   parent)
    , m_editorController(editorController)
    , m_oldValue(oldValue)
    , m_newValue(newValue)
{
}

void UpdateFixedGeometryUnitCommand::undo()
{
    if (!m_editorController) {
        return;
    }
    m_editorController->setFixedGeometryInDevicePixelsDirect(m_oldValue);
}

void UpdateFixedGeometryUnitCommand::redo()
{
    if (!m_editorController) {
        return;
    }
    m_editorController->setFixedGeometryInDevicePixelsDirect(m_newValue);
}

} // namespace Mullion
