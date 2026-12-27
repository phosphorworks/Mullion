// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"

#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace Mullion {

class MULLIONCORE_EXPORT DeleteZoneWithFillCommand : public BaseZoneCommand
{
public:
    explicit DeleteZoneWithFillCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                       const QVariantMap& deletedZoneData, const QVariantList& oldZones,
                                       const QVariantList& newZones, const QString& text,
                                       QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    QString m_zoneId;
    QVariantMap m_deletedZoneData;
    QVariantList m_oldZones;
    QVariantList m_newZones;
};

} // namespace Mullion
