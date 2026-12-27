// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"
#include "CommandId.h"

#include <QRectF>
#include <QString>

namespace Mullion {

class MULLIONCORE_EXPORT UpdateFixedGeometryCommand : public BaseZoneCommand
{
public:
    explicit UpdateFixedGeometryCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                        const QRectF& oldFixed, const QRectF& newFixed, const QRectF& oldRelative,
                                        const QRectF& newRelative, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return CommandId::UpdateFixedGeometry;
    }
    bool mergeWith(const QUndoCommand* other) override;

private:
    void applyGeometry(const QRectF& fixed, const QRectF& relative);

    QString m_zoneId;
    QRectF m_oldFixed;
    QRectF m_newFixed;
    QRectF m_oldRelative;
    QRectF m_newRelative;
};

} // namespace Mullion
