// SPDX-FileCopyrightText: 2026 Phosphor Works Team
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "FakePlacementServer.h"

#include <MullionCore/EditorConstants.h>
#include <MullionCore/EditorController.h>
#include <MullionCore/EditorGapsModel.h>
#include <MullionCore/EditorTemplateModel.h>
#include <MullionCore/ZoneSerialization.h>

#include <PhosphorIpc/IpcProtocol.h>
#include <PhosphorPlacementIpc/Names.h>
#include <PhosphorPlacementIpc/PlacementTypes.h>
#include <PhosphorZones/ScrollingTemplate.h>
#include <PhosphorZones/ZoneJsonKeys.h>

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QSignalSpy>
#include <QTest>
#include <QUuid>

using namespace Mullion;
using MullionTest::FakePlacementServer;
namespace Capability = PhosphorPlacementIpc::Capability;
namespace Error = PhosphorPlacementIpc::Error;
namespace Mode = PhosphorPlacementIpc::Mode;
namespace StripAxis = PhosphorPlacementIpc::StripAxis;
namespace AssignmentSource = PhosphorPlacementIpc::AssignmentSource;

class TestEditorControllerIpc : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void screensWithPhysicalAndVirtualStripAxisUpdateModelAndPreviewAxis()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        PhosphorPlacementIpc::ScreenInfo phys;
        phys.screen = QStringLiteral("MON-1");
        phys.output = QStringLiteral("DP-1");
        phys.name = QStringLiteral("Primary");
        phys.geometry = QRect(0, 0, 2560, 1440);
        phys.availableGeometry = QRect(0, 40, 2560, 1400);
        phys.primary = true;
        phys.pixelSize = QSize(3840, 2160);
        phys.pixelSizeKnown = true;
        phys.stripAxis = QString(StripAxis::Vertical);

        PhosphorPlacementIpc::ScreenInfo subdivided;
        subdivided.screen = QStringLiteral("MON-2");
        subdivided.output = QStringLiteral("DP-2");
        subdivided.geometry = QRect(2560, 0, 3840, 1080);
        subdivided.availableGeometry = QRect(2560, 0, 3840, 1080);
        subdivided.stripAxis = QString(StripAxis::Horizontal);

        PhosphorPlacementIpc::ScreenPart leftPart;
        leftPart.screen = QStringLiteral("MON-2/vs:0");
        leftPart.index = 0;
        leftPart.name = QStringLiteral("Left Half");
        leftPart.geometry = QRect(2560, 0, 1920, 1080);
        leftPart.availableGeometry = QRect(2560, 0, 1920, 1080);
        leftPart.stripAxis = QString(StripAxis::Horizontal);

        PhosphorPlacementIpc::ScreenPart rightPart;
        rightPart.screen = QStringLiteral("MON-2/vs:1");
        rightPart.index = 1;
        rightPart.name = QStringLiteral("Right Half");
        rightPart.geometry = QRect(4480, 0, 1920, 1080);
        rightPart.availableGeometry = QRect(4480, 0, 1920, 1080);
        rightPart.stripAxis = QString(StripAxis::Vertical);

        subdivided.parts = {leftPart, rightPart};
        server.screens.screenList = {phys, subdivided};

        EditorController controller(server.socketPath);
        controller.setTargetScreenDirect(QStringLiteral("MON-1"));

        QTRY_COMPARE(
            controller.availableScreenIds(),
            (QStringList{QStringLiteral("MON-1"), QStringLiteral("MON-2/vs:0"), QStringLiteral("MON-2/vs:1")}));
        QCOMPARE(controller.screenModel().size(), 3);

        const QVariantMap first = controller.screenModel().at(0).toMap();
        QCOMPARE(first.value(QStringLiteral("id")).toString(), QStringLiteral("MON-1"));
        QCOMPARE(first.value(QStringLiteral("name")).toString(), QStringLiteral("DP-1"));
        QCOMPARE(first.value(QStringLiteral("x")).toInt(), 0);
        QCOMPARE(first.value(QStringLiteral("y")).toInt(), 0);
        QCOMPARE(first.value(QStringLiteral("width")).toInt(), 2560);
        QCOMPARE(first.value(QStringLiteral("height")).toInt(), 1440);
        QCOMPARE(first.value(QStringLiteral("stripAxis")).toString(), QString(StripAxis::Vertical));

        const QVariantMap second = controller.screenModel().at(1).toMap();
        QCOMPARE(second.value(QStringLiteral("id")).toString(), QStringLiteral("MON-2/vs:0"));
        QCOMPARE(second.value(QStringLiteral("name")).toString(), QStringLiteral("Left Half"));
        QCOMPARE(second.value(QStringLiteral("stripAxis")).toString(), QString(StripAxis::Horizontal));

        // MON-1 is landscape (2560x1440) yet host reports Vertical stripAxis -> vertical wins.
        QVERIFY(controller.templatePreviewVertical());

        // Switching target to Left Half flips to Horizontal; Right Half flips back to Vertical.
        controller.setTargetScreenDirect(QStringLiteral("MON-2/vs:0"));
        QVERIFY(!controller.templatePreviewVertical());
        controller.setTargetScreenDirect(QStringLiteral("MON-2/vs:1"));
        QVERIFY(controller.templatePreviewVertical());

        // Live screens.changed event flipping stripAxis updates templatePreviewVertical.
        QSignalSpy axisSpy(&controller, &EditorController::templatePreviewVerticalChanged);
        server.screens.screenList[1].parts[1].stripAxis = QString(StripAxis::Horizontal);
        Q_EMIT server.screens.changed(QJsonObject{});
        QTRY_COMPARE(axisSpy.count(), 1);
        QVERIFY(!controller.templatePreviewVertical());
    }

    void placementStatusDrivesHasActivitiesAndDesktopsPopulateModels()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        server.placement.placementStatus.capabilities = {QString(Capability::Activities)};

        PhosphorPlacementIpc::DesktopInfo d1;
        d1.number = 1;
        d1.id = QStringLiteral("desk-1");
        d1.name = QStringLiteral("Code");
        PhosphorPlacementIpc::DesktopInfo d2;
        d2.number = 2;
        d2.id = QStringLiteral("desk-2");
        d2.name = QStringLiteral("Web");
        server.desktops.desktopList = {d1, d2};

        PhosphorPlacementIpc::ActivityInfo act;
        act.id = QStringLiteral("act-1");
        act.name = QStringLiteral("Work");
        act.icon = QStringLiteral("briefcase");
        server.desktops.activityList.available = true;
        server.desktops.activityList.activities = {act};

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.hasActivities());
        QTRY_COMPARE(controller.desktopsModel().size(), 2);
        QCOMPARE(controller.desktopsModel().at(0).toMap().value(QStringLiteral("name")).toString(),
                 QStringLiteral("Code"));
        QCOMPARE(controller.desktopsModel().at(1).toMap().value(QStringLiteral("number")).toInt(), 2);
        QTRY_VERIFY(controller.activitiesAvailable());
        QCOMPARE(controller.availableActivities().size(), 1);

        // Removing Activities capability emits hasActivitiesChanged -> false.
        QSignalSpy capSpy(&controller, &EditorController::hasActivitiesChanged);
        server.placement.placementStatus.capabilities.clear();
        Q_EMIT server.placement.statusChanged(server.placement.placementStatus.toJson());
        QTRY_COMPARE(capSpy.count(), 1);
        QVERIFY(!controller.hasActivities());
    }

    void settingsGetSetAndLiveSyncCoverAllTwelveEditorKeys()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        server.settings.values = QJsonObject{
            {QStringLiteral("innerGap"), 14},
            {QStringLiteral("outerGap"), 22},
            {QStringLiteral("usePerSideOuterGap"), false},
            {QStringLiteral("outerGapTop"), 22},
            {QStringLiteral("outerGapBottom"), 22},
            {QStringLiteral("outerGapLeft"), 22},
            {QStringLiteral("outerGapRight"), 22},
            {QStringLiteral("overlayDisplayMode"), 1},
            {QString(EditorSettingKeys::LabelFontFamily), QStringLiteral("Inter")},
            {QString(EditorSettingKeys::LabelFontSizeScale), 1.25},
            {QString(EditorSettingKeys::LabelFontWeight), 700},
            {QString(EditorSettingKeys::LabelFontItalic), true},
            {QString(EditorSettingKeys::LabelFontUnderline), false},
            {QString(EditorSettingKeys::LabelFontStrikeout), true},
            {QString(EditorSettingKeys::GridSnappingEnabled), false},
            {QString(EditorSettingKeys::EdgeSnappingEnabled), false},
            {QString(EditorSettingKeys::SnapIntervalX), 0.25},
            {QString(EditorSettingKeys::SnapIntervalY), 0.2},
            {QString(EditorSettingKeys::SnapOverrideModifier), static_cast<int>(Qt::AltModifier)},
            {QString(EditorSettingKeys::DuplicateShortcut), QStringLiteral("Ctrl+Shift+D")},
            {QString(EditorSettingKeys::SplitHorizontalShortcut), QStringLiteral("Ctrl+H")},
            {QString(EditorSettingKeys::SplitVerticalShortcut), QStringLiteral("Ctrl+V")},
            {QString(EditorSettingKeys::FillShortcut), QStringLiteral("Ctrl+F")},
            {QString(EditorSettingKeys::FillOnDropEnabled), false},
            {QString(EditorSettingKeys::FillOnDropModifier), static_cast<int>(Qt::ShiftModifier)},
            {QString(EditorSettingKeys::BackgroundOpacity), 0.45},
        };

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.isConnected());
        QTRY_COMPARE(controller.gaps()->globalZonePadding(), 14);
        QCOMPARE(controller.globalOverlayDisplayMode(), 1);

        QTRY_COMPARE(controller.labelFontFamily(), QStringLiteral("Inter"));
        QVERIFY(qFuzzyCompare(controller.labelFontSizeScale(), 1.25));
        QCOMPARE(controller.labelFontWeight(), 700);
        QVERIFY(controller.labelFontItalic());
        QVERIFY(!controller.labelFontUnderline());
        QVERIFY(controller.labelFontStrikeout());

        QTRY_COMPARE(controller.gridSnappingEnabled(), false);
        QCOMPARE(controller.edgeSnappingEnabled(), false);
        QVERIFY(qFuzzyCompare(controller.snapIntervalX(), 0.25));
        QVERIFY(qFuzzyCompare(controller.snapIntervalY(), 0.2));
        QCOMPARE(controller.snapOverrideModifier(), static_cast<int>(Qt::AltModifier));
        QCOMPARE(controller.editorDuplicateShortcut(), QStringLiteral("Ctrl+Shift+D"));
        QCOMPARE(controller.editorSplitHorizontalShortcut(), QStringLiteral("Ctrl+H"));
        QCOMPARE(controller.editorSplitVerticalShortcut(), QStringLiteral("Ctrl+V"));
        QCOMPARE(controller.editorFillShortcut(), QStringLiteral("Ctrl+F"));
        QCOMPARE(controller.fillOnDropEnabled(), false);
        QCOMPARE(controller.fillOnDropModifier(), static_cast<int>(Qt::ShiftModifier));
        QVERIFY(qFuzzyCompare(controller.backgroundOpacity(), 0.45));

        // Mutating all 12 editor* settings writes a single debounced patch over settings.set.
        controller.setGridSnappingEnabled(true);
        controller.setEdgeSnappingEnabled(true);
        controller.setSnapIntervalX(0.15);
        controller.setSnapIntervalY(0.12);
        controller.setSnapOverrideModifier(static_cast<int>(Qt::ControlModifier));
        controller.setEditorDuplicateShortcut(QStringLiteral("Ctrl+D"));
        controller.setEditorSplitHorizontalShortcut(QStringLiteral("Ctrl+Shift+H"));
        controller.setEditorSplitVerticalShortcut(QStringLiteral("Ctrl+Alt+V"));
        controller.setEditorFillShortcut(QStringLiteral("Ctrl+Shift+F"));
        controller.setFillOnDropEnabled(true);
        controller.setFillOnDropModifier(static_cast<int>(Qt::AltModifier));
        controller.setBackgroundOpacity(0.85);

        QTRY_COMPARE(server.settings.setCalls, 1);
        QCOMPARE(server.settings.lastSetPatch.size(), 12);
        QCOMPARE(server.settings.lastSetPatch.value(QString(EditorSettingKeys::GridSnappingEnabled)).toBool(), true);
        QCOMPARE(server.settings.lastSetPatch.value(QString(EditorSettingKeys::DuplicateShortcut)).toString(),
                 QStringLiteral("Ctrl+D"));
        QVERIFY(qFuzzyCompare(
            server.settings.lastSetPatch.value(QString(EditorSettingKeys::BackgroundOpacity)).toDouble(), 0.85));

        // External settings.changed event updates editor settings live.
        server.settings.values.insert(QString(EditorSettingKeys::BackgroundOpacity), 0.3);
        server.settings.values.insert(QString(EditorSettingKeys::FillShortcut), QStringLiteral("Alt+F"));
        Q_EMIT server.settings.changed(QJsonObject{});
        QTRY_VERIFY(qFuzzyCompare(controller.backgroundOpacity(), 0.3));
        QCOMPARE(controller.editorFillShortcut(), QStringLiteral("Alt+F"));
    }

    void layoutsSaveImportExportAndSavedLifecycle()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.isConnected());

        controller.createNewLayout();
        QVERIFY(controller.hasUnsavedChanges());
        QVERIFY(!controller.isSaved());

        controller.addZone(0.0, 0.0, 0.5, 1.0);

        const QString createdId = QUuid::createUuid().toString();
        server.layouts.saveResult = QJsonObject{{QStringLiteral("id"), createdId}};
        QSignalSpy savedSpy(&controller, &EditorController::layoutSaved);
        QSignalSpy closedSpy(&controller, &EditorController::editorClosed);

        controller.saveAndClose();
        QTRY_COMPARE(savedSpy.count(), 1);
        QCOMPARE(closedSpy.count(), 1);
        QCOMPARE(controller.layoutId(), createdId);
        QVERIFY(!controller.hasUnsavedChanges());
        QVERIFY(controller.isSaved());

        // Import layout and export it cleanly.
        const QString importedId = QUuid::createUuid().toString();
        const QJsonObject zone{
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Id), QUuid::createUuid().toString()},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("Main")},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::ZoneNumber), 1},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::RelativeGeometry),
             QJsonObject{{QStringLiteral("x"), 0.0},
                         {QStringLiteral("y"), 0.0},
                         {QStringLiteral("width"), 1.0},
                         {QStringLiteral("height"), 1.0}}},
        };
        server.layouts.importResult = QJsonObject{
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Id), importedId},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("Imported")},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Zones), QJsonArray{zone}},
            {QStringLiteral("kind"), QString(PhosphorPlacementIpc::LayoutKind::Zones)},
        };

        controller.importLayout(QStringLiteral("/tmp/in.json"));
        QTRY_COMPARE(controller.layoutId(), importedId);
        QCOMPARE(controller.layoutName(), QStringLiteral("Imported"));
        QVERIFY(controller.isSaved());

        QSignalSpy exportedSpy(&controller, &EditorController::layoutExported);
        controller.exportLayout(QStringLiteral("/tmp/out.json"));
        QTRY_COMPARE(exportedSpy.count(), 1);
        QCOMPARE(server.layouts.lastExportId, importedId);
    }

    void clipboardMimeUsesPhosphorAndAcceptsLegacyPlasmaZones()
    {
        EditorController controller(QString{});
        controller.createNewLayout();
        const QString z1 = controller.addZone(0.0, 0.0, 0.4, 0.5);
        QVERIFY(!z1.isEmpty());

        controller.copyZones({z1});
        QClipboard* clipboard = QGuiApplication::clipboard();
        QVERIFY(clipboard != nullptr);
        const QMimeData* mime = clipboard->mimeData();
        QVERIFY(mime != nullptr);
        QVERIFY(mime->hasFormat(QString(EditorConstants::ClipboardMimeType)));
        QVERIFY(controller.canPaste());

        const QStringList pasted = controller.pasteZones(/*withOffset*/ true);
        QCOMPARE(pasted.size(), 1);
        QCOMPARE(controller.zones().size(), 2);

        // Legacy MIME type alone (no text fallback) is still accepted.
        const QByteArray payload = mime->data(QString(EditorConstants::ClipboardMimeType));
        auto* legacyMime = new QMimeData();
        legacyMime->setData(QString(EditorConstants::LegacyClipboardMimeType), payload);
        clipboard->setMimeData(legacyMime, QClipboard::Clipboard);
        QVERIFY(controller.canPaste());
        const QStringList legacyPasted = controller.pasteZones(/*withOffset*/ false);
        QCOMPARE(legacyPasted.size(), 1);
        QCOMPARE(controller.zones().size(), 3);
    }

    void offlineOperationsFailCleanlyWithoutLocalDiskFallback()
    {
        EditorController controller(QString{});
        QVERIFY(!controller.isConnected());

        // Template save offline reports layoutSaveFailed without touching disk.
        controller.createNewScrollingTemplate();
        QSignalSpy saveFailSpy(&controller, &EditorController::layoutSaveFailed);
        controller.saveLayout();
        QCOMPARE(saveFailSpy.count(), 1);
        QVERIFY(controller.hasUnsavedChanges());

        // Template load offline reports layoutLoadFailed.
        QSignalSpy loadFailSpy(&controller, &EditorController::layoutLoadFailed);
        controller.loadScrollingTemplate(QUuid::createUuid().toString());
        QTRY_COMPARE(loadFailSpy.count(), 1);

        // Zone layout save offline completes asynchronously with layoutSaveFailed and stays unsaved.
        controller.createNewLayout();
        QSignalSpy zoneSaveFailSpy(&controller, &EditorController::layoutSaveFailed);
        controller.saveLayout();
        QTRY_VERIFY(!controller.isSaving());
        QCOMPARE(zoneSaveFailSpy.count(), 1);
        QVERIFY(controller.hasUnsavedChanges());
        QVERIFY(!controller.isSaved());

        // Import offline reports layoutLoadFailed.
        QSignalSpy importFailSpy(&controller, &EditorController::layoutLoadFailed);
        controller.importLayout(QStringLiteral("/tmp/offline.json"));
        // Has unsaved changes -> parks; confirm triggers offline failure.
        controller.confirmPendingLaunch();
        QCOMPARE(importFailSpy.count(), 1);
    }

    void settingsValidationAndOverlayDisplayModeBounds()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        server.settings.values = QJsonObject{
            {QStringLiteral("innerGap"), 999},
            {QStringLiteral("outerGap"), -50},
            {QStringLiteral("overlayDisplayMode"), 2},
            {QString(EditorSettingKeys::LabelFontSizeScale), 10.0},
            {QString(EditorSettingKeys::LabelFontWeight), 2000},
            {QString(EditorSettingKeys::DuplicateShortcut), QStringLiteral("Ctrl+D")},
        };

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.isConnected());
        QTRY_COMPARE(controller.gaps()->globalZonePadding(), GapDefaults::MaxGap);
        // Negative host outerGap (-50) is rejected and falls back to default (8).
        QCOMPARE(controller.gaps()->globalOuterGap(), GapDefaults::OuterGap);
        // Out-of-range host overlayDisplayMode (2) falls back to 0.
        QCOMPARE(controller.globalOverlayDisplayMode(), 0);
        QTRY_VERIFY(qFuzzyCompare(controller.labelFontSizeScale(), EditorSettingDefaults::LabelFontSizeScaleMax));
        QCOMPARE(controller.labelFontWeight(), EditorSettingDefaults::LabelFontWeightMax);

        // 64-bit integer overflow values are rejected rather than wrapping modulo 2^32.
        server.settings.values.insert(QStringLiteral("innerGap"), QJsonValue(static_cast<qint64>(4294967296LL)));
        server.settings.values.insert(QStringLiteral("overlayDisplayMode"),
                                      QJsonValue(static_cast<qint64>(4294967297LL)));
        Q_EMIT server.settings.changed(QJsonObject{
            {QStringLiteral("keys"), QJsonArray{QStringLiteral("innerGap"), QStringLiteral("overlayDisplayMode")}}});
        QTRY_COMPARE(controller.gaps()->globalZonePadding(), GapDefaults::InnerGap);
        QCOMPARE(controller.globalOverlayDisplayMode(), 0);

        // Setter validation rejects invalid shortcuts and modifier masks without sending IPC writes.
        server.settings.setCalls = 0;
        const QString beforeShortcut = controller.editorDuplicateShortcut();
        controller.setEditorDuplicateShortcut(QString());
        controller.setEditorDuplicateShortcut(QStringLiteral("   "));
        controller.setEditorDuplicateShortcut(QStringLiteral("Ctrl+NotARealKey"));
        controller.setEditorDuplicateShortcut(QStringLiteral("Ctrl+\x01"));
        controller.setEditorDuplicateShortcut(QStringLiteral("Ctrl+A, Ctrl+B, Ctrl+C, Ctrl+D, Ctrl+E"));
        QCOMPARE(controller.editorDuplicateShortcut(), beforeShortcut);

        const int beforeMod = controller.snapOverrideModifier();
        controller.setSnapOverrideModifier(-1);
        controller.setSnapOverrideModifier(0x00010000);
        QCOMPARE(controller.snapOverrideModifier(), beforeMod);
        QCOMPARE(server.settings.setCalls, 0);

        // Comma-key chord and combined valid modifier mask are accepted.
        controller.setEditorDuplicateShortcut(QStringLiteral("Ctrl+,"));
        controller.setSnapOverrideModifier(static_cast<int>(Qt::ControlModifier | Qt::ShiftModifier));
        QCOMPARE(controller.editorDuplicateShortcut(), QStringLiteral("Ctrl+,"));
        QCOMPARE(controller.snapOverrideModifier(), static_cast<int>(Qt::ControlModifier | Qt::ShiftModifier));
        QTRY_COMPARE(server.settings.setCalls, 1);

        // Overlay display mode setter clamps to [-1, 1].
        controller.createNewLayout();
        controller.setOverlayDisplayMode(5);
        QCOMPARE(controller.overlayDisplayMode(), GapDefaults::OverlayDisplayModeMax);
        controller.setOverlayDisplayMode(-5);
        QCOMPARE(controller.overlayDisplayMode(), -1);
    }

    void settingsChangedKeysFiltersRefreshes()
    {
        FakePlacementServer server;
        QVERIFY(server.start());
        server.settings.values = QJsonObject{
            {QStringLiteral("innerGap"), 10},
            {QString(EditorSettingKeys::LabelFontWeight), 500},
            {QString(EditorSettingKeys::BackgroundOpacity), 0.7},
        };

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.isConnected());
        QTRY_VERIFY(qFuzzyCompare(controller.backgroundOpacity(), 0.7));
        QTRY_COMPARE(controller.gaps()->globalZonePadding(), 10);
        QTRY_COMPARE(controller.labelFontWeight(), 500);

        // Only editor key changed -> only editor settings.get issued.
        server.settings.getCalls.clear();
        server.settings.values.insert(QString(EditorSettingKeys::BackgroundOpacity), 0.4);
        Q_EMIT server.settings.changed(
            QJsonObject{{QStringLiteral("keys"), QJsonArray{QString(EditorSettingKeys::BackgroundOpacity)}}});
        QTRY_VERIFY(qFuzzyCompare(controller.backgroundOpacity(), 0.4));
        QCOMPARE(server.settings.getCalls.size(), 1);
        QVERIFY(server.settings.getCalls.first().contains(QString(EditorSettingKeys::BackgroundOpacity)));
        QVERIFY(!server.settings.getCalls.first().contains(QStringLiteral("innerGap")));
        QVERIFY(!server.settings.getCalls.first().contains(QString(EditorSettingKeys::LabelFontWeight)));

        // Only gap key changed -> only gap/overlay settings.get issued.
        server.settings.getCalls.clear();
        server.settings.values.insert(QStringLiteral("innerGap"), 18);
        Q_EMIT server.settings.changed(QJsonObject{{QStringLiteral("keys"), QJsonArray{QStringLiteral("innerGap")}}});
        QTRY_COMPARE(controller.gaps()->globalZonePadding(), 18);
        QCOMPARE(server.settings.getCalls.size(), 1);
        QVERIFY(server.settings.getCalls.first().contains(QStringLiteral("innerGap")));
        QVERIFY(!server.settings.getCalls.first().contains(QString(EditorSettingKeys::BackgroundOpacity)));

        // Only label font key changed -> only label font settings.get issued.
        server.settings.getCalls.clear();
        server.settings.values.insert(QString(EditorSettingKeys::LabelFontWeight), 800);
        Q_EMIT server.settings.changed(
            QJsonObject{{QStringLiteral("keys"), QJsonArray{QString(EditorSettingKeys::LabelFontWeight)}}});
        QTRY_COMPARE(controller.labelFontWeight(), 800);
        QCOMPARE(server.settings.getCalls.size(), 1);
        QVERIFY(server.settings.getCalls.first().contains(QString(EditorSettingKeys::LabelFontWeight)));
        QVERIFY(!server.settings.getCalls.first().contains(QStringLiteral("innerGap")));
    }

    void overlappingSettingsFlushHostResyncAndReconnectFlush()
    {
        FakePlacementServer server;
        QVERIFY(server.start());
        server.settings.values = QJsonObject{{QString(EditorSettingKeys::BackgroundOpacity), 0.5}};

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.isConnected());
        QTRY_VERIFY(qFuzzyCompare(controller.backgroundOpacity(), 0.5));

        // 1. Overlapping settings.set flushes: key stays protected until ALL in-flight writes finish.
        server.settings.deferSet = true;
        controller.setBackgroundOpacity(0.3);
        QTRY_COMPARE(static_cast<int>(server.settings.pendingSetReplies.size()), 1);

        controller.setBackgroundOpacity(0.6);
        QTRY_COMPARE(static_cast<int>(server.settings.pendingSetReplies.size()), 2);

        server.settings.values.insert(QString(EditorSettingKeys::BackgroundOpacity), 0.9);
        Q_EMIT server.settings.changed(
            QJsonObject{{QStringLiteral("keys"), QJsonArray{QString(EditorSettingKeys::BackgroundOpacity)}}});
        QTest::qWait(50);
        QVERIFY(qFuzzyCompare(controller.backgroundOpacity(), 0.6));

        // Finish first write only -> second is still in flight, so external change must still be ignored.
        server.settings.pendingSetReplies[0].finish(QJsonObject{{QStringLiteral("ok"), true}});
        Q_EMIT server.settings.changed(
            QJsonObject{{QStringLiteral("keys"), QJsonArray{QString(EditorSettingKeys::BackgroundOpacity)}}});
        QTest::qWait(50);
        QVERIFY(qFuzzyCompare(controller.backgroundOpacity(), 0.6));

        // Finish second write -> external change now adopts host value.
        server.settings.pendingSetReplies[1].finish(QJsonObject{{QStringLiteral("ok"), true}});
        server.settings.pendingSetReplies.clear();
        server.settings.deferSet = false;
        QTest::qWait(30);
        Q_EMIT server.settings.changed(
            QJsonObject{{QStringLiteral("keys"), QJsonArray{QString(EditorSettingKeys::BackgroundOpacity)}}});
        QTRY_VERIFY(qFuzzyCompare(controller.backgroundOpacity(), 0.9));

        // 2. Host rejection (!reply.fromClient) resyncs local value from host.
        server.settings.values.insert(QString(EditorSettingKeys::BackgroundOpacity), 0.5);
        server.settings.setErrorCode = QString::fromLatin1(PhosphorIpc::ErrorCode::InvalidArg);
        server.settings.setErrorMessage = QStringLiteral("rejected");
        const int setCallsBefore = server.settings.setCalls;
        controller.setBackgroundOpacity(0.8);
        QTRY_COMPARE(server.settings.setCalls, setCallsBefore + 1);
        QTRY_VERIFY(qFuzzyCompare(controller.backgroundOpacity(), 0.5));
        server.settings.setErrorCode.clear();
        server.settings.setErrorMessage.clear();

        // 3. Disconnect + edit offline + reconnect flushes pending edits to host.
        server.router.stop();
        QTRY_VERIFY(!controller.isConnected());
        controller.setBackgroundOpacity(0.25);
        QVERIFY(server.start());
        QTRY_VERIFY(controller.isConnected());
        QTRY_VERIFY(qFuzzyCompare(
            server.settings.values.value(QString(EditorSettingKeys::BackgroundOpacity)).toDouble(), 0.25));

        // 4. In-flight settings.set aborted by disconnect (reply.fromClient) re-queues and flushes on reconnect.
        server.settings.deferSet = true;
        controller.setBackgroundOpacity(0.22);
        QTRY_COMPARE(static_cast<int>(server.settings.pendingSetReplies.size()), 1);
        server.router.stop();
        server.settings.pendingSetReplies.clear();
        server.settings.deferSet = false;
        QTRY_VERIFY(!controller.isConnected());
        QVERIFY(server.start());
        QTRY_VERIFY(controller.isConnected());
        QTRY_VERIFY(qFuzzyCompare(
            server.settings.values.value(QString(EditorSettingKeys::BackgroundOpacity)).toDouble(), 0.22));
    }

    void scrollingTemplateOnlineLoadSaveAndRecreateOnMissingId()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        const QUuid tplUuid = QUuid::createUuid();
        const QString tplId = tplUuid.toString();
        PhosphorZones::ScrollingTemplate tpl;
        tpl.id = tplUuid;
        tpl.name = QStringLiteral("Wide Strip");
        tpl.description = QStringLiteral("Test template");
        tpl.columns = {{0.5, 0}, {0.5, 0}};
        QJsonObject wire = tpl.toJson();
        wire[QStringLiteral("kind")] = QString(PhosphorPlacementIpc::LayoutKind::Template);
        server.layouts.getResult = wire;

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.isConnected());

        controller.loadScrollingTemplate(tplId);
        QTRY_COMPARE(controller.layoutId(), tplId);
        QCOMPARE(controller.layoutName(), QStringLiteral("Wide Strip"));
        QCOMPARE(controller.editorMode(), EditorController::ModeScrollingTemplate);
        QVERIFY(controller.isSaved());

        // Normal update save succeeds.
        controller.scrollingTemplate()->addColumn();
        QVERIFY(controller.hasUnsavedChanges());
        server.layouts.saveResult = QJsonObject{{QStringLiteral("id"), tplId}};
        QSignalSpy savedSpy(&controller, &EditorController::layoutSaved);
        controller.saveLayout();
        QTRY_COMPARE(savedSpy.count(), 1);
        QCOMPARE(server.layouts.lastSavedPayload.value(QStringLiteral("id")).toString(), tplId);

        // Deleted-on-host ID -> InvalidArg with detail.path=="id" triggers recreate without id.
        const QString recreatedId = QUuid::createUuid().toString();
        controller.scrollingTemplate()->addColumn();
        server.layouts.savedPayloads.clear();
        server.layouts.saveErrorCode = QString::fromLatin1(PhosphorIpc::ErrorCode::InvalidArg);
        server.layouts.saveErrorMessage = QStringLiteral("unknown template id");
        server.layouts.saveErrorDetail = QJsonObject{{QStringLiteral("path"), QStringLiteral("id")}};
        server.layouts.saveResult = QJsonObject{{QStringLiteral("id"), recreatedId}};
        server.layouts.onSave = [&](const QJsonObject&) {
            if (server.layouts.savedPayloads.size() == 2) {
                server.layouts.saveErrorCode.clear();
                server.layouts.saveErrorMessage.clear();
                server.layouts.saveErrorDetail = QJsonObject{};
            }
        };

        controller.saveLayout();
        QTRY_COMPARE(savedSpy.count(), 2);
        QCOMPARE(server.layouts.savedPayloads.size(), 2);
        QVERIFY(server.layouts.savedPayloads[0].contains(QStringLiteral("id")));
        QVERIFY(!server.layouts.savedPayloads[1].contains(QStringLiteral("id")));
        QCOMPARE(controller.layoutId(), recreatedId);
        QVERIFY(controller.isSaved());
    }

    void editWhileSavingKeepsUnsavedAndSkipsPostSaveClose()
    {
        FakePlacementServer server;
        QVERIFY(server.start());
        server.layouts.deferSave = true;

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.isConnected());

        controller.createNewLayout();
        controller.addZone(0.0, 0.0, 0.5, 1.0);
        QSignalSpy savedSpy(&controller, &EditorController::layoutSaved);
        QSignalSpy closedSpy(&controller, &EditorController::editorClosed);

        controller.saveAndClose();
        QVERIFY(controller.isSaving());
        QTRY_COMPARE(static_cast<int>(server.layouts.pendingSaveReplies.size()), 1);

        // Edit while the save is in flight.
        controller.setLayoutName(QStringLiteral("Edited While Saving"));

        const QString createdId = QUuid::createUuid().toString();
        server.layouts.pendingSaveReplies[0].finish(QJsonObject{{QStringLiteral("id"), createdId}});
        server.layouts.pendingSaveReplies.clear();

        QTRY_VERIFY(!controller.isSaving());
        QCOMPARE(savedSpy.count(), 1);
        QVERIFY(controller.hasUnsavedChanges());
        QVERIFY(!controller.isSaved());
        QCOMPARE(closedSpy.count(), 0);
    }

    void unsavedConfirmationFlowsSaveBeforeSwitchingScreenOrLaunch()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        PhosphorPlacementIpc::ScreenInfo s1;
        s1.screen = QStringLiteral("MON-1");
        s1.geometry = QRect(0, 0, 1920, 1080);
        s1.availableGeometry = s1.geometry;
        s1.primary = true;
        PhosphorPlacementIpc::ScreenInfo s2;
        s2.screen = QStringLiteral("MON-2");
        s2.geometry = QRect(1920, 0, 2560, 1440);
        s2.availableGeometry = s2.geometry;
        server.screens.screenList = {s1, s2};

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.isConnected());
        QTRY_COMPARE(controller.availableScreenIds().size(), 2);

        controller.setTargetScreenDirect(QStringLiteral("MON-1"));
        controller.createNewLayout();
        controller.addZone(0.0, 0.0, 0.5, 1.0);
        QVERIFY(controller.hasUnsavedChanges());

        // 1. Target screen switch parks when dirty; saveAndConfirm saves then switches.
        controller.setTargetScreen(QStringLiteral("MON-2"));
        QVERIFY(!controller.pendingActionDescription().isEmpty());
        QCOMPARE(controller.targetScreen(), QStringLiteral("MON-1"));

        const QString savedId = QUuid::createUuid().toString();
        server.layouts.saveResult = QJsonObject{{QStringLiteral("id"), savedId}};
        controller.saveAndConfirmPendingTargetScreen();
        QTRY_COMPARE(controller.targetScreen(), QStringLiteral("MON-2"));
        QCOMPARE(server.layouts.saveCalls, 1);
        QVERIFY(controller.pendingActionDescription().isEmpty());

        // 2. Launch request parks when dirty; saveAndConfirmPendingLaunch saves then loads target layout.
        controller.setLayoutName(QStringLiteral("Modified Before Launch"));
        QVERIFY(controller.hasUnsavedChanges());
        const QString nextId = QUuid::createUuid().toString();
        server.layouts.getResult = QJsonObject{
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Id), nextId},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("Next Layout")},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Zones), QJsonArray{}},
            {QStringLiteral("kind"), QString(PhosphorPlacementIpc::LayoutKind::Zones)},
        };

        controller.requestLaunch(QStringLiteral("MON-1"), nextId, false, false, QString(), false);
        QVERIFY(!controller.pendingActionDescription().isEmpty());
        controller.saveAndConfirmPendingLaunch();
        QTRY_COMPARE(controller.layoutId(), nextId);
        QCOMPARE(server.layouts.saveCalls, 2);
        QCOMPARE(controller.layoutName(), QStringLiteral("Next Layout"));
        QVERIFY(controller.isSaved());
        QVERIFY(controller.pendingActionDescription().isEmpty());
    }

    void importExportErrorPathsEmitSignals()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.isConnected());

        // Empty import path.
        QSignalSpy loadFailSpy(&controller, &EditorController::layoutLoadFailed);
        controller.importLayout(QString());
        QCOMPARE(loadFailSpy.count(), 1);

        // Host import failure.
        server.layouts.importErrorCode = QString::fromLatin1(PhosphorIpc::ErrorCode::InvalidArg);
        server.layouts.importErrorMessage = QStringLiteral("corrupt file");
        controller.importLayout(QStringLiteral("/tmp/corrupt.json"));
        QTRY_COMPARE(loadFailSpy.count(), 2);
        server.layouts.importErrorCode.clear();

        // Empty export path.
        QSignalSpy exportFailSpy(&controller, &EditorController::layoutExportFailed);
        controller.exportLayout(QString());
        QCOMPARE(exportFailSpy.count(), 1);

        // Export unsaved new layout refuses.
        controller.createNewLayout();
        controller.exportLayout(QStringLiteral("/tmp/unsaved.json"));
        QCOMPARE(exportFailSpy.count(), 2);

        // Export saved layout with host error emits layoutExportFailed.
        const QString savedId = QUuid::createUuid().toString();
        server.layouts.saveResult = QJsonObject{{QStringLiteral("id"), savedId}};
        controller.saveLayout();
        QTRY_VERIFY(controller.isSaved());

        server.layouts.exportErrorCode = QString::fromLatin1(PhosphorIpc::ErrorCode::CallFailed);
        server.layouts.exportErrorMessage = QStringLiteral("disk full");
        controller.exportLayout(QStringLiteral("/tmp/full.json"));
        QTRY_COMPARE(exportFailSpy.count(), 3);
    }

    void isConnectedIsTrueWhenQueuedStartupLaunchRuns()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        const QString startupId = QUuid::createUuid().toString();
        server.layouts.getResult = QJsonObject{
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Id), startupId},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("Startup")},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Zones), QJsonArray{}},
            {QStringLiteral("kind"), QString(PhosphorPlacementIpc::LayoutKind::Zones)},
        };

        EditorController controller(server.socketPath);
        bool connectedAtLayoutIdChange = false;
        connect(&controller, &EditorController::layoutIdChanged, this, [&] {
            if (controller.layoutId() == startupId) {
                connectedAtLayoutIdChange = controller.isConnected();
            }
        });

        // Queue startup launch before IPC finishes connecting.
        controller.requestLaunch(QString(), startupId, false, false, QString(), false);
        QTRY_COMPARE(controller.layoutId(), startupId);
        QVERIFY(connectedAtLayoutIdChange);
    }

    void loadedLayoutClampsLayoutAndZoneOverlayDisplayMode()
    {
        FakePlacementServer server;
        QVERIFY(server.start());

        const QString layoutId = QUuid::createUuid().toString();
        const QString zoneHighId = QUuid::createUuid().toString();
        const QString zoneLowId = QUuid::createUuid().toString();
        const QJsonObject zoneHigh{
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Id), zoneHighId},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("High")},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::ZoneNumber), 1},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::RelativeGeometry),
             QJsonObject{{QStringLiteral("x"), 0.0},
                         {QStringLiteral("y"), 0.0},
                         {QStringLiteral("width"), 0.5},
                         {QStringLiteral("height"), 1.0}}},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Appearance),
             QJsonObject{{QLatin1String(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), 7}}},
        };
        const QJsonObject zoneLow{
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Id), zoneLowId},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("Low")},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::ZoneNumber), 2},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::RelativeGeometry),
             QJsonObject{{QStringLiteral("x"), 0.5},
                         {QStringLiteral("y"), 0.0},
                         {QStringLiteral("width"), 0.5},
                         {QStringLiteral("height"), 1.0}}},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Appearance),
             QJsonObject{{QLatin1String(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), -5}}},
        };
        server.layouts.getResult = QJsonObject{
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Id), layoutId},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Name), QStringLiteral("Clamped Overlay")},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode), 9},
            {QLatin1String(::PhosphorZones::ZoneJsonKeys::Zones), QJsonArray{zoneHigh, zoneLow}},
            {QStringLiteral("kind"), QString(PhosphorPlacementIpc::LayoutKind::Zones)},
        };

        EditorController controller(server.socketPath);
        QTRY_VERIFY(controller.isConnected());

        controller.loadLayout(layoutId);
        QTRY_COMPARE(controller.layoutId(), layoutId);
        QCOMPARE(controller.overlayDisplayMode(), GapDefaults::OverlayDisplayModeMax);
        QCOMPARE(controller.getZoneById(zoneHighId).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(),
                 GapDefaults::OverlayDisplayModeMax);
        QCOMPARE(controller.getZoneById(zoneLowId).value(::PhosphorZones::ZoneJsonKeys::OverlayDisplayMode).toInt(),
                 -1);
    }

    void ipcSettledTracksInitialConnectionOutcome()
    {
        // Offline controller with empty socket path is settled immediately.
        EditorController offline(QString{});
        QVERIFY(offline.isIpcSettled());
        QVERIFY(!offline.isConnected());

        // Live server settles once connected and emits ipcSettledChanged.
        FakePlacementServer server;
        QVERIFY(server.start());
        EditorController online(server.socketPath);
        QVERIFY(!online.isIpcSettled());
        QSignalSpy settledSpy(&online, &EditorController::ipcSettledChanged);
        QTRY_VERIFY(online.isIpcSettled());
        QVERIFY(online.isConnected());
        QCOMPARE(settledSpy.count(), 1);
    }
};

QTEST_MAIN(TestEditorControllerIpc)
#include "test_editor_controller_ipc.moc"
