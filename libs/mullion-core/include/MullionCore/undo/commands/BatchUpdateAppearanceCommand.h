// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "BaseZoneCommand.h"

#include <QMap>
#include <QStringList>
#include <QVariant>

namespace Mullion {

class MULLIONCORE_EXPORT BatchUpdateAppearanceCommand : public BaseZoneCommand
{
public:
    BatchUpdateAppearanceCommand(QPointer<ZoneManager> zoneManager, const QStringList& zoneIds,
                                 const QString& propertyName, const QMap<QString, QVariant>& oldValues,
                                 const QVariant& newValue, const QString& text = QString(),
                                 QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    QStringList m_zoneIds;
    QString m_propertyName;
    QMap<QString, QVariant> m_oldValues;
    QVariant m_newValue;
};

class MULLIONCORE_EXPORT BatchUpdateColorCommand : public BaseZoneCommand
{
public:
    BatchUpdateColorCommand(QPointer<ZoneManager> zoneManager, const QStringList& zoneIds, const QString& colorType,
                            const QMap<QString, QString>& oldColors, const QString& newColor,
                            const QString& text = QString(), QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;
    [[nodiscard]] int id() const override
    {
        return -1;
    }

private:
    QStringList m_zoneIds;
    QString m_colorType;
    QMap<QString, QString> m_oldColors;
    QString m_newColor;
};

} // namespace Mullion
