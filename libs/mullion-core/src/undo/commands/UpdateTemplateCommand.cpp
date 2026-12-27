// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/UpdateTemplateCommand.h>

#include <MullionCore/EditorTemplateModel.h>

namespace Mullion {

UpdateTemplateCommand::UpdateTemplateCommand(QPointer<EditorTemplateModel> model, const QVariantMap& oldState,
                                             const QVariantMap& newState, const QString& text, const QString& mergeKey,
                                             QUndoCommand* parent)
    : QUndoCommand(text, parent)
    , m_model(model)
    , m_oldState(oldState)
    , m_newState(newState)
    , m_mergeKey(mergeKey)
{
}

void UpdateTemplateCommand::undo()
{
    if (m_model) {
        m_model->applyState(m_oldState);
    }
}

void UpdateTemplateCommand::redo()
{
    if (m_model) {
        m_model->applyState(m_newState);
    }
}

bool UpdateTemplateCommand::mergeWith(const QUndoCommand* other)
{
    if (!other || other->id() != id()) {
        return false;
    }
    const auto* cmd = static_cast<const UpdateTemplateCommand*>(other);
    if (m_mergeKey.isEmpty() || cmd->m_mergeKey != m_mergeKey) {
        return false;
    }
    m_newState = cmd->m_newState;
    if (m_newState == m_oldState) {
        setObsolete(true);
    }
    return true;
}

} // namespace Mullion
