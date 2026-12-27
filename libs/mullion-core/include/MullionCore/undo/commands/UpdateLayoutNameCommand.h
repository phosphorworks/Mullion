// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "CommandId.h"
#include "mullioncore_export.h"

#include <QPointer>
#include <QString>
#include <QUndoCommand>

namespace Mullion {

class EditorController;

class MULLIONCORE_EXPORT UpdateLayoutNameCommand : public QUndoCommand
{
public:
    explicit UpdateLayoutNameCommand(QPointer<EditorController> editorController, const QString& oldName,
                                     const QString& newName, const QString& text = QString(),
                                     QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return CommandId::UpdateLayoutName;
    }
    bool mergeWith(const QUndoCommand* other) override;

private:
    QPointer<EditorController> m_editorController;
    QString m_oldName;
    QString m_newName;
};

} // namespace Mullion
