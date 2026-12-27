// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/UpdateGapOverrideCommand.h>

#include <MullionCore/EditorController.h>
#include <MullionCore/EditorGapsModel.h>

#include <QCoreApplication>

namespace Mullion {

namespace {

QString defaultGapCommandText(UpdateGapOverrideCommand::GapType type)
{
    switch (type) {
    case UpdateGapOverrideCommand::GapType::ZonePadding:
        return QCoreApplication::translate("Mullion::Undo", "Change Zone Padding");
    case UpdateGapOverrideCommand::GapType::UsePerSideOuterGap:
        return QCoreApplication::translate("Mullion::Undo", "Toggle Per-Side Edge Gap");
    case UpdateGapOverrideCommand::GapType::OverlayDisplayMode:
        return QCoreApplication::translate("Mullion::Undo", "Change Overlay Style");
    case UpdateGapOverrideCommand::GapType::AspectRatioClass:
        return QCoreApplication::translate("Mullion::Undo", "Change Aspect Ratio");
    case UpdateGapOverrideCommand::GapType::OuterGap:
    case UpdateGapOverrideCommand::GapType::OuterGapTop:
    case UpdateGapOverrideCommand::GapType::OuterGapBottom:
    case UpdateGapOverrideCommand::GapType::OuterGapLeft:
    case UpdateGapOverrideCommand::GapType::OuterGapRight:
        return QCoreApplication::translate("Mullion::Undo", "Change Edge Gap");
    }
    return QCoreApplication::translate("Mullion::Undo", "Change Edge Gap");
}

} // namespace

UpdateGapOverrideCommand::UpdateGapOverrideCommand(QPointer<EditorController> editorController, GapType type,
                                                   int oldValue, int newValue, const QString& text,
                                                   QUndoCommand* parent)
    : QUndoCommand(text.isEmpty() ? defaultGapCommandText(type) : text, parent)
    , m_editorController(editorController)
    , m_type(type)
    , m_oldValue(oldValue)
    , m_newValue(newValue)
{
}

void UpdateGapOverrideCommand::undo()
{
    applyValue(m_oldValue);
}

void UpdateGapOverrideCommand::redo()
{
    applyValue(m_newValue);
}

void UpdateGapOverrideCommand::applyValue(int value)
{
    if (!m_editorController) {
        return;
    }

    EditorGapsModel* gaps = m_editorController->gaps();

    switch (m_type) {
    case GapType::ZonePadding:
        gaps->setZonePaddingDirect(value);
        break;
    case GapType::OuterGap:
        gaps->setOuterGapDirect(value);
        break;
    case GapType::OuterGapTop:
        gaps->setOuterGapTopDirect(value);
        break;
    case GapType::OuterGapBottom:
        gaps->setOuterGapBottomDirect(value);
        break;
    case GapType::OuterGapLeft:
        gaps->setOuterGapLeftDirect(value);
        break;
    case GapType::OuterGapRight:
        gaps->setOuterGapRightDirect(value);
        break;
    case GapType::UsePerSideOuterGap:
        gaps->setUsePerSideOuterGapDirect(static_cast<bool>(value));
        break;
    case GapType::OverlayDisplayMode:
        m_editorController->setOverlayDisplayModeDirect(value);
        break;
    case GapType::AspectRatioClass:
        m_editorController->setAspectRatioClassDirect(value);
        break;
    }
}

bool UpdateGapOverrideCommand::mergeWith(const QUndoCommand* other)
{
    if (!other || other->id() != id()) {
        return false;
    }
    const auto* cmd = static_cast<const UpdateGapOverrideCommand*>(other);
    if (cmd->m_type != m_type) {
        return false;
    }
    m_newValue = cmd->m_newValue;
    return true;
}

} // namespace Mullion
