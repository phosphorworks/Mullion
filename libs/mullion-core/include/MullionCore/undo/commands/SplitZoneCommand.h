// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"

#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace Mullion {

class MULLIONCORE_EXPORT SplitZoneCommand : public BaseZoneCommand
{
public:
    explicit SplitZoneCommand(QPointer<ZoneManager> zoneManager, const QString& originalZoneId,
                              const QVariantMap& originalZoneData, const QVariantList& newZonesData,
                              const QString& text, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    QString m_originalZoneId;
    QVariantMap m_originalZoneData;
    QVariantList m_newZonesData;
};

} // namespace Mullion
