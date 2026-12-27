// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"

#include <QString>
#include <QVariantList>

namespace Mullion {

class MULLIONCORE_EXPORT ClearAllZonesCommand : public BaseZoneCommand
{
public:
    explicit ClearAllZonesCommand(QPointer<ZoneManager> zoneManager, const QVariantList& oldZones, const QString& text,
                                  QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    QVariantList m_oldZones;
};

} // namespace Mullion
