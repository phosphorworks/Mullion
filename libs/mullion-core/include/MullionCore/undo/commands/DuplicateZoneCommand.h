// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"

#include <QString>
#include <QVariantMap>

namespace Mullion {

class MULLIONCORE_EXPORT DuplicateZoneCommand : public BaseZoneCommand
{
public:
    explicit DuplicateZoneCommand(QPointer<ZoneManager> zoneManager, const QString& sourceZoneId,
                                  const QString& duplicatedZoneId, const QVariantMap& duplicatedZoneData,
                                  const QString& text, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    QString m_sourceZoneId;
    QString m_duplicatedZoneId;
    QVariantMap m_duplicatedZoneData;
};

} // namespace Mullion
