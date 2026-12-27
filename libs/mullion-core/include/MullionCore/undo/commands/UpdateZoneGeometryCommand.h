// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"
#include "CommandId.h"

#include <QRectF>
#include <QString>

namespace Mullion {

class MULLIONCORE_EXPORT UpdateZoneGeometryCommand : public BaseZoneCommand
{
public:
    explicit UpdateZoneGeometryCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                       const QRectF& oldGeometry, const QRectF& newGeometry,
                                       const QString& text = QString(), QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return CommandId::UpdateGeometry;
    }
    bool mergeWith(const QUndoCommand* other) override;

private:
    QString m_zoneId;
    QRectF m_oldGeometry;
    QRectF m_newGeometry;
};

} // namespace Mullion
