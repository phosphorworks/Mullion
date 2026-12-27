// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"
#include "CommandId.h"

#include <QString>
#include <QVariantList>

namespace Mullion {

class MULLIONCORE_EXPORT ChangeZOrderCommand : public BaseZoneCommand
{
public:
    explicit ChangeZOrderCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId, const QVariantList& oldZones,
                                 const QVariantList& newZones, const QString& text, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return CommandId::ChangeZOrder;
    }
    bool mergeWith(const QUndoCommand* other) override;

private:
    QString m_zoneId;
    QVariantList m_oldZones;
    QVariantList m_newZones;
};

} // namespace Mullion
