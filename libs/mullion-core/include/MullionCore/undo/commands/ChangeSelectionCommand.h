// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QPointer>
#include <QStringList>
#include <QUndoCommand>

namespace Mullion {

class EditorController;

class MULLIONCORE_EXPORT ChangeSelectionCommand : public QUndoCommand
{
public:
    explicit ChangeSelectionCommand(QPointer<EditorController> controller, const QStringList& oldSelection,
                                    const QStringList& newSelection, const QString& text = QString());

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override;
    bool mergeWith(const QUndoCommand* other) override;

private:
    QPointer<EditorController> m_controller;
    QStringList m_oldSelection;
    QStringList m_newSelection;
    bool m_firstRedo = true;
};

} // namespace Mullion
