// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"

#include <MullionCore/ZoneManager.h>

#include <QString>

namespace Mullion {

class MULLIONCORE_EXPORT FillZoneCommand : public BaseZoneCommand
{
public:
    explicit FillZoneCommand(QPointer<ZoneManager> zoneManager, const ZoneGeometrySnapshot& oldGeometry,
                             const ZoneGeometrySnapshot& newGeometry, const QString& text,
                             QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    ZoneGeometrySnapshot m_oldGeometry;
    ZoneGeometrySnapshot m_newGeometry;
};

} // namespace Mullion
