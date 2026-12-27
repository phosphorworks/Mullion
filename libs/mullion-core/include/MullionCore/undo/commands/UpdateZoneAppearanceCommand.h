// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"
#include "CommandId.h"

#include <QString>
#include <QVariant>

namespace Mullion {

class MULLIONCORE_EXPORT UpdateZoneAppearanceCommand : public BaseZoneCommand
{
public:
    explicit UpdateZoneAppearanceCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId,
                                         const QString& propertyName, const QVariant& oldValue,
                                         const QVariant& newValue, const QString& text = QString(),
                                         QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return CommandId::UpdateAppearance;
    }
    bool mergeWith(const QUndoCommand* other) override;

private:
    QString m_zoneId;
    QString m_propertyName;
    QVariant m_oldValue;
    QVariant m_newValue;
};

} // namespace Mullion
