// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/BatchUpdateAppearanceCommand.h>

#include <MullionCore/ZoneManager.h>

#include <QCoreApplication>

namespace Mullion {

BatchUpdateAppearanceCommand::BatchUpdateAppearanceCommand(QPointer<ZoneManager> zoneManager,
                                                           const QStringList& zoneIds, const QString& propertyName,
                                                           const QMap<QString, QVariant>& oldValues,
                                                           const QVariant& newValue, const QString& text,
                                                           QUndoCommand* parent)
    : BaseZoneCommand(zoneManager,
                      !text.isEmpty() ? text
                          : zoneIds.count() == 1
                          ? QCoreApplication::translate("Mullion::Undo", "Update Appearance for 1 Zone")
                          : QCoreApplication::translate("Mullion::Undo", "Update Appearance for %n Zones", nullptr,
                                                        zoneIds.count()),
                      parent)
    , m_zoneIds(zoneIds)
    , m_propertyName(propertyName)
    , m_oldValues(oldValues)
    , m_newValue(newValue)
{
}

void BatchUpdateAppearanceCommand::undo()
{
    if (!m_zoneManager || m_zoneIds.isEmpty() || m_propertyName.isEmpty()) {
        return;
    }
    m_zoneManager->beginBatchUpdate();
    for (const QString& zoneId : m_zoneIds) {
        if (m_oldValues.contains(zoneId)) {
            m_zoneManager->updateZoneAppearance(zoneId, m_propertyName, m_oldValues.value(zoneId));
        }
    }
    m_zoneManager->endBatchUpdate();
}

void BatchUpdateAppearanceCommand::redo()
{
    if (!m_zoneManager || m_zoneIds.isEmpty() || m_propertyName.isEmpty()) {
        return;
    }
    m_zoneManager->beginBatchUpdate();
    for (const QString& zoneId : m_zoneIds) {
        m_zoneManager->updateZoneAppearance(zoneId, m_propertyName, m_newValue);
    }
    m_zoneManager->endBatchUpdate();
}

BatchUpdateColorCommand::BatchUpdateColorCommand(QPointer<ZoneManager> zoneManager, const QStringList& zoneIds,
                                                 const QString& colorType, const QMap<QString, QString>& oldColors,
                                                 const QString& newColor, const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(
          zoneManager,
          !text.isEmpty() ? text
              : zoneIds.count() == 1
              ? QCoreApplication::translate("Mullion::Undo", "Update Color for 1 Zone")
              : QCoreApplication::translate("Mullion::Undo", "Update Color for %n Zones", nullptr, zoneIds.count()),
          parent)
    , m_zoneIds(zoneIds)
    , m_colorType(colorType)
    , m_oldColors(oldColors)
    , m_newColor(newColor)
{
}

void BatchUpdateColorCommand::undo()
{
    if (!m_zoneManager || m_zoneIds.isEmpty() || m_colorType.isEmpty()) {
        return;
    }
    m_zoneManager->beginBatchUpdate();
    for (const QString& zoneId : m_zoneIds) {
        if (m_oldColors.contains(zoneId)) {
            m_zoneManager->updateZoneColor(zoneId, m_colorType, m_oldColors.value(zoneId));
        }
    }
    m_zoneManager->endBatchUpdate();
}

void BatchUpdateColorCommand::redo()
{
    if (!m_zoneManager || m_zoneIds.isEmpty() || m_colorType.isEmpty()) {
        return;
    }
    m_zoneManager->beginBatchUpdate();
    for (const QString& zoneId : m_zoneIds) {
        m_zoneManager->updateZoneColor(zoneId, m_colorType, m_newColor);
    }
    m_zoneManager->endBatchUpdate();
}

} // namespace Mullion
