// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QList>
#include <QPointer>
#include <QStringList>
#include <QUndoCommand>

#include <functional>

namespace Mullion {

class EditorController;

class MULLIONCORE_EXPORT UpdateVisibilityCommand : public QUndoCommand
{
public:
    explicit UpdateVisibilityCommand(QPointer<EditorController> editorController, const QStringList& oldScreens,
                                     const QStringList& newScreens, const QList<int>& oldDesktops,
                                     const QList<int>& newDesktops, const QStringList& oldActivities,
                                     const QStringList& newActivities, const QString& text = QString(),
                                     QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;

    void renumberDesktops(const std::function<int(int)>& settingTarget);

    [[nodiscard]] QList<int> oldDesktops() const
    {
        return m_oldDesktops;
    }
    [[nodiscard]] QList<int> newDesktops() const
    {
        return m_newDesktops;
    }

private:
    QPointer<EditorController> m_editorController;
    QStringList m_oldScreens;
    QStringList m_newScreens;
    QList<int> m_oldDesktops;
    QList<int> m_newDesktops;
    QStringList m_oldActivities;
    QStringList m_newActivities;
};

} // namespace Mullion
