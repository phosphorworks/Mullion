// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/UpdateVisibilityCommand.h>

#include <MullionCore/EditorController.h>

#include <PhosphorZones/LayoutUtils.h>

#include <QCoreApplication>

namespace Mullion {

UpdateVisibilityCommand::UpdateVisibilityCommand(QPointer<EditorController> editorController,
                                                 const QStringList& oldScreens, const QStringList& newScreens,
                                                 const QList<int>& oldDesktops, const QList<int>& newDesktops,
                                                 const QStringList& oldActivities, const QStringList& newActivities,
                                                 const QString& text, QUndoCommand* parent)
    : QUndoCommand(text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Change Zone Visibility") : text,
                   parent)
    , m_editorController(editorController)
    , m_oldScreens(oldScreens)
    , m_newScreens(newScreens)
    , m_oldDesktops(oldDesktops)
    , m_newDesktops(newDesktops)
    , m_oldActivities(oldActivities)
    , m_newActivities(newActivities)
{
}

void UpdateVisibilityCommand::renumberDesktops(const std::function<int(int)>& settingTarget)
{
    m_oldDesktops = PhosphorZones::LayoutUtils::renumberAllowedDesktopList(m_oldDesktops, settingTarget);
    m_newDesktops = PhosphorZones::LayoutUtils::renumberAllowedDesktopList(m_newDesktops, settingTarget);
}

void UpdateVisibilityCommand::undo()
{
    if (!m_editorController) {
        return;
    }
    m_editorController->setAllowedScreensDirect(m_oldScreens);
    m_editorController->setAllowedDesktopsDirect(m_oldDesktops);
    m_editorController->setAllowedActivitiesDirect(m_oldActivities);
}

void UpdateVisibilityCommand::redo()
{
    if (!m_editorController) {
        return;
    }
    m_editorController->setAllowedScreensDirect(m_newScreens);
    m_editorController->setAllowedDesktopsDirect(m_newDesktops);
    m_editorController->setAllowedActivitiesDirect(m_newActivities);
}

} // namespace Mullion
