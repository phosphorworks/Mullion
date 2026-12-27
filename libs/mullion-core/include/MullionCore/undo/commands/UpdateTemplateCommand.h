// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "CommandId.h"
#include "mullioncore_export.h"

#include <QPointer>
#include <QString>
#include <QUndoCommand>
#include <QVariantMap>

namespace Mullion {

class EditorTemplateModel;

class MULLIONCORE_EXPORT UpdateTemplateCommand : public QUndoCommand
{
public:
    UpdateTemplateCommand(QPointer<EditorTemplateModel> model, const QVariantMap& oldState, const QVariantMap& newState,
                          const QString& text, const QString& mergeKey = QString(), QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return CommandId::UpdateTemplate;
    }
    bool mergeWith(const QUndoCommand* other) override;

private:
    QPointer<EditorTemplateModel> m_model;
    QVariantMap m_oldState;
    QVariantMap m_newState;
    QString m_mergeKey;
};

} // namespace Mullion
