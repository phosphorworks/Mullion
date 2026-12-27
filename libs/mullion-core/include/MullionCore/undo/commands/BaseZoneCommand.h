// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "mullioncore_export.h"

#include <QPointer>
#include <QUndoCommand>
#include <QVariantMap>

namespace Mullion {

class ZoneManager;

/// Base class for zone-related undo/redo commands.
class MULLIONCORE_EXPORT BaseZoneCommand : public QUndoCommand
{
public:
    explicit BaseZoneCommand(QPointer<ZoneManager> zoneManager, const QString& text, QUndoCommand* parent = nullptr);
    ~BaseZoneCommand() override = default;

protected:
    [[nodiscard]] bool validateZoneExists(const QString& zoneId) const;
    [[nodiscard]] QVariantMap getValidatedZone(const QString& zoneId) const;

    QPointer<ZoneManager> m_zoneManager;
};

} // namespace Mullion
