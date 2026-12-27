// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "CommandId.h"
#include "mullioncore_export.h"

#include <QPointer>
#include <QUndoCommand>

namespace Mullion {

class EditorController;

class MULLIONCORE_EXPORT UpdateGapOverrideCommand : public QUndoCommand
{
public:
    enum class GapType {
        ZonePadding,
        OuterGap,
        OuterGapTop,
        OuterGapBottom,
        OuterGapLeft,
        OuterGapRight,
        UsePerSideOuterGap,
        OverlayDisplayMode,
        AspectRatioClass
    };

    explicit UpdateGapOverrideCommand(QPointer<EditorController> editorController, GapType type, int oldValue,
                                      int newValue, const QString& text = QString(), QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return CommandId::UpdateGapOverride;
    }
    bool mergeWith(const QUndoCommand* other) override;

private:
    void applyValue(int value);

    QPointer<EditorController> m_editorController;
    GapType m_type;
    int m_oldValue;
    int m_newValue;
};

} // namespace Mullion
