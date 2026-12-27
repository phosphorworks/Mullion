// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorController.h>
#include <MullionCore/EditorGapsModel.h>
#include <MullionCore/EditorTemplateModel.h>
#include <MullionCore/SnappingService.h>
#include <MullionCore/TemplateService.h>
#include <MullionCore/UndoController.h>
#include <MullionCore/ZoneAutoFiller.h>
#include <MullionCore/ZoneManager.h>
#include <MullionCore/ZoneSerialization.h>
#include <MullionCore/undo/commands/DeleteZoneCommand.h>
#include <MullionCore/undo/commands/DividerResizeCommand.h>
#include <MullionCore/undo/commands/FillZoneCommand.h>

#include <PhosphorZones/Zone.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QSet>
#include <QSignalSpy>
#include <QSize>
#include <QTest>
#include <QUndoStack>
#include <QUuid>
#include <QtMath>

#include <algorithm>
#include <limits>

using namespace Mullion;

class TestZoneManagerZOrder : public QObject
{
    Q_OBJECT

private:
    static void verifyDense(const ZoneManager& manager, const char* context)
    {
        const QVariantList zones = manager.zones();
        for (int i = 0; i < zones.size(); ++i) {
            const QVariantMap zone = zones[i].toMap();
            const QVariant zOrder = zone.value(::PhosphorZones::ZoneJsonKeys::ZOrder);
            QVERIFY2(zOrder.isValid(),
                     qPrintable(QStringLiteral("%1: zone %2 has no zOrder").arg(QLatin1String(context)).arg(i)));
            QVERIFY2(zOrder.toInt() == i,
                     qPrintable(QStringLiteral("%1: zone %2 has zOrder %3")
                                    .arg(QLatin1String(context))
                                    .arg(i)
                                    .arg(zOrder.toInt())));
        }
    }

    static void verifyNumbersUnique(const ZoneManager& manager, const char* context)
    {
        const QVariantList zones = manager.zones();
        QSet<int> seen;
        for (int i = 0; i < zones.size(); ++i) {
            const int number = zones[i].toMap().value(::PhosphorZones::ZoneJsonKeys::ZoneNumber).toInt();
            QVERIFY2(number >= 1 && number <= 99,
                     qPrintable(QStringLiteral("%1: out of range %2").arg(QLatin1String(context)).arg(number)));
            QVERIFY2(!seen.contains(number),
                     qPrintable(QStringLiteral("%1: duplicate number %2").arg(QLatin1String(context)).arg(number)));
            seen.insert(number);
        }
    }

    static QStringList stackingOrder(const ZoneManager& manager)
    {
        QStringList names;
        for (const QVariant& zoneVar : manager.zones()) {
            names.append(zoneVar.toMap().value(::PhosphorZones::ZoneJsonKeys::Name).toString());
        }
        return names;
    }

    static QStringList addThreeZones(ZoneManager& manager)
    {
        QStringList ids;
        ids << manager.addZone(0.0, 0.0, 0.2, 0.2);
        ids << manager.addZone(0.3, 0.0, 0.2, 0.2);
        ids << manager.addZone(0.6, 0.0, 0.2, 0.2);
        manager.updateZoneName(ids[0], QStringLiteral("A"));
        manager.updateZoneName(ids[1], QStringLiteral("B"));
        manager.updateZoneName(ids[2], QStringLiteral("C"));
        return ids;
    }

