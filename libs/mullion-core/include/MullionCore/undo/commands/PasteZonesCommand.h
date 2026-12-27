// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"

#include <QStringList>
#include <QVariantList>

namespace Mullion {

class MULLIONCORE_EXPORT PasteZonesCommand : public BaseZoneCommand
{
public:
    explicit PasteZonesCommand(QPointer<ZoneManager> zoneManager, const QVariantList& zonesData,
                               const QString& text = QString(), QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

    [[nodiscard]] QStringList pastedZoneIds() const;

private:
    QVariantList m_zonesData;
    QStringList m_zoneIds;
    bool m_firstRedo = true;
};

} // namespace Mullion
