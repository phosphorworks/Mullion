// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"

#include <QString>

namespace Mullion {

class MULLIONCORE_EXPORT UpdateZoneNameCommand : public BaseZoneCommand
{
public:
    explicit UpdateZoneNameCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId, const QString& oldName,
                                   const QString& newName, const QString& text = QString(),
                                   QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    QString m_zoneId;
    QString m_oldName;
    QString m_newName;
};

} // namespace Mullion