    static QString addFixedZone(ZoneManager& manager, const QRectF& pixels)
    {
        QVariantMap zone;
        zone[::PhosphorZones::ZoneJsonKeys::Id] = QUuid::createUuid().toString();
        zone[::PhosphorZones::ZoneJsonKeys::X] = 0.0;
        zone[::PhosphorZones::ZoneJsonKeys::Y] = 0.0;
        zone[::PhosphorZones::ZoneJsonKeys::Width] = 0.1;
        zone[::PhosphorZones::ZoneJsonKeys::Height] = 0.1;
        zone[::PhosphorZones::ZoneJsonKeys::GeometryMode] = static_cast<int>(PhosphorZones::ZoneGeometryMode::Fixed);
        zone[::PhosphorZones::ZoneJsonKeys::FixedX] = pixels.x();
        zone[::PhosphorZones::ZoneJsonKeys::FixedY] = pixels.y();
        zone[::PhosphorZones::ZoneJsonKeys::FixedWidth] = pixels.width();
        zone[::PhosphorZones::ZoneJsonKeys::FixedHeight] = pixels.height();
        return manager.addZoneFromMap(zone);
    }

private Q_SLOTS:
    void zOrderStaysDenseAcrossMutationsAndUndo()
    {
        ZoneManager manager;
        const QStringList ids = addThreeZones(manager);
        verifyDense(manager, "after addThreeZones");
        verifyNumbersUnique(manager, "after addThreeZones");

        manager.bringToFront(ids[0]);
        verifyDense(manager, "after bringToFront");
        QCOMPARE(stackingOrder(manager), (QStringList{QStringLiteral("B"), QStringLiteral("C"), QStringLiteral("A")}));

        manager.sendToBack(ids[0]);
        verifyDense(manager, "after sendToBack");
        QCOMPARE(stackingOrder(manager), (QStringList{QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")}));

        manager.bringForward(ids[0]);
        QCOMPARE(stackingOrder(manager), (QStringList{QStringLiteral("B"), QStringLiteral("A"), QStringLiteral("C")}));
        manager.sendBackward(ids[0]);
        QCOMPARE(stackingOrder(manager), (QStringList{QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")}));

        // Delete middle zone via undo command and undo -> restores exact height and number
        manager.updateZoneNumber(ids[1], 4);
        manager.updateZoneNumber(ids[2], 7);
        const QVariantMap zoneB = manager.getZoneById(ids[1]);
        QUndoStack stack;
        stack.push(new DeleteZoneCommand(QPointer<ZoneManager>(&manager), ids[1], zoneB, QString()));
        QCOMPARE(manager.zoneCount(), 2);
        verifyDense(manager, "after delete B");
        verifyNumbersUnique(manager, "after delete B");
        QCOMPARE(manager.getZoneById(ids[2]).value(::PhosphorZones::ZoneJsonKeys::ZoneNumber).toInt(), 7);

        stack.undo();
        QCOMPARE(manager.zoneCount(), 3);
        verifyDense(manager, "after undo delete B");
        QCOMPARE(stackingOrder(manager), (QStringList{QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")}));
        QCOMPARE(manager.getZoneById(ids[1]).value(::PhosphorZones::ZoneJsonKeys::ZoneNumber).toInt(), 4);
    }

    void splitAndDuplicateMaintainInvariants()
    {
        ZoneManager manager;
        const QString id = manager.addZone(0.0, 0.0, 1.0, 1.0);
        QVERIFY(!id.isEmpty());

        const QString splitId = manager.splitZone(id, /*horizontal*/ false);
        QVERIFY(!splitId.isEmpty());
        QCOMPARE(manager.zoneCount(), 2);
        verifyDense(manager, "after splitZone");
        verifyNumbersUnique(manager, "after splitZone");
        QVERIFY(qFuzzyCompare(manager.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::Width).toDouble(), 0.5));
        QVERIFY(qFuzzyCompare(manager.getZoneById(splitId).value(::PhosphorZones::ZoneJsonKeys::X).toDouble(), 0.5));

        const QString dupId = manager.duplicateZone(id);
        QVERIFY(!dupId.isEmpty());
        QCOMPARE(manager.zoneCount(), 3);
        verifyDense(manager, "after duplicateZone");
        verifyNumbersUnique(manager, "after duplicateZone");
    }

    void fixedZonesResyncAndFillUndo()
    {
        ZoneManager manager;
        manager.setReferenceScreenSize(QSize(1920, 1080));
        const QString id = addFixedZone(manager, QRectF(100, 50, 640, 480));
        QVERIFY(!id.isEmpty());

        QSignalSpy modifiedSpy(&manager, &ZoneManager::zonesModified);
        manager.setReferenceScreenSize(QSize(2560, 1440));
        manager.resyncFixedZones();
        QCOMPARE(modifiedSpy.count(), 0);
        QCOMPARE(manager.extractFixedGeometry(manager.getZoneById(id)), QRectF(100, 50, 640, 480));

        const ZoneGeometrySnapshot before = manager.geometrySnapshot(id);
        QVERIFY(manager.expandToFillSpace(id));
        const ZoneGeometrySnapshot after = manager.geometrySnapshot(id);
        QVERIFY(after.fixed != before.fixed);

        QUndoStack stack;
        stack.push(new FillZoneCommand(QPointer<ZoneManager>(&manager), before, after, QString()));
        stack.undo();
        QCOMPARE(manager.extractFixedGeometry(manager.getZoneById(id)), before.fixed);
        stack.redo();
        QCOMPARE(manager.extractFixedGeometry(manager.getZoneById(id)), after.fixed);
    }

    void snappingServiceSnapsEdgesAndGrid()
    {
        SnappingService snapping;
        snapping.setGridSnappingEnabled(true);
        snapping.setEdgeSnappingEnabled(true);
        snapping.setSnapIntervalX(0.1);
        snapping.setSnapIntervalY(0.1);

        QVariantList others;
        QVariantMap other;
        other[::PhosphorZones::ZoneJsonKeys::Id] = QStringLiteral("z1");
        other[::PhosphorZones::ZoneJsonKeys::X] = 0.0;
        other[::PhosphorZones::ZoneJsonKeys::Y] = 0.0;
        other[::PhosphorZones::ZoneJsonKeys::Width] = 0.45;
        other[::PhosphorZones::ZoneJsonKeys::Height] = 1.0;
        others.append(other);

        // Edge snap to neighbor right edge (0.45) beats grid (0.50) within threshold.
        const QVariantMap snapped = snapping.snapGeometry(0.458, 0.0, 0.3, 0.5, others);
        QVERIFY(qAbs(snapped[::PhosphorZones::ZoneJsonKeys::X].toDouble() - 0.45) < 0.001);

        // Grid snap when away from edges.
        const QVariantMap gridSnapped = snapping.snapGeometry(0.21, 0.19, 0.3, 0.3, {});
        QVERIFY(qAbs(gridSnapped[::PhosphorZones::ZoneJsonKeys::X].toDouble() - 0.2) < 0.001);
        QVERIFY(qAbs(gridSnapped[::PhosphorZones::ZoneJsonKeys::Y].toDouble() - 0.2) < 0.001);
    }

    void autoFillerExpandsIntoEmptySpaceAndTemplateServiceBuildsGrid()
    {
        TemplateService templates;
        const QVariantList grid = templates.applyTemplate(QStringLiteral("grid"), 2, 2);
        QCOMPARE(grid.size(), 4);

        ZoneManager manager;
        const QString leftId = manager.addZone(0.0, 0.0, 0.4, 1.0);
        const QString rightId = manager.addZone(0.6, 0.0, 0.4, 1.0);
        QVERIFY(!leftId.isEmpty());
        QVERIFY(!rightId.isEmpty());

        ZoneAutoFiller filler(&manager);
        const QVariantMap region = filler.calculateFillRegion(leftId, 0.2, 0.5);
        QVERIFY(qAbs(region[::PhosphorZones::ZoneJsonKeys::Width].toDouble() - 0.6) < 0.001);
        QVERIFY(manager.expandToFillSpace(leftId));
        QVERIFY(qAbs(manager.getZoneById(leftId).value(::PhosphorZones::ZoneJsonKeys::Width).toDouble() - 0.6) < 0.001);
    }

    void clipboardJsonRoundTripAcceptsPhosphorAndLegacyPlasmaZones()
    {
        ZoneManager manager;
        const QString id = manager.addZone(0.1, 0.2, 0.4, 0.5);
        QVERIFY(!id.isEmpty());
        manager.updateZoneName(id, QStringLiteral("Primary"));

        const QString serialized = ZoneSerialization::serializeZonesToClipboard(manager.zones(), /*devicePx*/ true);
        QVERIFY(ZoneSerialization::isValidClipboardFormat(serialized));

        const QJsonObject root = QJsonDocument::fromJson(serialized.toUtf8()).object();
        QCOMPARE(root.value(QStringLiteral("application")).toString(), QStringLiteral("Phosphor"));

        bool devicePx = false;
        const QVariantList restored = ZoneSerialization::deserializeZonesFromClipboard(serialized, &devicePx);
        QCOMPARE(restored.size(), 1);
        QVERIFY(devicePx);
        QCOMPARE(restored.first().toMap().value(::PhosphorZones::ZoneJsonKeys::Name).toString(),
                 QStringLiteral("Primary"));

        // Legacy PlasmaZones payload must also validate and deserialize cleanly.
        QJsonObject legacyRoot = root;
        legacyRoot.insert(QStringLiteral("application"), QStringLiteral("PlasmaZones"));
        const QString legacyJson = QString::fromUtf8(QJsonDocument(legacyRoot).toJson(QJsonDocument::Compact));
        QVERIFY(ZoneSerialization::isValidClipboardFormat(legacyJson));
        const QVariantList legacyRestored = ZoneSerialization::deserializeZonesFromClipboard(legacyJson);
        QCOMPARE(legacyRestored.size(), 1);
        QCOMPARE(legacyRestored.first().toMap().value(::PhosphorZones::ZoneJsonKeys::Name).toString(),
                 QStringLiteral("Primary"));
    }

    void overlayDisplayModeSurvivesDeleteUndoAndClipboardRoundTrip()
    {
        ZoneManager manager;
        const QString id = manager.addZone(0.0, 0.0, 0.5, 1.0);
        QVERIFY(!id.isEmpty());
        manager.updateZoneAppearance(id, QString(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), 1);
        QCOMPARE(manager.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 1);

        // Delete + undo via DeleteZoneCommand -> addZoneFromMap preserves OverlayDisplayMode.
        const QVariantMap snapshot = manager.getZoneById(id);
        QUndoStack stack;
        stack.push(new DeleteZoneCommand(QPointer<ZoneManager>(&manager), id, snapshot, QString()));
        QCOMPARE(manager.zoneCount(), 0);
        stack.undo();
        QCOMPARE(manager.zoneCount(), 1);
        QCOMPARE(manager.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 1);

        // Clipboard serialize + deserialize preserves OverlayDisplayMode.
        const QString serialized = ZoneSerialization::serializeZonesToClipboard(manager.zones(), false);
        const QVariantList deserialized = ZoneSerialization::deserializeZonesFromClipboard(serialized);
        QCOMPARE(deserialized.size(), 1);
        QCOMPARE(deserialized.first().toMap().value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 1);
    }

    void undoCustomColorsRestoresEmptyOriginalColors()
    {
        EditorController controller(QString{});
        controller.createNewLayout();
        const QString id = controller.addZone(0.0, 0.0, 0.5, 1.0);
        QVERIFY(!id.isEmpty());
        controller.updateZoneColor(id, QString(::PhosphorZones::ZoneJsonKeys::HighlightColor), QString());
        controller.updateZoneColor(id, QString(::PhosphorZones::ZoneJsonKeys::InactiveColor), QString());
        controller.updateZoneColor(id, QString(::PhosphorZones::ZoneJsonKeys::BorderColor), QString());
        controller.undoController()->clear();
        QVERIFY(controller.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::HighlightColor).toString().isEmpty());

        controller.setDefaultZoneColors(QStringLiteral("#80112233"), QStringLiteral("#40112233"),
                                        QStringLiteral("#ff112233"));
        controller.updateZoneAppearance(id, QString(::PhosphorZones::ZoneJsonKeys::UseCustomColors), true);
        QCOMPARE(controller.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::UseCustomColors).toBool(), true);
        QCOMPARE(controller.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::HighlightColor).toString(),
                 QStringLiteral("#80112233"));

        controller.undoController()->undo();
        QCOMPARE(controller.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::UseCustomColors).toBool(), false);
        QCOMPARE(controller.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::HighlightColor).toString(), QString());
        QCOMPARE(controller.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::InactiveColor).toString(), QString());
        QCOMPARE(controller.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::BorderColor).toString(), QString());
    }

    void pasteAndDuplicateUndoInSingleStep()
    {
        EditorController controller(QString{});
        controller.createNewLayout();
        const QString z1 = controller.addZone(0.0, 0.0, 0.4, 0.5);
        const QString z2 = controller.addZone(0.5, 0.0, 0.4, 0.5);
        QCOMPARE(controller.zones().size(), 2);

        controller.copyZones({z1, z2});
        const QStringList pasted = controller.pasteZones(/*withOffset*/ true);
        QCOMPARE(pasted.size(), 2);
        QCOMPARE(controller.zones().size(), 4);
        QCOMPARE(controller.selectedZoneIds(), pasted);

        // Single undo removes both pasted zones.
        controller.undoController()->undo();
        QCOMPARE(controller.zones().size(), 2);

        // Select both zones, duplicate them, and verify single undo removes both duplicates.
        controller.setSelectedZoneIds({z1, z2});
        const QStringList duplicated = controller.duplicateSelectedZones();
        QCOMPARE(duplicated.size(), 2);
        QCOMPARE(controller.zones().size(), 4);
        QCOMPARE(controller.selectedZoneIds(), duplicated);

        controller.undoController()->undo();
        QCOMPARE(controller.zones().size(), 2);
    }

    void noopZoneEditsAndSelectRangeDoNotDirtyOrEmit()
    {
        EditorController controller(QString{});
        controller.createNewLayout();
        const QString z1 = controller.addZone(0.0, 0.0, 0.4, 0.5);
        const QString z2 = controller.addZone(0.5, 0.0, 0.4, 0.5);
        controller.updateZoneName(z1, QStringLiteral("Alpha"));
        controller.updateZoneColor(z1, QString(::PhosphorZones::ZoneJsonKeys::HighlightColor),
                                   QStringLiteral("#8000ff00"));
        controller.updateZoneAppearance(z1, QString(::PhosphorZones::ZoneJsonKeys::BorderWidth), 4);
        controller.undoController()->clear();
        QVERIFY(!controller.undoController()->canUndo());

        controller.updateZoneName(z1, QStringLiteral("Alpha"));
        controller.updateZoneNumber(
            z1, controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::ZoneNumber).toInt());
        controller.updateZoneColor(z1, QString(::PhosphorZones::ZoneJsonKeys::HighlightColor),
                                   QStringLiteral("#8000ff00"));
        controller.updateZoneAppearance(z1, QString(::PhosphorZones::ZoneJsonKeys::BorderWidth), 4);
        QVERIFY(!controller.undoController()->canUndo());

        controller.setSelectedZoneIds({z1, z2});
        QSignalSpy selSpy(&controller, &EditorController::selectedZoneIdsChanged);
        controller.selectRange(z1, z2);
        QCOMPARE(selSpy.count(), 0);
    }

