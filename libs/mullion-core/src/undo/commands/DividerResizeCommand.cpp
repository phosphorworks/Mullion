// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/undo/commands/DividerResizeCommand.h>

#include <QCoreApplication>

#include <utility>

namespace Mullion {

DividerResizeCommand::DividerResizeCommand(QPointer<ZoneManager> zoneManager, const QString& zoneId1,
                                           const QString& zoneId2, qreal newDividerX, qreal newDividerY,
                                           bool isVertical, GeometryMap&& oldGeometries, const QString& text,
                                           QUndoCommand* parent)
    : BaseZoneCommand(zoneManager, text.isEmpty() ? QCoreApplication::translate("Mullion::Undo", "Resize Zones") : text,
                      parent)
    , m_zoneId1(zoneId1)
    , m_zoneId2(zoneId2)
    , m_newDividerX(newDividerX)
    , m_newDividerY(newDividerY)
    , m_isVertical(isVertical)
    , m_oldGeometries(std::move(oldGeometries))
{
}

void DividerResizeCommand::undo()
{
    if (!m_zoneManager) {
        return;
    }
    m_zoneManager->beginBatchUpdate();
    for (const ZoneGeometrySnapshot& snapshot : std::as_const(m_oldGeometries)) {
        m_zoneManager->restoreGeometrySnapshot(snapshot);
    }
    m_zoneManager->endBatchUpdate();
}

void DividerResizeCommand::redo()
{
    if (!m_zoneManager || m_zoneId1.isEmpty() || m_zoneId2.isEmpty()) {
        return;
    }
    m_zoneManager->beginBatchUpdate();
    m_zoneManager->resizeZonesAtDivider(m_zoneId1, m_zoneId2, m_newDividerX, m_newDividerY, m_isVertical);
    m_zoneManager->endBatchUpdate();
}

} // namespace Mullion
