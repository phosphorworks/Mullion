// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QPointer>
#include <QUndoCommand>

namespace Mullion {

class EditorController;

class MULLIONCORE_EXPORT UpdateFullScreenGeometryCommand : public QUndoCommand
{
public:
    explicit UpdateFullScreenGeometryCommand(QPointer<EditorController> editorController, bool oldValue, bool newValue,
                                             const QString& text = QString(), QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    QPointer<EditorController> m_editorController;
    bool m_oldValue;
    bool m_newValue;
};

} // namespace Mullion
