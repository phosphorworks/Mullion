// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/TemplateService.h>

#include "../Logging.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/TemplateStrategy.h>

#include <PhosphorZones/ZoneDefaults.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QLatin1String>
#include <QUuid>

namespace Mullion {

namespace {

QVariantMap createZoneForTemplate(const QString& name, int number, qreal x, qreal y, qreal width, qreal height)
{
    QVariantMap zone;
    using namespace PhosphorZones::ZoneJsonKeys;
    zone[Id] = QUuid::createUuid().toString();
    zone[Name] = name;
    zone[ZoneNumber] = number;
    zone[X] = x;
    zone[Y] = y;
    zone[Width] = width;
    zone[Height] = height;
    zone[HighlightColor] = QString::fromLatin1(EditorConstants::DefaultHighlightColor);
    zone[InactiveColor] = QString::fromLatin1(EditorConstants::DefaultInactiveColor);
    zone[BorderColor] = QString::fromLatin1(EditorConstants::DefaultBorderColor);
    return zone;
}

} // namespace

QVariantList GridTemplateStrategy::createZones(int columns, int rows)
{
    QVariantList zones;
    if (columns < 1) {
        columns = 2;
    }
    if (rows < 1) {
        rows = 2;
    }

    const qreal cellWidth = 1.0 / columns;
    const qreal cellHeight = 1.0 / rows;
    int zoneNumber = 1;

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < columns; ++c) {
            const int currentNum = zoneNumber++;
            zones.append(createZoneForTemplate(tr("Zone %1").arg(currentNum), currentNum, c * cellWidth, r * cellHeight,
                                               cellWidth, cellHeight));
        }
    }
    return zones;
}

QVariantList ColumnsTemplateStrategy::createZones(int columns, int rows)
{
    Q_UNUSED(rows);
    QVariantList zones;
    if (columns < 1) {
        columns = 2;
    }

    const qreal colWidth = 1.0 / columns;
    for (int i = 0; i < columns; ++i) {
        zones.append(createZoneForTemplate(tr("Column %1").arg(i + 1), i + 1, i * colWidth, 0.0, colWidth, 1.0));
    }
    return zones;
}

QVariantList RowsTemplateStrategy::createZones(int columns, int rows)
{
    Q_UNUSED(columns);
    QVariantList zones;
    if (rows < 1) {
        rows = 2;
    }

    const qreal rowHeight = 1.0 / rows;
    for (int i = 0; i < rows; ++i) {
        zones.append(createZoneForTemplate(tr("Row %1").arg(i + 1), i + 1, 0.0, i * rowHeight, 1.0, rowHeight));
    }
    return zones;
}

QVariantList PriorityTemplateStrategy::createZones(int columns, int rows)
{
    Q_UNUSED(columns);
    Q_UNUSED(rows);
    QVariantList zones;

    zones.append(
        createZoneForTemplate(tr("Main"), 1, 0.0, 0.0, PhosphorZones::ZoneDefaults::PriorityGridMainRatio, 1.0));
    zones.append(createZoneForTemplate(tr("Secondary Top"), 2, PhosphorZones::ZoneDefaults::PriorityGridMainRatio, 0.0,
                                       PhosphorZones::ZoneDefaults::PriorityGridSecondaryRatio, 0.5));
    zones.append(createZoneForTemplate(tr("Secondary Bottom"), 3, PhosphorZones::ZoneDefaults::PriorityGridMainRatio,
                                       0.5, PhosphorZones::ZoneDefaults::PriorityGridSecondaryRatio, 0.5));
    return zones;
}

QVariantList FocusTemplateStrategy::createZones(int columns, int rows)
{
    Q_UNUSED(columns);
    Q_UNUSED(rows);
    QVariantList zones;

    zones.append(
        createZoneForTemplate(tr("Left Panel"), 1, 0.0, 0.0, PhosphorZones::ZoneDefaults::FocusSideRatio, 1.0));
    zones.append(createZoneForTemplate(tr("Center"), 2, PhosphorZones::ZoneDefaults::FocusSideRatio, 0.0,
                                       PhosphorZones::ZoneDefaults::FocusMainRatio, 1.0));
    zones.append(createZoneForTemplate(
        tr("Right Panel"), 3, PhosphorZones::ZoneDefaults::FocusSideRatio + PhosphorZones::ZoneDefaults::FocusMainRatio,
        0.0, PhosphorZones::ZoneDefaults::FocusSideRatio, 1.0));
    return zones;
}

TemplateService::TemplateService(QObject* parent)
    : QObject(parent)
{
    m_strategies[QStringLiteral("grid")] = new GridTemplateStrategy(this);
    m_strategies[QStringLiteral("columns")] = new ColumnsTemplateStrategy(this);
    m_strategies[QStringLiteral("rows")] = new RowsTemplateStrategy(this);
    m_strategies[QStringLiteral("priority")] = new PriorityTemplateStrategy(this);
    m_strategies[QStringLiteral("focus")] = new FocusTemplateStrategy(this);
}

TemplateService::~TemplateService() = default;

QVariantList TemplateService::applyTemplate(const QString& templateType, int columns, int rows)
{
    if (templateType.isEmpty()) {
        qCWarning(lcMullion) << "Empty template type";
        return QVariantList();
    }

    TemplateStrategy* strategy = m_strategies.value(templateType, nullptr);
    if (!strategy) {
        qCWarning(lcMullion) << "Unknown template type:" << templateType;
        return QVariantList();
    }

    if (columns < 1) {
        columns = 2;
    }
    if (rows < 1) {
        rows = 2;
    }

    return strategy->createZones(columns, rows);
}

QStringList TemplateService::availableTemplates() const
{
    return m_strategies.keys();
}

} // namespace Mullion
