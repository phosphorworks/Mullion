// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"

#include <MullionCore/ZoneManager.h>

#include <QString>
#include <QVector>

namespace Mullion {

class MULLIONCORE_EXPORT DividerResizeCommand : public BaseZoneCommand
{
public:
    using GeometryMap = QVector<ZoneGeometrySnapshot>;

    explicit DividerResizeCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId1, const QString& zoneId2,
                                  qreal newDividerX, qreal newDividerY, bool isVertical, GeometryMap&& oldGeometries,
                                  const QString& text, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    QString m_zoneId1;
    QString m_zoneId2;
    qreal m_newDividerX;
    qreal m_newDividerY;
    bool m_isVertical;
    GeometryMap m_oldGeometries;
};

} // namespace Mullion