    void rejectsNonFiniteGeometryAndClampsGapsAndTemplateWidths()
    {
        const qreal nan = std::numeric_limits<qreal>::quiet_NaN();
        const qreal inf = std::numeric_limits<qreal>::infinity();

        ZoneManager manager;
        QVariantMap badMap;
        badMap[::PhosphorZones::ZoneJsonKeys::Id] = QUuid::createUuid().toString();
        badMap[::PhosphorZones::ZoneJsonKeys::X] = nan;
        badMap[::PhosphorZones::ZoneJsonKeys::Y] = 0.0;
        badMap[::PhosphorZones::ZoneJsonKeys::Width] = 0.5;
        badMap[::PhosphorZones::ZoneJsonKeys::Height] = 0.5;
        QVERIFY(manager.addZoneFromMap(badMap).isEmpty());

        EditorController controller(QString{});
        controller.createNewLayout();
        QVERIFY(controller.addZone(nan, 0.0, 0.5, 0.5).isEmpty());
        QVERIFY(controller.addZone(0.0, inf, 0.5, 0.5).isEmpty());

        const QString z1 = controller.addZone(0.1, 0.1, 0.4, 0.4);
        QVERIFY(!z1.isEmpty());
        controller.updateZoneGeometry(z1, nan, 0.1, 0.4, 0.4, true);
        QVERIFY(qFuzzyCompare(controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::X).toDouble(), 0.1));
        controller.updateZoneFixedGeometry(z1, inf, 10.0, 200.0, 200.0);
        QVERIFY(qFuzzyCompare(controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::X).toDouble(), 0.1));

        // Template width bounds & non-finite rejection.
        EditorTemplateModel* tpl = controller.scrollingTemplate();
        QVERIFY(tpl != nullptr);
        controller.createNewScrollingTemplate();
        const qreal initialWidth = tpl->defaultWidthValue();
        tpl->setDefaultWidthValue(nan);
        QVERIFY(qFuzzyCompare(tpl->defaultWidthValue(), initialWidth));
        tpl->setDefaultWidthValue(99.0);
        QVERIFY(qFuzzyCompare(tpl->defaultWidthValue(), ScrollingDefaults::ProportionMax));
        tpl->setDefaultWidthKind(ScrollingDefaults::WidthKindFixed);
        tpl->setDefaultWidthValue(50000.0);
        QVERIFY(qFuzzyCompare(tpl->defaultWidthValue(), ScrollingDefaults::FixedMax));
        tpl->addColumn();
        const qreal col0Before = tpl->columns().at(0).toMap().value(QStringLiteral("width")).toDouble();
        tpl->setColumnWidth(0, inf);
        QVERIFY(qFuzzyCompare(tpl->columns().at(0).toMap().value(QStringLiteral("width")).toDouble(), col0Before));

        // EditorGapsModel::loadFromJson clamps out-of-range ints and emits outerGapChanged only on change.
        EditorGapsModel* gaps = controller.gaps();
        QVERIFY(gaps != nullptr);
        QJsonObject obj;
        obj[QStringLiteral("zonePadding")] = 9999;
        obj[QStringLiteral("outerGap")] = 500;
        gaps->loadFromJson(obj);
        QCOMPARE(gaps->zonePadding(), GapDefaults::MaxGap);
        QCOMPARE(gaps->outerGap(), GapDefaults::MaxGap);

        QSignalSpy outerSpy(gaps, &EditorGapsModel::outerGapChanged);
        obj[QStringLiteral("zonePadding")] = 12;
        gaps->loadFromJson(obj);
        QCOMPARE(gaps->zonePadding(), 12);
        QCOMPARE(outerSpy.count(), 0);

        // setBackgroundOpacity(NaN/Inf), SnappingService::setSnapInterval*(NaN/Inf), selectZonesInRect(NaN/Inf).
        const qreal opacityBefore = controller.backgroundOpacity();
        controller.setBackgroundOpacity(nan);
        controller.setBackgroundOpacity(inf);
        QVERIFY(qFuzzyCompare(controller.backgroundOpacity(), opacityBefore));

        SnappingService snapping;
        const qreal snapXBefore = snapping.snapIntervalX();
        const qreal snapYBefore = snapping.snapIntervalY();
        snapping.setSnapIntervalX(nan);
        snapping.setSnapIntervalX(inf);
        snapping.setSnapIntervalY(nan);
        snapping.setSnapIntervalY(inf);
        QVERIFY(qFuzzyCompare(snapping.snapIntervalX(), snapXBefore));
        QVERIFY(qFuzzyCompare(snapping.snapIntervalY(), snapYBefore));

        controller.createNewLayout();
        QVERIFY(!controller.addZone(0.0, 0.0, 0.5, 0.5).isEmpty());
        QVERIFY(controller.selectZonesInRect(nan, 0.0, 0.5, 0.5, false).isEmpty());
        QVERIFY(controller.selectZonesInRect(0.0, 0.0, inf, 0.5, false).isEmpty());
    }

    void dividerResizeRejectsNonFiniteAndNoopWithoutDirtyingUndo()
    {
        const qreal nan = std::numeric_limits<qreal>::quiet_NaN();
        EditorController controller(QString{});
        controller.createNewLayout();
        const QString leftId = controller.addZone(0.0, 0.0, 0.5, 1.0);
        const QString rightId = controller.addZone(0.5, 0.0, 0.5, 1.0);
        QVERIFY(!leftId.isEmpty());
        QVERIFY(!rightId.isEmpty());
        controller.undoController()->clear();

        // Non-finite divider coordinate rejected.
        controller.resizeZonesAtDivider(leftId, rightId, nan, 0.5, /*isVertical*/ true);
        QVERIFY(!controller.undoController()->canUndo());
        QVERIFY(
            qFuzzyCompare(controller.getZoneById(leftId).value(::PhosphorZones::ZoneJsonKeys::Width).toDouble(), 0.5));

        // Invalid divider position (violates MinZoneSize) rejected.
        controller.resizeZonesAtDivider(leftId, rightId, 0.01, 0.5, /*isVertical*/ true);
        QVERIFY(!controller.undoController()->canUndo());
        QVERIFY(
            qFuzzyCompare(controller.getZoneById(leftId).value(::PhosphorZones::ZoneJsonKeys::Width).toDouble(), 0.5));

        // No-op divider resize (same position) does not push an undo command.
        controller.resizeZonesAtDivider(leftId, rightId, 0.5, 0.5, /*isVertical*/ true);
        QVERIFY(!controller.undoController()->canUndo());

        // Valid divider resize updates geometry and round-trips through undo/redo.
        controller.resizeZonesAtDivider(leftId, rightId, 0.6, 0.5, /*isVertical*/ true);
        QVERIFY(controller.undoController()->canUndo());
        QVERIFY(
            qFuzzyCompare(controller.getZoneById(leftId).value(::PhosphorZones::ZoneJsonKeys::Width).toDouble(), 0.6));
        QVERIFY(qFuzzyCompare(controller.getZoneById(rightId).value(::PhosphorZones::ZoneJsonKeys::X).toDouble(), 0.6));
        controller.undoController()->undo();
        QVERIFY(
            qFuzzyCompare(controller.getZoneById(leftId).value(::PhosphorZones::ZoneJsonKeys::Width).toDouble(), 0.5));
        controller.undoController()->redo();
        QVERIFY(
            qFuzzyCompare(controller.getZoneById(leftId).value(::PhosphorZones::ZoneJsonKeys::Width).toDouble(), 0.6));
    }

    void clipboardSkipsOutOfBoundsZonesAndPrepareBoundsSafely()
    {
        const QJsonObject badZone{
            {QStringLiteral("id"), QUuid::createUuid().toString()},
            {QStringLiteral("name"), QStringLiteral("Oversized")},
            {QStringLiteral("zoneNumber"), 1},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::X), 0.0},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Y), 0.0},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Width), 1.5},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Height), 0.5},
        };
        const QJsonObject goodZone{
            {QStringLiteral("id"), QUuid::createUuid().toString()},
            {QStringLiteral("name"), QStringLiteral("Valid")},
            {QStringLiteral("zoneNumber"), 2},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::X), 0.1},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Y), 0.1},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Width), 0.3},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Height), 0.3},
        };

        const QJsonObject mixedPayload{
            {QStringLiteral("version"), QStringLiteral("1.0")},
            {QStringLiteral("application"), QStringLiteral("Phosphor")},
            {QStringLiteral("dataType"), QStringLiteral("zones")},
            {QStringLiteral("zones"), QJsonArray{badZone, goodZone}},
        };
        const QString mixedJson = QString::fromUtf8(QJsonDocument(mixedPayload).toJson(QJsonDocument::Compact));
        const QVariantList restored = ZoneSerialization::deserializeZonesFromClipboard(mixedJson);
        QCOMPARE(restored.size(), 1);
        QCOMPARE(restored.first().toMap().value(::PhosphorZones::ZoneJsonKeys::Name).toString(),
                 QStringLiteral("Valid"));

        // Clipboard with only invalid entries pastes nothing and leaves undo clean.
        const QJsonObject invalidOnlyPayload{
            {QStringLiteral("version"), QStringLiteral("1.0")},
            {QStringLiteral("application"), QStringLiteral("Phosphor")},
            {QStringLiteral("dataType"), QStringLiteral("zones")},
            {QStringLiteral("zones"), QJsonArray{badZone}},
        };
        const QByteArray invalidBytes = QJsonDocument(invalidOnlyPayload).toJson(QJsonDocument::Compact);
        auto* mime = new QMimeData();
        mime->setData(QString(EditorConstants::ClipboardMimeType), invalidBytes);
        QGuiApplication::clipboard()->setMimeData(mime, QClipboard::Clipboard);

        EditorController controller(QString{});
        controller.createNewLayout();
        controller.undoController()->clear();
        QVERIFY(controller.pasteZones().isEmpty());
        QCOMPARE(controller.zones().size(), 0);
        QVERIFY(!controller.undoController()->canUndo());

        // prepareZonesForPaste with width > 1.0 clamps cleanly without asserting.
        QVariantMap oversized;
        oversized[::PhosphorZones::ZoneJsonKeys::X] = 0.2;
        oversized[::PhosphorZones::ZoneJsonKeys::Y] = 0.2;
        oversized[::PhosphorZones::ZoneJsonKeys::Width] = 1.5;
        oversized[::PhosphorZones::ZoneJsonKeys::Height] = 1.2;
        const QVariantList prepared = ZoneSerialization::prepareZonesForPaste({oversized}, 0.05, 0.05, 1);
        QCOMPARE(prepared.size(), 1);
        QVERIFY(qFuzzyCompare(1.0 + prepared.first().toMap().value(::PhosphorZones::ZoneJsonKeys::X).toDouble(), 1.0));
        QVERIFY(qFuzzyCompare(1.0 + prepared.first().toMap().value(::PhosphorZones::ZoneJsonKeys::Y).toDouble(), 1.0));
    }

    void noopZOrderClearAllAndMultiSelectDoNotPushUndo()
    {
        EditorController controller(QString{});
        controller.createNewLayout();
        controller.undoController()->clear();

        // clearAllZones on empty layout is a no-op.
        controller.clearAllZones();
        QVERIFY(!controller.undoController()->canUndo());

        const QString z1 = controller.addZone(0.0, 0.0, 0.4, 0.5);
        const QString z2 = controller.addZone(0.5, 0.0, 0.4, 0.5);
        controller.undoController()->clear();

        // z2 is already at front; z1 is already at back.
        controller.bringToFront(z2);
        controller.sendToBack(z1);
        QVERIFY(!controller.undoController()->canUndo());

        // Multi-select appearance/color no-ops do not push undo commands.
        controller.setSelectedZoneIds({z1, z2});
        controller.undoController()->clear();
        controller.updateSelectedZonesAppearance(QString(::PhosphorZones::ZoneJsonKeys::UseCustomColors), false);
        const QString currentHighlight =
            controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::HighlightColor).toString();
        controller.updateSelectedZonesColor(QString(::PhosphorZones::ZoneJsonKeys::HighlightColor), currentHighlight);
        QVERIFY(!controller.undoController()->canUndo());
    }

    void createNewLayoutEmitsUnchangedPropertiesOnlyOnce()
    {
        EditorController controller(QString{});
        controller.createNewLayout();

        QSignalSpy idSpy(&controller, &EditorController::layoutIdChanged);
        QSignalSpy zonesSpy(&controller, &EditorController::zonesChanged);
        QSignalSpy nameSpy(&controller, &EditorController::layoutNameChanged);
        QSignalSpy selIdSpy(&controller, &EditorController::selectedZoneIdChanged);
        QSignalSpy selIdsSpy(&controller, &EditorController::selectedZoneIdsChanged);
        QSignalSpy unsavedSpy(&controller, &EditorController::hasUnsavedChangesChanged);
        QSignalSpy overlaySpy(&controller, &EditorController::overlayDisplayModeChanged);
        QSignalSpy fullScreenSpy(&controller, &EditorController::useFullScreenGeometryChanged);
        QSignalSpy fixedUnitSpy(&controller, &EditorController::fixedGeometryInDevicePixelsChanged);
        QSignalSpy aspectSpy(&controller, &EditorController::aspectRatioClassChanged);
        QSignalSpy screensSpy(&controller, &EditorController::allowedScreensChanged);
        QSignalSpy desktopsSpy(&controller, &EditorController::allowedDesktopsChanged);
        QSignalSpy activitiesSpy(&controller, &EditorController::allowedActivitiesChanged);
        QSignalSpy padSpy(controller.gaps(), &EditorGapsModel::zonePaddingChanged);
        QSignalSpy outerSpy(controller.gaps(), &EditorGapsModel::outerGapChanged);

        controller.createNewLayout();

        QCOMPARE(idSpy.count(), 1);
        QCOMPARE(zonesSpy.count(), 1);
        QCOMPARE(nameSpy.count(), 0);
        QCOMPARE(selIdSpy.count(), 0);
        QCOMPARE(selIdsSpy.count(), 0);
        QCOMPARE(unsavedSpy.count(), 0);
        QCOMPARE(overlaySpy.count(), 0);
        QCOMPARE(fullScreenSpy.count(), 0);
        QCOMPARE(fixedUnitSpy.count(), 0);
        QCOMPARE(aspectSpy.count(), 0);
        QCOMPARE(screensSpy.count(), 0);
        QCOMPARE(desktopsSpy.count(), 0);
        QCOMPARE(activitiesSpy.count(), 0);
        QCOMPARE(padSpy.count(), 0);
        QCOMPARE(outerSpy.count(), 0);
    }

    void updateZoneAppearanceClampsOverlayDisplayModeWithUndo()
    {
        ZoneManager manager;
        const QString id = manager.addZone(0.0, 0.0, 0.5, 1.0);
        QVERIFY(!id.isEmpty());
        QCOMPARE(manager.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), -1);

        manager.updateZoneAppearance(id, QString(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), 99);
        QCOMPARE(manager.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 1);

        manager.updateZoneAppearance(id, QString(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), -5);
        QCOMPARE(manager.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), -1);

        manager.updateZoneAppearance(id, QString(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), 0);
        QCOMPARE(manager.getZoneById(id).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 0);

        // Controller path clamps, skips no-ops, and round-trips through undo/redo.
        EditorController controller(QString{});
        controller.createNewLayout();
        const QString z1 = controller.addZone(0.0, 0.0, 0.5, 1.0);
        controller.undoController()->clear();

        controller.updateZoneAppearance(z1, QString(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), -1);
        QVERIFY(!controller.undoController()->canUndo());

        controller.updateZoneAppearance(z1, QString(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), 42);
        QCOMPARE(controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 1);
        QVERIFY(controller.undoController()->canUndo());

        controller.undoController()->undo();
        QCOMPARE(controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), -1);

        controller.undoController()->redo();
        QCOMPARE(controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 1);

        // Invalid/non-exact values fall back to -1.
        controller.updateZoneAppearance(z1, QString(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), 0.5);
        QCOMPARE(controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), -1);
        controller.updateZoneAppearance(z1, QString(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode),
                                        QStringLiteral("not-an-int"));
        QCOMPARE(controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), -1);

        // Multi-select batch path clamps, skips no-ops, and round-trips through undo/redo.
        const QString z2 = controller.addZone(0.5, 0.0, 0.5, 1.0);
        controller.setSelectedZoneIds({z1, z2});
        controller.undoController()->clear();

        controller.updateSelectedZonesAppearance(QString(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), -5);
        QVERIFY(!controller.undoController()->canUndo());

        controller.updateSelectedZonesAppearance(QString(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), 99);
        QCOMPARE(controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 1);
        QCOMPARE(controller.getZoneById(z2).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 1);
        QVERIFY(controller.undoController()->canUndo());

        controller.undoController()->undo();
        QCOMPARE(controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), -1);
        QCOMPARE(controller.getZoneById(z2).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), -1);

        controller.undoController()->redo();
        QCOMPARE(controller.getZoneById(z1).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 1);
        QCOMPARE(controller.getZoneById(z2).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(), 1);
    }
};

QTEST_MAIN(TestZoneManagerZOrder)
#include "test_zone_manager_zorder.moc"
