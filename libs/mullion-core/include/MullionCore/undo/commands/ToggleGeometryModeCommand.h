// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QPointer>
#include <QRectF>
#include <QString>
#include <QUndoCommand>

namespace Mullion {

class EditorController;

class MULLIONCORE_EXPORT ToggleGeometryModeCommand : public QUndoCommand
{
public:
    explicit ToggleGeometryModeCommand(QPointer<EditorController> editorController, const QString& zoneId, int oldMode,
                                       int newMode, const QRectF& oldRelativeGeo, const QRectF& newRelativeGeo,
                                       const QRectF& oldFixedGeo, const QRectF& newFixedGeo,
                                       const QString& text = QString(), QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    QPointer<EditorController> m_editorController;
    QString m_zoneId;
    int m_oldMode;
    int m_newMode;
    QRectF m_oldRelativeGeo;
    QRectF m_newRelativeGeo;
    QRectF m_oldFixedGeo;
    QRectF m_newFixedGeo;
};

} // namespace Mullion
