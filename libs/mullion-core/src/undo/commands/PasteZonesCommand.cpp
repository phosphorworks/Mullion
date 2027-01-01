// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/PasteZonesCommand.h>

#include <MullionCore/ZoneManager.h>

#include <PhosphorZones/ZoneJsonKeys.h>

#include <QCoreApplication>

namespace Mullion {

PasteZonesCommand::PasteZonesCommand(QPointer<ZoneManager> zoneManager, const QVariantList& zonesData,
                                     const QString& text, QUndoCommand* parent)
    : BaseZoneCommand(zoneManager,
                      !text.isEmpty() ? text
                          : zonesData.count() == 1
                          ? QCoreApplication::translate("Mullion::Undo", "Paste Zone")
                          : QCoreApplication::translate("Mullion::Undo", "Paste %n Zones", nullptr, zonesData.count()),
                      parent)
    , m_zonesData(zonesData)
{
    for (const QVariant& zoneVar : zonesData) {
        const QVariantMap zone = zoneVar.toMap();
        const QString zoneId = zone.value(QString::fromLatin1(PhosphorZones::ZoneJsonKeys::Id)).toString();
        if (!zoneId.isEmpty()) {
            m_zoneIds.append(zoneId);
        }
    }
}

void PasteZonesCommand::undo()
{
    if (!m_zoneManager || m_zoneIds.isEmpty()) {
        return;
    }
    m_zoneManager->beginBatchUpdate();
    for (const QString& zoneId : m_zoneIds) {
        m_zoneManager->deleteZone(zoneId);
    }
    m_zoneManager->endBatchUpdate();
}

void PasteZonesCommand::redo()
{
    if (!m_zoneManager || m_zonesData.isEmpty()) {
        return;
    }
    if (m_firstRedo) {
        m_firstRedo = false;
        return;
    }
    m_zoneManager->beginBatchUpdate();
    for (const QVariant& zoneVar : m_zonesData) {
        m_zoneManager->addZoneFromMap(zoneVar.toMap(), true);
    }
    m_zoneManager->endBatchUpdate();
}

QStringList PasteZonesCommand::pastedZoneIds() const
{
    return m_zoneIds;
}

} // namespace Mullion
